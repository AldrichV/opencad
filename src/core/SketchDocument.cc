#include "core/SketchDocument.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

#include <Eigen/Core>
#include <Eigen/Cholesky>
#include <Eigen/LU>

namespace OpenSCAD::Sketch {
namespace {

int constraintRowCount(const Constraint& constraint)
{
  if (!constraint.active) return 0;
  return constraint.type == ConstraintType::Coincident || constraint.type == ConstraintType::Fixed
           ? 2
           : 1;
}

void setCoordinate(std::vector<Point>& points, std::vector<Circle>& circles,
                   const Eigen::VectorXd& values)
{
  for (std::size_t i = 0; i < points.size(); ++i) {
    points[i].x = values[static_cast<Eigen::Index>(i * 2)];
    points[i].y = values[static_cast<Eigen::Index>(i * 2 + 1)];
  }
  const Eigen::Index circleOffset = static_cast<Eigen::Index>(points.size() * 2);
  for (std::size_t i = 0; i < circles.size(); ++i) {
    circles[i].radius = values[circleOffset + static_cast<Eigen::Index>(i)];
  }
}

Eigen::VectorXd coordinates(const std::vector<Point>& points, const std::vector<Circle>& circles)
{
  Eigen::VectorXd result(static_cast<Eigen::Index>(points.size() * 2 + circles.size()));
  for (std::size_t i = 0; i < points.size(); ++i) {
    result[static_cast<Eigen::Index>(i * 2)] = points[i].x;
    result[static_cast<Eigen::Index>(i * 2 + 1)] = points[i].y;
  }
  const Eigen::Index circleOffset = static_cast<Eigen::Index>(points.size() * 2);
  for (std::size_t i = 0; i < circles.size(); ++i) {
    result[circleOffset + static_cast<Eigen::Index>(i)] = circles[i].radius;
  }
  return result;
}

struct ConstraintSystem
{
  Eigen::VectorXd residual;
  Eigen::MatrixXd jacobian;
};

ConstraintSystem evaluateSystem(const std::vector<Point>& points,
                                const std::vector<Circle>& circles,
                                const std::vector<Constraint>& constraints)
{
  int rowCount = 0;
  for (const auto& constraint : constraints) rowCount += constraintRowCount(constraint);

  ConstraintSystem system{Eigen::VectorXd::Zero(rowCount),
                          Eigen::MatrixXd::Zero(
                            rowCount, static_cast<Eigen::Index>(points.size() * 2 + circles.size()))};
  int row = 0;

  for (const auto& constraint : constraints) {
    if (!constraint.active) continue;

    const Point& first = points.at(constraint.first);
    const Point& second = points.at(constraint.second);
    const Eigen::Index firstX = static_cast<Eigen::Index>(constraint.first * 2);
    const Eigen::Index firstY = firstX + 1;
    const Eigen::Index secondX = static_cast<Eigen::Index>(constraint.second * 2);
    const Eigen::Index secondY = secondX + 1;
    const double dx = second.x - first.x;
    const double dy = second.y - first.y;

    switch (constraint.type) {
    case ConstraintType::Coincident:
      system.residual[row] = dx;
      system.jacobian(row, firstX) = -1.0;
      system.jacobian(row, secondX) = 1.0;
      ++row;
      system.residual[row] = dy;
      system.jacobian(row, firstY) = -1.0;
      system.jacobian(row, secondY) = 1.0;
      ++row;
      break;
    case ConstraintType::Horizontal:
      system.residual[row] = dy;
      system.jacobian(row, firstY) = -1.0;
      system.jacobian(row, secondY) = 1.0;
      ++row;
      break;
    case ConstraintType::Vertical:
      system.residual[row] = dx;
      system.jacobian(row, firstX) = -1.0;
      system.jacobian(row, secondX) = 1.0;
      ++row;
      break;
    case ConstraintType::Distance: {
      const double length = std::hypot(dx, dy);
      system.residual[row] = length - constraint.value;
      if (length <= 1e-12) {
        // A zero-length segment has no unique gradient. Choose the positive X
        // direction deterministically so the solver can still establish the
        // requested distance instead of getting stuck at the singularity.
        system.jacobian(row, firstX) = -1.0;
        system.jacobian(row, secondX) = 1.0;
      } else {
        system.jacobian(row, firstX) = -dx / length;
        system.jacobian(row, firstY) = -dy / length;
        system.jacobian(row, secondX) = dx / length;
        system.jacobian(row, secondY) = dy / length;
      }
      ++row;
      break;
    }
    case ConstraintType::HorizontalDistance:
      system.residual[row] = dx - constraint.value;
      system.jacobian(row, firstX) = -1.0;
      system.jacobian(row, secondX) = 1.0;
      ++row;
      break;
    case ConstraintType::VerticalDistance:
      system.residual[row] = dy - constraint.value;
      system.jacobian(row, firstY) = -1.0;
      system.jacobian(row, secondY) = 1.0;
      ++row;
      break;
    case ConstraintType::Radius: {
      const Circle& circle = circles.at(constraint.circle);
      system.residual[row] = circle.radius - constraint.value;
      system.jacobian(row, static_cast<Eigen::Index>(points.size() * 2 + constraint.circle)) = 1.0;
      ++row;
      break;
    }
    case ConstraintType::Fixed:
      system.residual[row] = first.x - constraint.fixedX;
      system.jacobian(row, firstX) = 1.0;
      ++row;
      system.residual[row] = first.y - constraint.fixedY;
      system.jacobian(row, firstY) = 1.0;
      ++row;
      break;
    }
  }
  return system;
}

double maximumResidual(const Eigen::VectorXd& residual)
{
  return residual.size() == 0 ? 0.0 : residual.cwiseAbs().maxCoeff();
}

}  // namespace

PointId Document::addPoint(double x, double y)
{
  const PointId id = pointData.size();
  pointData.push_back({id, x, y});
  return id;
}

LineId Document::addLine(PointId start, PointId end)
{
  requirePoint(start);
  requirePoint(end);
  if (start == end) throw std::invalid_argument("A sketch line requires two distinct points");
  const LineId id = lineData.size();
  lineData.push_back({id, start, end});
  return id;
}

CircleId Document::addCircle(PointId center, double radius)
{
  requirePoint(center);
  if (!std::isfinite(radius) || radius <= 0.0)
    throw std::invalid_argument("A sketch circle requires a positive finite radius");
  const CircleId id = circleData.size();
  circleData.push_back({id, center, radius});
  return id;
}

ConstraintId Document::addCoincident(PointId first, PointId second)
{
  return addBinaryConstraint(ConstraintType::Coincident, first, second);
}

ConstraintId Document::addHorizontal(PointId first, PointId second)
{
  return addBinaryConstraint(ConstraintType::Horizontal, first, second);
}

ConstraintId Document::addVertical(PointId first, PointId second)
{
  return addBinaryConstraint(ConstraintType::Vertical, first, second);
}

ConstraintId Document::addDistance(PointId first, PointId second, double distance)
{
  if (distance < 0.0) throw std::invalid_argument("Distance constraints cannot be negative");
  return addBinaryConstraint(ConstraintType::Distance, first, second, distance);
}

ConstraintId Document::addHorizontalDistance(PointId first, PointId second, double distance)
{
  return addBinaryConstraint(ConstraintType::HorizontalDistance, first, second, distance);
}

ConstraintId Document::addVerticalDistance(PointId first, PointId second, double distance)
{
  return addBinaryConstraint(ConstraintType::VerticalDistance, first, second, distance);
}

ConstraintId Document::addRadius(CircleId circleId, double radius)
{
  requireCircle(circleId);
  if (!std::isfinite(radius) || radius <= 0.0)
    throw std::invalid_argument("Radius constraints require a positive finite value");
  const ConstraintId id = constraintData.size();
  const PointId center = circleData[circleId].center;
  constraintData.push_back(
    {id, ConstraintType::Radius, center, center, radius, 0.0, 0.0, true, circleId});
  return id;
}

ConstraintId Document::addFixed(PointId pointId)
{
  requirePoint(pointId);
  const ConstraintId id = constraintData.size();
  const Point& pointValue = pointData[pointId];
  constraintData.push_back(
    {id, ConstraintType::Fixed, pointId, pointId, 0.0, pointValue.x, pointValue.y, true});
  return id;
}

bool Document::setConstraintActive(ConstraintId constraint, bool active)
{
  if (constraint >= constraintData.size()) return false;
  constraintData[constraint].active = active;
  return true;
}

bool Document::setPointPosition(PointId pointId, double x, double y)
{
  if (pointId >= pointData.size()) return false;
  pointData[pointId].x = x;
  pointData[pointId].y = y;
  return true;
}

const std::vector<Point>& Document::points() const
{
  return pointData;
}

const std::vector<Line>& Document::lines() const
{
  return lineData;
}

const std::vector<Circle>& Document::circles() const
{
  return circleData;
}

const std::vector<Constraint>& Document::constraints() const
{
  return constraintData;
}

const Point *Document::point(PointId id) const
{
  return id < pointData.size() ? &pointData[id] : nullptr;
}

const Circle *Document::circle(CircleId id) const
{
  return id < circleData.size() ? &circleData[id] : nullptr;
}

SolveResult Document::solve(int maximumIterations, double tolerance)
{
  if (pointData.empty()) return {};
  if (maximumIterations <= 0) throw std::invalid_argument("Maximum iterations must be positive");
  if (tolerance <= 0.0) throw std::invalid_argument("Solver tolerance must be positive");

  const std::vector<Point> originalPoints = pointData;
  const std::vector<Circle> originalCircles = circleData;
  Eigen::VectorXd values = coordinates(pointData, circleData);
  int iterations = 0;

  for (; iterations < maximumIterations; ++iterations) {
    setCoordinate(pointData, circleData, values);
    const ConstraintSystem system = evaluateSystem(pointData, circleData, constraintData);
    if (maximumResidual(system.residual) <= tolerance) break;
    if (system.residual.size() == 0) break;

    Eigen::MatrixXd normal = system.jacobian.transpose() * system.jacobian;
    normal.diagonal().array() += 1e-10;
    const Eigen::VectorXd step = normal.ldlt().solve(-system.jacobian.transpose() * system.residual);
    if (!step.allFinite()) break;
    values += step;
    if (step.cwiseAbs().maxCoeff() <= tolerance * 0.1) break;
  }

  setCoordinate(pointData, circleData, values);
  const ConstraintSystem finalSystem = evaluateSystem(pointData, circleData, constraintData);
  const double residual = maximumResidual(finalSystem.residual);
  const int rank = finalSystem.jacobian.rows() == 0
                     ? 0
                     : Eigen::FullPivLU<Eigen::MatrixXd>(finalSystem.jacobian).rank();
  const int degreesOfFreedom =
    std::max(0, static_cast<int>(pointData.size() * 2 + circleData.size()) - rank);

  SolveResult result;
  result.iterations = iterations;
  result.degreesOfFreedom = degreesOfFreedom;
  result.maximumResidual = residual;
  if (residual > tolerance) {
    pointData = originalPoints;
    circleData = originalCircles;
    result.status = SolveStatus::Conflicting;
  } else {
    result.status = degreesOfFreedom == 0 ? SolveStatus::FullyConstrained
                                           : SolveStatus::UnderConstrained;
  }
  return result;
}

std::optional<std::vector<PointId>> Document::closedProfile() const
{
  if (lineData.size() < 3) return std::nullopt;

  std::unordered_map<PointId, std::vector<PointId>> adjacency;
  for (const auto& line : lineData) {
    adjacency[line.start].push_back(line.end);
    adjacency[line.end].push_back(line.start);
  }
  if (adjacency.size() != lineData.size()) return std::nullopt;
  for (const auto& [pointId, neighbors] : adjacency) {
    if (pointId >= pointData.size() || neighbors.size() != 2) return std::nullopt;
  }

  std::vector<PointId> ordered;
  ordered.reserve(adjacency.size());
  const PointId start = lineData.front().start;
  PointId previous = std::numeric_limits<PointId>::max();
  PointId current = start;
  do {
    if (std::find(ordered.begin(), ordered.end(), current) != ordered.end()) return std::nullopt;
    ordered.push_back(current);
    const auto& neighbors = adjacency.at(current);
    const PointId next = neighbors[0] == previous ? neighbors[1] : neighbors[0];
    previous = current;
    current = next;
  } while (current != start && ordered.size() <= adjacency.size());

  if (current != start || ordered.size() != adjacency.size()) return std::nullopt;
  return ordered;
}

std::optional<std::string> Document::toOpenScadPolygon(int precision) const
{
  const auto profile = closedProfile();
  if (!profile) return std::nullopt;

  std::ostringstream output;
  output << std::setprecision(precision) << "polygon(points=[";
  for (std::size_t i = 0; i < profile->size(); ++i) {
    if (i > 0) output << ", ";
    const Point& pointValue = pointData[profile->at(i)];
    output << '[' << pointValue.x << ", " << pointValue.y << ']';
  }
  output << "]);";
  return output.str();
}

std::optional<std::string> Document::toOpenScadProfile(int precision) const
{
  if (circleData.size() == 1 && lineData.empty()) {
    const Circle& circleValue = circleData.front();
    const Point& center = pointData.at(circleValue.center);
    std::ostringstream output;
    output << std::setprecision(precision);
    if (std::abs(center.x) > 1e-12 || std::abs(center.y) > 1e-12)
      output << "translate([" << center.x << ", " << center.y << "]) ";
    output << "circle(r=" << circleValue.radius << ");";
    return output.str();
  }
  if (circleData.empty()) return toOpenScadPolygon(precision);
  return std::nullopt;
}

ConstraintId Document::addBinaryConstraint(ConstraintType type, PointId first, PointId second,
                                           double value)
{
  requirePoint(first);
  requirePoint(second);
  if (first == second) throw std::invalid_argument("A binary constraint requires distinct points");
  const ConstraintId id = constraintData.size();
  constraintData.push_back({id, type, first, second, value, 0.0, 0.0, true});
  return id;
}

void Document::requirePoint(PointId id) const
{
  if (id >= pointData.size()) throw std::out_of_range("Sketch point identifier is invalid");
}

void Document::requireCircle(CircleId id) const
{
  if (id >= circleData.size()) throw std::out_of_range("Sketch circle identifier is invalid");
}

}  // namespace OpenSCAD::Sketch
