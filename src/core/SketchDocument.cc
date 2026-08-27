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

void setCoordinate(std::vector<Point>& points, const Eigen::VectorXd& values)
{
  for (std::size_t i = 0; i < points.size(); ++i) {
    points[i].x = values[static_cast<Eigen::Index>(i * 2)];
    points[i].y = values[static_cast<Eigen::Index>(i * 2 + 1)];
  }
}

Eigen::VectorXd coordinates(const std::vector<Point>& points)
{
  Eigen::VectorXd result(static_cast<Eigen::Index>(points.size() * 2));
  for (std::size_t i = 0; i < points.size(); ++i) {
    result[static_cast<Eigen::Index>(i * 2)] = points[i].x;
    result[static_cast<Eigen::Index>(i * 2 + 1)] = points[i].y;
  }
  return result;
}

struct ConstraintSystem
{
  Eigen::VectorXd residual;
  Eigen::MatrixXd jacobian;
};

ConstraintSystem evaluateSystem(const std::vector<Point>& points,
                                const std::vector<Constraint>& constraints)
{
  int rowCount = 0;
  for (const auto& constraint : constraints) rowCount += constraintRowCount(constraint);

  ConstraintSystem system{Eigen::VectorXd::Zero(rowCount),
                          Eigen::MatrixXd::Zero(rowCount, static_cast<Eigen::Index>(points.size() * 2))};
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

const std::vector<Constraint>& Document::constraints() const
{
  return constraintData;
}

const Point *Document::point(PointId id) const
{
  return id < pointData.size() ? &pointData[id] : nullptr;
}

SolveResult Document::solve(int maximumIterations, double tolerance)
{
  if (pointData.empty()) return {};
  if (maximumIterations <= 0) throw std::invalid_argument("Maximum iterations must be positive");
  if (tolerance <= 0.0) throw std::invalid_argument("Solver tolerance must be positive");

  const std::vector<Point> originalPoints = pointData;
  Eigen::VectorXd values = coordinates(pointData);
  int iterations = 0;

  for (; iterations < maximumIterations; ++iterations) {
    setCoordinate(pointData, values);
    const ConstraintSystem system = evaluateSystem(pointData, constraintData);
    if (maximumResidual(system.residual) <= tolerance) break;
    if (system.residual.size() == 0) break;

    Eigen::MatrixXd normal = system.jacobian.transpose() * system.jacobian;
    normal.diagonal().array() += 1e-10;
    const Eigen::VectorXd step = normal.ldlt().solve(-system.jacobian.transpose() * system.residual);
    if (!step.allFinite()) break;
    values += step;
    if (step.cwiseAbs().maxCoeff() <= tolerance * 0.1) break;
  }

  setCoordinate(pointData, values);
  const ConstraintSystem finalSystem = evaluateSystem(pointData, constraintData);
  const double residual = maximumResidual(finalSystem.residual);
  const int rank = finalSystem.jacobian.rows() == 0
                     ? 0
                     : Eigen::FullPivLU<Eigen::MatrixXd>(finalSystem.jacobian).rank();
  const int degreesOfFreedom = std::max(0, static_cast<int>(pointData.size() * 2) - rank);

  SolveResult result;
  result.iterations = iterations;
  result.degreesOfFreedom = degreesOfFreedom;
  result.maximumResidual = residual;
  if (residual > tolerance) {
    pointData = originalPoints;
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

}  // namespace OpenSCAD::Sketch
