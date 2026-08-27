#pragma once

#include <optional>

#include <QMetaType>
#include <QPointF>
#include <QWidget>

#include "core/SketchDocument.h"

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

/** Interactive plane editor backed by the parametric sketch document. */
class SketchEditorWidget : public QWidget
{
  Q_OBJECT

public:
  enum class Tool { Select, Line, Rectangle, Circle };

  explicit SketchEditorWidget(QWidget *parent = nullptr);

  void newSketch();
  void setDocument(const OpenSCAD::Sketch::Document& document);
  void setTool(Tool tool);
  [[nodiscard]] Tool tool() const;
  [[nodiscard]] const OpenSCAD::Sketch::Document& document() const;
  [[nodiscard]] bool finishSketch();
  bool dimensionSelected(QWidget *dialogParent = nullptr);
  bool fixSelected();

signals:
  void profileReady(const QString& source);
  void statusChanged(const QString& status);
  void toolChanged(SketchEditorWidget::Tool tool);

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;

private:
  QPointF toWorld(const QPointF& screenPoint) const;
  QPointF toScreen(const OpenSCAD::Sketch::Point& worldPoint) const;
  QPointF toScreen(const QPointF& worldPoint) const;
  std::optional<OpenSCAD::Sketch::PointId> nearbyPoint(const QPointF& worldPoint) const;
  std::optional<OpenSCAD::Sketch::LineId> nearbyLine(const QPointF& screenPoint) const;
  std::optional<OpenSCAD::Sketch::CircleId> nearbyCircle(const QPointF& screenPoint) const;
  OpenSCAD::Sketch::PointId pointAtOrCreate(const QPointF& worldPoint);
  void addInferredLine(OpenSCAD::Sketch::PointId start, OpenSCAD::Sketch::PointId end);
  void createRectangle(const QPointF& first, const QPointF& second);
  void createCircle(const QPointF& center, const QPointF& rim);
  void updateSolveStatus();
  void clearTransientState();

  OpenSCAD::Sketch::Document sketchDocument;
  Tool activeTool{Tool::Select};
  std::optional<OpenSCAD::Sketch::PointId> pendingLineStart;
  std::optional<QPointF> pendingRectangleCorner;
  std::optional<QPointF> pendingCircleCenter;
  std::optional<OpenSCAD::Sketch::LineId> selectedLine;
  std::optional<OpenSCAD::Sketch::CircleId> selectedCircle;
  QPointF cursorWorld;
  OpenSCAD::Sketch::SolveResult lastSolve;
  double pixelsPerUnit{12.0};
};

Q_DECLARE_METATYPE(SketchEditorWidget::Tool)
