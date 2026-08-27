#include "gui/SketchEditorWidget.h"

#include <algorithm>
#include <cmath>

#include <QInputDialog>
#include <QKeyEvent>
#include <QLineF>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>

namespace {

constexpr double PointSnapPixels = 9.0;
constexpr double LinePickPixels = 7.0;
constexpr double InferenceTolerance = 0.4;

double segmentDistance(const QPointF& point, const QPointF& start, const QPointF& end)
{
  const QPointF delta = end - start;
  const double squaredLength = QPointF::dotProduct(delta, delta);
  if (squaredLength <= 1e-12) return QLineF(point, start).length();
  const double position = std::clamp(QPointF::dotProduct(point - start, delta) / squaredLength, 0.0, 1.0);
  return QLineF(point, start + delta * position).length();
}

}  // namespace

SketchEditorWidget::SketchEditorWidget(QWidget *parent) : QWidget(parent)
{
  setObjectName("sketchEditorWidget");
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
  setMinimumSize(300, 220);
  setAutoFillBackground(true);
  newSketch();
}

void SketchEditorWidget::newSketch()
{
  sketchDocument = OpenSCAD::Sketch::Document();
  lastSolve = {};
  clearTransientState();
  activeTool = Tool::Line;
  emit toolChanged(activeTool);
  emit statusChanged(tr("Under Defined — click to start a line; Esc ends a chain"));
  update();
}

void SketchEditorWidget::setDocument(const OpenSCAD::Sketch::Document& documentValue)
{
  sketchDocument = documentValue;
  clearTransientState();
  activeTool = Tool::Select;
  emit toolChanged(activeTool);
  updateSolveStatus();
  update();
}

void SketchEditorWidget::setTool(Tool toolValue)
{
  activeTool = toolValue;
  clearTransientState();
  emit toolChanged(activeTool);
  update();
}

SketchEditorWidget::Tool SketchEditorWidget::tool() const
{
  return activeTool;
}

const OpenSCAD::Sketch::Document& SketchEditorWidget::document() const
{
  return sketchDocument;
}

bool SketchEditorWidget::finishSketch()
{
  const auto source = sketchDocument.toOpenScadProfile();
  if (!source) {
    emit statusChanged(tr("Sketch contains no single closed profile"));
    return false;
  }
  emit profileReady(QString::fromStdString(*source));
  return true;
}

bool SketchEditorWidget::dimensionSelected(QWidget *dialogParent)
{
  if (!selectedLine && !selectedCircle) {
    emit statusChanged(tr("Select a sketch entity before adding a dimension"));
    return false;
  }

  double currentValue = 0.0;
  QString valueLabel;
  if (selectedCircle) {
    const auto *circle = sketchDocument.circle(*selectedCircle);
    if (!circle) return false;
    currentValue = circle->radius;
    valueLabel = tr("Radius:");
  } else {
    const auto& line = sketchDocument.lines()[*selectedLine];
    const auto *start = sketchDocument.point(line.start);
    const auto *end = sketchDocument.point(line.end);
    currentValue = std::hypot(end->x - start->x, end->y - start->y);
    valueLabel = tr("Length:");
  }
  bool accepted = false;
  const double value = QInputDialog::getDouble(dialogParent ? dialogParent : this,
                                                tr("Smart Dimension"), valueLabel,
                                                currentValue, 0.000001, 1000000.0, 4, &accepted);
  if (!accepted) return false;

  OpenSCAD::Sketch::ConstraintId constraint;
  if (selectedCircle) {
    constraint = sketchDocument.addRadius(*selectedCircle, value);
  } else {
    const auto& line = sketchDocument.lines()[*selectedLine];
    constraint = sketchDocument.addDistance(line.start, line.end, value);
  }
  const auto result = sketchDocument.solve();
  if (result.status == OpenSCAD::Sketch::SolveStatus::Conflicting) {
    sketchDocument.setConstraintActive(constraint, false);
    sketchDocument.solve();
    QMessageBox::warning(dialogParent ? dialogParent : this, tr("Conflicting Dimension"),
                         tr("That dimension conflicts with the existing sketch relations."));
    updateSolveStatus();
    return false;
  }
  updateSolveStatus();
  update();
  return true;
}

