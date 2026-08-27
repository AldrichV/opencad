#include "TestSketchEditor.h"

#include <algorithm>

#include <QSignalSpy>
#include <QTest>

#include "core/SketchDocument.h"
#include "gui/SketchEditorWidget.h"

void TestSketchEditor::createsClosedRectangleProfile()
{
  SketchEditorWidget editor;
  editor.resize(800, 600);
  editor.setTool(SketchEditorWidget::Tool::Rectangle);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(280, 230));
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(520, 370));

  QSignalSpy profileReady(&editor, &SketchEditorWidget::profileReady);
  QVERIFY(editor.finishSketch());
  QCOMPARE(profileReady.count(), 1);
  QVERIFY(profileReady.takeFirst().at(0).toString().startsWith("polygon(points=[["));
  QCOMPARE(editor.document().lines().size(), std::size_t(4));
}

void TestSketchEditor::createsCircularProfile()
{
  SketchEditorWidget editor;
  editor.resize(800, 600);
  editor.setTool(SketchEditorWidget::Tool::Circle);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(400, 300));
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(460, 300));

  QCOMPARE(editor.document().circles().size(), std::size_t(1));
  QSignalSpy profileReady(&editor, &SketchEditorWidget::profileReady);
  QVERIFY(editor.finishSketch());
  QCOMPARE(profileReady.count(), 1);
  QCOMPARE(profileReady.takeFirst().at(0).toString(), QString("circle(r=5);"));
}

void TestSketchEditor::loadsPersistentSketchForEditing()
{
  OpenSCAD::Sketch::Document sketch;
  const auto p0 = sketch.addPoint(0.0, 0.0);
  const auto p1 = sketch.addPoint(8.0, 0.0);
  const auto p2 = sketch.addPoint(8.0, 3.0);
  const auto p3 = sketch.addPoint(0.0, 3.0);
  sketch.addLine(p0, p1);
  sketch.addLine(p1, p2);
  sketch.addLine(p2, p3);
  sketch.addLine(p3, p0);

  SketchEditorWidget editor;
  editor.setDocument(sketch);
  QVERIFY(editor.tool() == SketchEditorWidget::Tool::Select);
  QCOMPARE(editor.document().points().size(), std::size_t(4));
  QCOMPARE(editor.document().lines().size(), std::size_t(4));
  QVERIFY(editor.finishSketch());
}

void TestSketchEditor::infersHorizontalLineRelation()
{
  SketchEditorWidget editor;
  editor.resize(800, 600);
  editor.setTool(SketchEditorWidget::Tool::Line);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(300, 300));
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(500, 302));

  const auto& constraints = editor.document().constraints();
  QVERIFY(std::any_of(constraints.begin(), constraints.end(), [](const auto& constraint) {
    return constraint.type == OpenSCAD::Sketch::ConstraintType::Horizontal;
  }));
}

void TestSketchEditor::rejectsOpenProfile()
{
  SketchEditorWidget editor;
  editor.resize(800, 600);
  editor.setTool(SketchEditorWidget::Tool::Line);
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(300, 300));
  QTest::mouseClick(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(500, 300));

  QSignalSpy profileReady(&editor, &SketchEditorWidget::profileReady);
  QVERIFY(!editor.finishSketch());
  QCOMPARE(profileReady.count(), 0);
}
