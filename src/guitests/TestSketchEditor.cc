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
