#include "core/SketchDocument.h"

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;
using OpenSCAD::Sketch::Document;
using OpenSCAD::Sketch::SolveStatus;

TEST_CASE("Sketch solver fully constrains a dimensioned rectangle", "[sketch][constraints]")
{
  Document sketch;
  const auto p0 = sketch.addPoint(0.0, 0.0);
  const auto p1 = sketch.addPoint(9.6, 0.4);
  const auto p2 = sketch.addPoint(10.4, 4.6);
  const auto p3 = sketch.addPoint(-0.3, 5.2);
  sketch.addLine(p0, p1);
  sketch.addLine(p1, p2);
  sketch.addLine(p2, p3);
  sketch.addLine(p3, p0);

  sketch.addFixed(p0);
  sketch.addHorizontal(p0, p1);
  sketch.addVertical(p1, p2);
  sketch.addHorizontal(p2, p3);
  sketch.addVertical(p3, p0);
  sketch.addHorizontalDistance(p0, p1, 10.0);
  sketch.addVerticalDistance(p1, p2, 5.0);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::FullyConstrained);
  REQUIRE(result.degreesOfFreedom == 0);
  REQUIRE(result.maximumResidual < 1e-8);
  REQUIRE(sketch.point(p1)->x == Approx(10.0));
  REQUIRE(sketch.point(p1)->y == Approx(0.0));
  REQUIRE(sketch.point(p2)->x == Approx(10.0));
  REQUIRE(sketch.point(p2)->y == Approx(5.0));
  REQUIRE(sketch.point(p3)->x == Approx(0.0));
  REQUIRE(sketch.point(p3)->y == Approx(5.0));
}

TEST_CASE("Sketch solver reports remaining degrees of freedom", "[sketch][constraints]")
{
  Document sketch;
  const auto first = sketch.addPoint(0.0, 2.0);
  const auto second = sketch.addPoint(4.0, 3.0);
  sketch.addHorizontal(first, second);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::UnderConstrained);
  REQUIRE(result.degreesOfFreedom == 3);
  REQUIRE(sketch.point(first)->y == Approx(sketch.point(second)->y));
}

TEST_CASE("Distance constraint resolves a zero-length starting segment", "[sketch][constraints]")
{
  Document sketch;
  const auto first = sketch.addPoint(0.0, 0.0);
  const auto second = sketch.addPoint(0.0, 0.0);
  sketch.addFixed(first);
  sketch.addDistance(first, second, 7.5);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::UnderConstrained);
  REQUIRE(std::hypot(sketch.point(second)->x - sketch.point(first)->x,
                     sketch.point(second)->y - sketch.point(first)->y) == Approx(7.5));
}

TEST_CASE("Conflicting sketch solve rolls back point positions", "[sketch][constraints]")
{
  Document sketch;
  const auto first = sketch.addPoint(0.0, 0.0);
  const auto second = sketch.addPoint(10.0, 0.0);
  sketch.addFixed(first);
  sketch.addFixed(second);
  sketch.addHorizontalDistance(first, second, 12.0);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::Conflicting);
  REQUIRE(result.maximumResidual > 1e-8);
  REQUIRE(sketch.point(first)->x == Approx(0.0));
  REQUIRE(sketch.point(second)->x == Approx(10.0));
}

TEST_CASE("Closed sketch profile exports as an OpenSCAD polygon", "[sketch][profile]")
{
  Document sketch;
  const auto p0 = sketch.addPoint(0.0, 0.0);
  const auto p1 = sketch.addPoint(10.0, 0.0);
  const auto p2 = sketch.addPoint(10.0, 5.0);
  const auto p3 = sketch.addPoint(0.0, 5.0);
  sketch.addLine(p0, p1);
  sketch.addLine(p1, p2);
  sketch.addLine(p2, p3);
  sketch.addLine(p3, p0);

  const auto source = sketch.toOpenScadPolygon();
  REQUIRE(source.has_value());
  REQUIRE(*source == "polygon(points=[[0, 0], [10, 0], [10, 5], [0, 5]]);");
}

TEST_CASE("Open profile is rejected for solid feature generation", "[sketch][profile]")
{
  Document sketch;
  const auto p0 = sketch.addPoint(0.0, 0.0);
  const auto p1 = sketch.addPoint(10.0, 0.0);
  const auto p2 = sketch.addPoint(10.0, 5.0);
  sketch.addLine(p0, p1);
  sketch.addLine(p1, p2);

  REQUIRE_FALSE(sketch.closedProfile().has_value());
  REQUIRE_FALSE(sketch.toOpenScadPolygon().has_value());
}

TEST_CASE("Circle center and radius participate in constraint solving", "[sketch][circle]")
{
  Document sketch;
  const auto center = sketch.addPoint(2.0, 3.0);
  const auto circle = sketch.addCircle(center, 4.5);
  sketch.addFixed(center);
  sketch.addRadius(circle, 8.0);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::FullyConstrained);
  REQUIRE(result.degreesOfFreedom == 0);
  REQUIRE(sketch.circle(circle)->radius == Approx(8.0));
  const auto source = sketch.toOpenScadProfile();
  REQUIRE(source.has_value());
  REQUIRE(*source == "translate([2, 3]) circle(r=8);");
}

TEST_CASE("Unconstrained circle exposes center and radius degrees of freedom", "[sketch][circle]")
{
  Document sketch;
  const auto center = sketch.addPoint(0.0, 0.0);
  sketch.addCircle(center, 5.0);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::UnderConstrained);
  REQUIRE(result.degreesOfFreedom == 3);
  const auto source = sketch.toOpenScadProfile();
  REQUIRE(source.has_value());
  REQUIRE(*source == "circle(r=5);");
}

TEST_CASE("Conflicting radius constraints roll back circle state", "[sketch][circle]")
{
  Document sketch;
  const auto center = sketch.addPoint(0.0, 0.0);
  const auto circle = sketch.addCircle(center, 4.0);
  sketch.addRadius(circle, 5.0);
  sketch.addRadius(circle, 7.0);

  const auto result = sketch.solve();
  REQUIRE(result.status == SolveStatus::Conflicting);
  REQUIRE(sketch.circle(circle)->radius == Approx(4.0));
}
