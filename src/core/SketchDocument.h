#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace OpenSCAD::Sketch {

using PointId = std::size_t;
using LineId = std::size_t;
using CircleId = std::size_t;
using ConstraintId = std::size_t;

struct Point
{
  PointId id;
  double x;
  double y;
};

struct Line
{
  LineId id;
  PointId start;
  PointId end;
};

struct Circle
{
  CircleId id;
  PointId center;
  double radius;
};

enum class ConstraintType {
  Coincident,
  Horizontal,
  Vertical,
  Distance,
  HorizontalDistance,
  VerticalDistance,
  Radius,
  Fixed
};

struct Constraint
{
  ConstraintId id;
  ConstraintType type;
  PointId first;
  PointId second;
  double value;
  double fixedX;
  double fixedY;
  bool active{true};
  CircleId circle{0};
};

enum class SolveStatus { FullyConstrained, UnderConstrained, Conflicting, Empty };

struct SolveResult
{
  SolveStatus status{SolveStatus::Empty};
  int iterations{0};
  int degreesOfFreedom{0};
  double maximumResidual{0.0};
};

/**
 * Parametric 2D sketch document used by SolidWorks-style sketch workflows.
 *
 * Constraints are solved as a coupled least-squares system. A failed solve is
 * transactional: point positions are restored, allowing the UI to report a
 * conflicting relation without corrupting the last valid sketch state.
 */
class Document
{
public:
  PointId addPoint(double x, double y);
  LineId addLine(PointId start, PointId end);
  CircleId addCircle(PointId center, double radius);

  ConstraintId addCoincident(PointId first, PointId second);
  ConstraintId addHorizontal(PointId first, PointId second);
  ConstraintId addVertical(PointId first, PointId second);
  ConstraintId addDistance(PointId first, PointId second, double distance);
  ConstraintId addHorizontalDistance(PointId first, PointId second, double distance);
  ConstraintId addVerticalDistance(PointId first, PointId second, double distance);
  ConstraintId addRadius(CircleId circle, double radius);
  ConstraintId addFixed(PointId point);

  bool setConstraintActive(ConstraintId constraint, bool active);
  bool setPointPosition(PointId point, double x, double y);

  [[nodiscard]] const std::vector<Point>& points() const;
  [[nodiscard]] const std::vector<Line>& lines() const;
  [[nodiscard]] const std::vector<Circle>& circles() const;
  [[nodiscard]] const std::vector<Constraint>& constraints() const;
  [[nodiscard]] const Point *point(PointId id) const;
  [[nodiscard]] const Circle *circle(CircleId id) const;
  [[nodiscard]] SolveResult solve(int maximumIterations = 80, double tolerance = 1e-8);

  /** Return an ordered closed profile when all line endpoints form one loop. */
  [[nodiscard]] std::optional<std::vector<PointId>> closedProfile() const;
  [[nodiscard]] std::optional<std::string> toOpenScadPolygon(int precision = 8) const;
  [[nodiscard]] std::optional<std::string> toOpenScadProfile(int precision = 8) const;

private:
  ConstraintId addBinaryConstraint(ConstraintType type, PointId first, PointId second,
                                   double value = 0.0);
  void requirePoint(PointId id) const;
  void requireCircle(CircleId id) const;

  std::vector<Point> pointData;
  std::vector<Line> lineData;
  std::vector<Circle> circleData;
  std::vector<Constraint> constraintData;
};

}  // namespace OpenSCAD::Sketch