bool SketchEditorWidget::fixSelected()
{
  if (!selectedLine && !selectedCircle) {
    emit statusChanged(tr("Select a sketch entity before adding a Fix relation"));
    return false;
  }
  if (selectedCircle) {
    const auto *circle = sketchDocument.circle(*selectedCircle);
    if (!circle) return false;
    sketchDocument.addFixed(circle->center);
    sketchDocument.addRadius(circle->id, circle->radius);
  } else {
    const auto& line = sketchDocument.lines()[*selectedLine];
    sketchDocument.addFixed(line.start);
    sketchDocument.addFixed(line.end);
  }
  updateSolveStatus();
  update();
  return lastSolve.status != OpenSCAD::Sketch::SolveStatus::Conflicting;
}

void SketchEditorWidget::paintEvent(QPaintEvent *)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.fillRect(rect(), QColor(252, 252, 252));

  const QPointF origin(width() / 2.0, height() / 2.0);
  const double gridStep = pixelsPerUnit * 5.0;
  painter.setPen(QPen(QColor(228, 232, 236), 1.0));
  for (double x = std::fmod(origin.x(), gridStep); x < width(); x += gridStep)
    painter.drawLine(QPointF(x, 0), QPointF(x, height()));
  for (double y = std::fmod(origin.y(), gridStep); y < height(); y += gridStep)
    painter.drawLine(QPointF(0, y), QPointF(width(), y));

  painter.setPen(QPen(QColor(185, 74, 74), 1.4));
  painter.drawLine(QPointF(0, origin.y()), QPointF(width(), origin.y()));
  painter.setPen(QPen(QColor(65, 132, 77), 1.4));
  painter.drawLine(QPointF(origin.x(), 0), QPointF(origin.x(), height()));

  const bool fullyConstrained = lastSolve.status == OpenSCAD::Sketch::SolveStatus::FullyConstrained;
  for (const auto& line : sketchDocument.lines()) {
    const auto *start = sketchDocument.point(line.start);
    const auto *end = sketchDocument.point(line.end);
    QColor color = fullyConstrained ? QColor(35, 35, 35) : QColor(25, 91, 190);
    if (selectedLine && *selectedLine == line.id) color = QColor(232, 133, 21);
    painter.setPen(QPen(color, selectedLine && *selectedLine == line.id ? 3.0 : 2.0));
    painter.drawLine(toScreen(*start), toScreen(*end));
  }

  for (const auto& circle : sketchDocument.circles()) {
    const auto *center = sketchDocument.point(circle.center);
    QColor color = fullyConstrained ? QColor(35, 35, 35) : QColor(25, 91, 190);
    if (selectedCircle && *selectedCircle == circle.id) color = QColor(232, 133, 21);
    painter.setPen(QPen(color, selectedCircle && *selectedCircle == circle.id ? 3.0 : 2.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(toScreen(*center), circle.radius * pixelsPerUnit,
                        circle.radius * pixelsPerUnit);
  }

  painter.setPen(Qt::NoPen);
  painter.setBrush(QColor(20, 70, 145));
  for (const auto& point : sketchDocument.points()) painter.drawEllipse(toScreen(point), 3.5, 3.5);

  painter.setPen(QPen(QColor(40, 110, 210), 1.5, Qt::DashLine));
  if (pendingLineStart) {
    painter.drawLine(toScreen(*sketchDocument.point(*pendingLineStart)), toScreen(cursorWorld));
  } else if (pendingRectangleCorner) {
    painter.drawRect(QRectF(toScreen(*pendingRectangleCorner), toScreen(cursorWorld)).normalized());
  } else if (pendingCircleCenter) {
    const QPointF center = toScreen(*pendingCircleCenter);
    const double radius = QLineF(center, toScreen(cursorWorld)).length();
    painter.drawEllipse(center, radius, radius);
  }
}

void SketchEditorWidget::mousePressEvent(QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  const QPointF screenPoint = event->position();
#else
  const QPointF screenPoint = event->localPos();
#endif
  const QPointF worldPoint = toWorld(screenPoint);

  if (activeTool == Tool::Select) {
    selectedLine = nearbyLine(screenPoint);
    if (selectedLine) {
      selectedCircle.reset();
    } else {
      selectedCircle = nearbyCircle(screenPoint);
    }
    emit statusChanged(selectedLine || selectedCircle
                         ? tr("Entity selected — use Smart Dimension or Fix")
                         : tr("Select a sketch entity"));
  } else if (activeTool == Tool::Line) {
    const auto point = pointAtOrCreate(worldPoint);
    if (!pendingLineStart) {
      pendingLineStart = point;
    } else if (*pendingLineStart != point) {
      addInferredLine(*pendingLineStart, point);
      pendingLineStart = point;
    }
  } else if (activeTool == Tool::Rectangle) {
    if (!pendingRectangleCorner) {
      pendingRectangleCorner = worldPoint;
    } else {
      createRectangle(*pendingRectangleCorner, worldPoint);
      pendingRectangleCorner.reset();
      activeTool = Tool::Select;
      emit toolChanged(activeTool);
    }
  } else if (activeTool == Tool::Circle) {
    if (!pendingCircleCenter) {
      pendingCircleCenter = worldPoint;
    } else {
      createCircle(*pendingCircleCenter, worldPoint);
      pendingCircleCenter.reset();
      activeTool = Tool::Select;
      emit toolChanged(activeTool);
    }
  }

  setFocus();
  update();
}

void SketchEditorWidget::mouseMoveEvent(QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  cursorWorld = toWorld(event->position());
#else
  cursorWorld = toWorld(event->localPos());
#endif
  update();
}

void SketchEditorWidget::keyPressEvent(QKeyEvent *event)
{
  if (event->key() == Qt::Key_Escape) {
    clearTransientState();
    activeTool = Tool::Select;
    emit toolChanged(activeTool);
    emit statusChanged(tr("Select a sketch entity"));
    update();
    event->accept();
    return;
  }
  QWidget::keyPressEvent(event);
}

QPointF SketchEditorWidget::toWorld(const QPointF& screenPoint) const
{
  return {(screenPoint.x() - width() / 2.0) / pixelsPerUnit,
          -(screenPoint.y() - height() / 2.0) / pixelsPerUnit};
}

QPointF SketchEditorWidget::toScreen(const OpenSCAD::Sketch::Point& worldPoint) const
{
  return toScreen(QPointF(worldPoint.x, worldPoint.y));
}

QPointF SketchEditorWidget::toScreen(const QPointF& worldPoint) const
{
  return {width() / 2.0 + worldPoint.x() * pixelsPerUnit,
          height() / 2.0 - worldPoint.y() * pixelsPerUnit};
}

std::optional<OpenSCAD::Sketch::PointId> SketchEditorWidget::nearbyPoint(
  const QPointF& worldPoint) const
{
  const QPointF screenPoint = toScreen(worldPoint);
  for (const auto& point : sketchDocument.points()) {
    if (QLineF(screenPoint, toScreen(point)).length() <= PointSnapPixels) return point.id;
  }
  return std::nullopt;
}

std::optional<OpenSCAD::Sketch::LineId> SketchEditorWidget::nearbyLine(
  const QPointF& screenPoint) const
{
  double bestDistance = LinePickPixels;
  std::optional<OpenSCAD::Sketch::LineId> bestLine;
  for (const auto& line : sketchDocument.lines()) {
    const double distance = segmentDistance(screenPoint, toScreen(*sketchDocument.point(line.start)),
                                            toScreen(*sketchDocument.point(line.end)));
    if (distance <= bestDistance) {
      bestDistance = distance;
      bestLine = line.id;
    }
  }
  return bestLine;
}

std::optional<OpenSCAD::Sketch::CircleId> SketchEditorWidget::nearbyCircle(
  const QPointF& screenPoint) const
{
  double bestDistance = LinePickPixels;
  std::optional<OpenSCAD::Sketch::CircleId> bestCircle;
  for (const auto& circle : sketchDocument.circles()) {
    const auto *center = sketchDocument.point(circle.center);
    const double distance =
      std::abs(QLineF(screenPoint, toScreen(*center)).length() - circle.radius * pixelsPerUnit);
    if (distance <= bestDistance) {
      bestDistance = distance;
      bestCircle = circle.id;
    }
  }
  return bestCircle;
}

OpenSCAD::Sketch::PointId SketchEditorWidget::pointAtOrCreate(const QPointF& worldPoint)
{
  if (const auto existing = nearbyPoint(worldPoint)) return *existing;
  return sketchDocument.addPoint(worldPoint.x(), worldPoint.y());
}

void SketchEditorWidget::addInferredLine(OpenSCAD::Sketch::PointId start,
                                         OpenSCAD::Sketch::PointId end)
{
  sketchDocument.addLine(start, end);
  const auto *first = sketchDocument.point(start);
  const auto *second = sketchDocument.point(end);
  if (std::abs(second->y - first->y) <= InferenceTolerance) {
    sketchDocument.addHorizontal(start, end);
  } else if (std::abs(second->x - first->x) <= InferenceTolerance) {
    sketchDocument.addVertical(start, end);
  }
  updateSolveStatus();
}

void SketchEditorWidget::createRectangle(const QPointF& first, const QPointF& second)
{
  if (std::abs(second.x() - first.x()) <= 1e-9 || std::abs(second.y() - first.y()) <= 1e-9) {
    emit statusChanged(tr("Rectangle requires non-zero width and height"));
    return;
  }
  const auto p0 = sketchDocument.addPoint(first.x(), first.y());
  const auto p1 = sketchDocument.addPoint(second.x(), first.y());
  const auto p2 = sketchDocument.addPoint(second.x(), second.y());
  const auto p3 = sketchDocument.addPoint(first.x(), second.y());
  sketchDocument.addLine(p0, p1);
  sketchDocument.addLine(p1, p2);
  sketchDocument.addLine(p2, p3);
  sketchDocument.addLine(p3, p0);
  sketchDocument.addHorizontal(p0, p1);
  sketchDocument.addVertical(p1, p2);
  sketchDocument.addHorizontal(p2, p3);
  sketchDocument.addVertical(p3, p0);
  updateSolveStatus();
}

void SketchEditorWidget::createCircle(const QPointF& center, const QPointF& rim)
{
  const double radius = QLineF(center, rim).length();
  if (radius <= 1e-9) {
    emit statusChanged(tr("Circle requires a non-zero radius"));
    return;
  }
  const auto centerPoint = pointAtOrCreate(center);
  sketchDocument.addCircle(centerPoint, radius);
  updateSolveStatus();
}

void SketchEditorWidget::updateSolveStatus()
{
  lastSolve = sketchDocument.solve();
  switch (lastSolve.status) {
  case OpenSCAD::Sketch::SolveStatus::FullyConstrained:
    emit statusChanged(tr("Fully Defined"));
    break;
  case OpenSCAD::Sketch::SolveStatus::UnderConstrained:
    emit statusChanged(tr("Under Defined — %1 degree(s) of freedom").arg(lastSolve.degreesOfFreedom));
    break;
  case OpenSCAD::Sketch::SolveStatus::Conflicting:
    emit statusChanged(tr("Over Defined / conflicting relations"));
    break;
  case OpenSCAD::Sketch::SolveStatus::Empty:
    emit statusChanged(tr("Empty sketch"));
    break;
  }
}

void SketchEditorWidget::clearTransientState()
{
  pendingLineStart.reset();
  pendingRectangleCorner.reset();
  pendingCircleCenter.reset();
  selectedLine.reset();
  selectedCircle.reset();
}
