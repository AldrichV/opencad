#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/SketchDocument.h"

namespace OpenSCAD::Part {

using FeatureId = std::size_t;

enum class FeatureType { Sketch, BossExtrude, CutExtrude };
enum class EndCondition { Blind, MidPlane };
enum class RebuildStatus { Success, Empty, Failed };

struct ExtrudeParameters
{
  /** Depth in part document units (millimeters for the default template). */
  double depth{10.0};
  EndCondition endCondition{EndCondition::Blind};
  bool reverseDirection{false};
};

struct Feature
{
  FeatureId id;
  FeatureType type;
  std::string name;
  bool suppressed{false};
  std::optional<FeatureId> profileFeature;
  Sketch::Document sketch;
  ExtrudeParameters extrude;
};

struct RebuildError
{
  FeatureId feature;
  std::string message;
};

struct RebuildResult
{
  RebuildStatus status{RebuildStatus::Empty};
  std::string source;
  std::vector<RebuildError> errors;
};

/** Replace only the generated part-history block in an OpenSCAD document. */
[[nodiscard]] std::string replaceGeneratedSourceBlock(const std::string& documentSource,
                                                      const std::string& partSource);

/**
 * Ordered parametric part history.
 *
 * Sketches are first-class features and solid features reference them by a
 * stable identifier. Rebuild walks the history in order, applying additive
 * and subtractive features to the accumulated body. This mirrors the core
 * dependency behavior of a SOLIDWORKS part while retaining OpenSCAD source as
 * a deterministic execution and interoperability surface.
 */
class Document
{
public:
  FeatureId addSketch(const Sketch::Document& sketch, std::string name = {});
  FeatureId addBossExtrude(FeatureId sketch, const ExtrudeParameters& parameters = {});
  FeatureId addCutExtrude(FeatureId sketch, const ExtrudeParameters& parameters = {});

  bool replaceSketch(FeatureId feature, const Sketch::Document& sketch);
  bool setExtrudeParameters(FeatureId feature, const ExtrudeParameters& parameters);
  bool setSuppressed(FeatureId feature, bool suppressed);
  bool renameFeature(FeatureId feature, std::string name);

  [[nodiscard]] const std::vector<Feature>& features() const;
  [[nodiscard]] const Feature *feature(FeatureId id) const;
  [[nodiscard]] RebuildResult rebuild(int polygonPrecision = 8) const;

private:
  FeatureId addExtrude(FeatureType type, FeatureId sketch,
                       const ExtrudeParameters& parameters);
  [[nodiscard]] bool isSketchFeature(FeatureId id) const;

  std::vector<Feature> featureData;
};

}  // namespace OpenSCAD::Part
