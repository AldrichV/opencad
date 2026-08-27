#include "core/PartDocument.h"

#include <catch2/catch_test_macros.hpp>

using OpenSCAD::Part::Document;
using OpenSCAD::Part::EndCondition;
using OpenSCAD::Part::ExtrudeParameters;
using OpenSCAD::Part::RebuildStatus;
using OpenSCAD::Part::replaceGeneratedSourceBlock;

namespace {

OpenSCAD::Sketch::Document rectangle(double width, double height)
{
  OpenSCAD::Sketch::Document sketch;
  const auto p0 = sketch.addPoint(0.0, 0.0);
  const auto p1 = sketch.addPoint(width, 0.0);
  const auto p2 = sketch.addPoint(width, height);
  const auto p3 = sketch.addPoint(0.0, height);
  sketch.addLine(p0, p1);
  sketch.addLine(p1, p2);
  sketch.addLine(p2, p3);
  sketch.addLine(p3, p0);
  return sketch;
}

ExtrudeParameters extrude(double depth, EndCondition endCondition = EndCondition::Blind,
                          bool reverseDirection = false)
{
  ExtrudeParameters parameters;
  parameters.depth = depth;
  parameters.endCondition = endCondition;
  parameters.reverseDirection = reverseDirection;
  return parameters;
}

}  // namespace

TEST_CASE("Part history rebuilds an editable Boss-Extrude", "[part][features]")
{
  Document part;
  const auto sketch = part.addSketch(rectangle(20.0, 10.0));
  const auto boss = part.addBossExtrude(sketch, extrude(12.5));

  auto rebuilt = part.rebuild();
  REQUIRE(rebuilt.status == RebuildStatus::Success);
  REQUIRE(rebuilt.source ==
          "linear_extrude(height=12.5) polygon(points=[[0, 0], [20, 0], [20, 10], [0, 10]]);\n");

  REQUIRE(part.setExtrudeParameters(boss, extrude(25.0, EndCondition::MidPlane)));
  rebuilt = part.rebuild();
  REQUIRE(rebuilt.status == RebuildStatus::Success);
  REQUIRE(rebuilt.source.find("translate([0, 0, -12.5]) linear_extrude(height=25)") !=
          std::string::npos);
}

TEST_CASE("Part history applies Cut-Extrude after its solid feature", "[part][features]")
{
  Document part;
  const auto baseSketch = part.addSketch(rectangle(20.0, 10.0), "Base Sketch");
  part.addBossExtrude(baseSketch, extrude(8.0));
  const auto cutSketch = part.addSketch(rectangle(4.0, 3.0), "Pocket Sketch");
  part.addCutExtrude(cutSketch, extrude(8.0));

  const auto rebuilt = part.rebuild();
  REQUIRE(rebuilt.status == RebuildStatus::Success);
  REQUIRE(rebuilt.source.find("difference() {") == 0);
  REQUIRE(rebuilt.source.find("linear_extrude(height=8) polygon(points=[[0, 0], [20, 0]") !=
          std::string::npos);
  REQUIRE(rebuilt.source.find("linear_extrude(height=8) polygon(points=[[0, 0], [4, 0]") !=
          std::string::npos);
}

TEST_CASE("Part history preserves names, identifiers, and reverse direction", "[part][features]")
{
  Document part;
  const auto sketch = part.addSketch(rectangle(6.0, 4.0));
  const auto boss = part.addBossExtrude(sketch, extrude(9.0, EndCondition::Blind, true));

  REQUIRE(part.feature(sketch)->name == "Sketch1");
  REQUIRE(part.feature(boss)->name == "Boss-Extrude1");
  REQUIRE(part.renameFeature(boss, "Mounting Pad"));
  REQUIRE(part.feature(boss)->id == boss);
  REQUIRE(part.feature(boss)->name == "Mounting Pad");

  const auto rebuilt = part.rebuild();
  REQUIRE(rebuilt.status == RebuildStatus::Success);
  REQUIRE(rebuilt.source.find("translate([0, 0, -9]) linear_extrude(height=9)") == 0);
}

TEST_CASE("Suppression preserves stable identifiers and invalidates dependents", "[part][features]")
{
  Document part;
  const auto sketch = part.addSketch(rectangle(5.0, 5.0));
  const auto boss = part.addBossExtrude(sketch);
  REQUIRE(part.setSuppressed(sketch, true));

  const auto failed = part.rebuild();
  REQUIRE(failed.status == RebuildStatus::Failed);
  REQUIRE(failed.errors.size() == 1);
  REQUIRE(failed.errors.front().feature == boss);
  REQUIRE(part.feature(boss)->id == boss);

  REQUIRE(part.setSuppressed(sketch, false));
  REQUIRE(part.setSuppressed(boss, true));
  const auto empty = part.rebuild();
  REQUIRE(empty.status == RebuildStatus::Empty);
}

TEST_CASE("Part rebuild rejects open profiles and cuts without a body", "[part][features]")
{
  OpenSCAD::Sketch::Document openSketch;
  const auto p0 = openSketch.addPoint(0.0, 0.0);
  const auto p1 = openSketch.addPoint(2.0, 0.0);
  openSketch.addLine(p0, p1);

  Document openPart;
  const auto open = openPart.addSketch(openSketch);
  openPart.addBossExtrude(open);
  REQUIRE(openPart.rebuild().status == RebuildStatus::Failed);

  Document cutPart;
  const auto cut = cutPart.addSketch(rectangle(2.0, 2.0));
  cutPart.addCutExtrude(cut);
  const auto failedCut = cutPart.rebuild();
  REQUIRE(failedCut.status == RebuildStatus::Failed);
  REQUIRE(failedCut.errors.front().message == "Cut-Extrude requires an earlier solid body");
}

TEST_CASE("Generated part source block preserves user-authored source", "[part][source]")
{
  const std::string userSource = "$fn = 64;\ncolor(\"red\") children();\n";
  const std::string firstBody = "linear_extrude(height=10) square([4, 3]);\n";
  const auto generated = replaceGeneratedSourceBlock(userSource, firstBody);
  REQUIRE(generated.find(userSource) == 0);
  REQUIRE(generated.find("// [OpenCAD Part History - generated]") != std::string::npos);
  REQUIRE(generated.find(firstBody) != std::string::npos);

  const std::string editedBody = "linear_extrude(height=25) square([4, 3]);\n";
  const auto updated = replaceGeneratedSourceBlock(generated, editedBody);
  REQUIRE(updated.find(firstBody) == std::string::npos);
  REQUIRE(updated.find(editedBody) != std::string::npos);
  REQUIRE(updated.find(userSource) == 0);

  const auto removed = replaceGeneratedSourceBlock(updated, {});
  REQUIRE(removed.find("OpenCAD Part History") == std::string::npos);
  REQUIRE(removed.find(userSource) == 0);
}

TEST_CASE("Part history extrudes a native circular sketch", "[part][features]")
{
  OpenSCAD::Sketch::Document circleSketch;
  const auto center = circleSketch.addPoint(12.0, 7.0);
  circleSketch.addCircle(center, 3.5);

  Document part;
  const auto sketch = part.addSketch(circleSketch);
  part.addBossExtrude(sketch, extrude(6.0));
  const auto rebuilt = part.rebuild();

  REQUIRE(rebuilt.status == RebuildStatus::Success);
  REQUIRE(rebuilt.source ==
          "linear_extrude(height=6) translate([12, 7]) circle(r=3.5);\n");
}
