#include "core/PartDocument.h"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace OpenSCAD::Part {
namespace {

constexpr char GeneratedBlockBegin[] = "// [OpenCAD Part History - generated]";
constexpr char GeneratedBlockEnd[] = "// [End OpenCAD Part History]";

std::string defaultFeatureName(FeatureType type, std::size_t sequence)
{
  switch (type) {
  case FeatureType::Sketch:      return "Sketch" + std::to_string(sequence);
  case FeatureType::BossExtrude: return "Boss-Extrude" + std::to_string(sequence);
  case FeatureType::CutExtrude:  return "Cut-Extrude" + std::to_string(sequence);
  }
  return "Feature" + std::to_string(sequence);
}

std::string indent(const std::string& source)
{
  std::string result = "  ";
  for (const char character : source) {
    result += character;
    if (character == '\n') result += "  ";
  }
  if (result.size() >= 2 && result.substr(result.size() - 2) == "  ") result.resize(result.size() - 2);
  return result;
}

std::string extrudeSource(const std::string& profile, const ExtrudeParameters& parameters,
                          int precision)
{
  std::ostringstream output;
  output << std::setprecision(precision);
  const double translation = parameters.endCondition == EndCondition::MidPlane
                               ? -parameters.depth / 2.0
                               : (parameters.reverseDirection ? -parameters.depth : 0.0);
  if (std::abs(translation) > 1e-12) output << "translate([0, 0, " << translation << "]) ";
  output << "linear_extrude(height=" << parameters.depth << ") " << profile;
  return output.str();
}

}  // namespace

std::string replaceGeneratedSourceBlock(const std::string& documentSource,
                                        const std::string& partSource)
{
  std::string result = documentSource;
  const std::size_t blockStart = result.find(GeneratedBlockBegin);
  const std::size_t endMarkerStart = blockStart == std::string::npos
                                       ? std::string::npos
                                       : result.find(GeneratedBlockEnd, blockStart);

  std::string block;
  if (!partSource.empty()) {
    block = GeneratedBlockBegin;
    block += '\n';
    block += partSource;
    if (block.back() != '\n') block += '\n';
    block += GeneratedBlockEnd;
  }

  if (blockStart != std::string::npos && endMarkerStart != std::string::npos) {
    const std::size_t blockLength = endMarkerStart + sizeof(GeneratedBlockEnd) - 1 - blockStart;
    result.replace(blockStart, blockLength, block);
  } else if (!block.empty()) {
    if (!result.empty() && result.back() != '\n') result += '\n';
    if (!result.empty()) result += '\n';
    result += block;
    result += '\n';
  }
  return result;
}

FeatureId Document::addSketch(const Sketch::Document& sketch, std::string name)
{
  const FeatureId id = featureData.size();
  std::size_t sequence = 1;
  for (const auto& feature : featureData)
    if (feature.type == FeatureType::Sketch) ++sequence;
  if (name.empty()) name = defaultFeatureName(FeatureType::Sketch, sequence);
  featureData.push_back(
    {id, FeatureType::Sketch, std::move(name), false, std::nullopt, sketch, {}});
  return id;
}

FeatureId Document::addBossExtrude(FeatureId sketch, const ExtrudeParameters& parameters)
{
  return addExtrude(FeatureType::BossExtrude, sketch, parameters);
}

FeatureId Document::addCutExtrude(FeatureId sketch, const ExtrudeParameters& parameters)
{
  return addExtrude(FeatureType::CutExtrude, sketch, parameters);
}

bool Document::replaceSketch(FeatureId featureId, const Sketch::Document& sketch)
{
  if (!isSketchFeature(featureId)) return false;
  featureData[featureId].sketch = sketch;
  return true;
}

bool Document::setExtrudeParameters(FeatureId featureId, const ExtrudeParameters& parameters)
{
  if (featureId >= featureData.size() || featureData[featureId].type == FeatureType::Sketch) return false;
  if (!std::isfinite(parameters.depth) || parameters.depth <= 0.0) return false;
  featureData[featureId].extrude = parameters;
  return true;
}

bool Document::setSuppressed(FeatureId featureId, bool suppressed)
{
  if (featureId >= featureData.size()) return false;
  featureData[featureId].suppressed = suppressed;
  return true;
}

bool Document::renameFeature(FeatureId featureId, std::string name)
{
  if (featureId >= featureData.size() || name.empty()) return false;
  featureData[featureId].name = std::move(name);
  return true;
}

const std::vector<Feature>& Document::features() const
{
  return featureData;
}

const Feature *Document::feature(FeatureId id) const
{
  return id < featureData.size() ? &featureData[id] : nullptr;
}

RebuildResult Document::rebuild(int polygonPrecision) const
{
  if (polygonPrecision <= 0) throw std::invalid_argument("Polygon precision must be positive");

  RebuildResult result;
  std::string body;
  for (const auto& current : featureData) {
    if (current.suppressed || current.type == FeatureType::Sketch) continue;

    if (!current.profileFeature || !isSketchFeature(*current.profileFeature)) {
      result.errors.push_back({current.id, "Referenced sketch feature does not exist"});
      continue;
    }
    const Feature& sketchFeature = featureData[*current.profileFeature];
    if (sketchFeature.suppressed) {
      result.errors.push_back({current.id, "Referenced sketch feature is suppressed"});
      continue;
    }
    const auto profile = sketchFeature.sketch.toOpenScadProfile(polygonPrecision);
    if (!profile) {
      result.errors.push_back({current.id, "Referenced sketch does not contain one closed profile"});
      continue;
    }
    if (!std::isfinite(current.extrude.depth) || current.extrude.depth <= 0.0) {
      result.errors.push_back({current.id, "Extrude depth must be a positive finite value"});
      continue;
    }

    const std::string primitive = extrudeSource(*profile, current.extrude, polygonPrecision);
    if (current.type == FeatureType::BossExtrude) {
      if (body.empty()) {
        body = primitive;
      } else {
        body = "union() {\n" + indent(body) + "\n" + indent(primitive) + "\n}";
      }
    } else if (body.empty()) {
      result.errors.push_back({current.id, "Cut-Extrude requires an earlier solid body"});
    } else {
      body = "difference() {\n" + indent(body) + "\n" + indent(primitive) + "\n}";
    }
  }

  if (!result.errors.empty()) {
    result.status = RebuildStatus::Failed;
    return result;
  }
  if (body.empty()) return result;

  result.status = RebuildStatus::Success;
  result.source = body + "\n";
  return result;
}

FeatureId Document::addExtrude(FeatureType type, FeatureId sketch,
                               const ExtrudeParameters& parameters)
{
  if (type == FeatureType::Sketch) throw std::invalid_argument("Sketch is not an extrude feature type");
  if (!isSketchFeature(sketch)) throw std::invalid_argument("Extrude requires an existing sketch feature");
  if (!std::isfinite(parameters.depth) || parameters.depth <= 0.0)
    throw std::invalid_argument("Extrude depth must be a positive finite value");

  const FeatureId id = featureData.size();
  std::size_t sequence = 1;
  for (const auto& feature : featureData)
    if (feature.type == type) ++sequence;
  featureData.push_back({id, type, defaultFeatureName(type, sequence), false, sketch, {}, parameters});
  return id;
}

bool Document::isSketchFeature(FeatureId id) const
{
  return id < featureData.size() && featureData[id].type == FeatureType::Sketch;
}

}  // namespace OpenSCAD::Part
