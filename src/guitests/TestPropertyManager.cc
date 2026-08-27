#include "TestPropertyManager.h"

#include <memory>
#include <string>
#include <utility>

#include <QTest>
#include <QPushButton>
#include <QSignalSpy>

#include "core/ModuleInstantiation.h"
#include "core/node.h"
#include "gui/PropertyManagerDock.h"

namespace {

class PropertyTestNode : public AbstractNode
{
public:
  PropertyTestNode(const ModuleInstantiation *instantiation, std::string nodeName)
    : AbstractNode(instantiation), nodeName(std::move(nodeName))
  {
  }

  std::string name() const override { return nodeName; }

private:
  std::string nodeName;
};

struct PropertyTestModel
{
  ModuleInstantiation cubeInstantiation{"cube"};
  ModuleInstantiation extrudeInstantiation{"linear_extrude"};
  std::shared_ptr<RootNode> root{std::make_shared<RootNode>()};
  std::shared_ptr<PropertyTestNode> cube{
    std::make_shared<PropertyTestNode>(&cubeInstantiation, "cube")};
  std::shared_ptr<PropertyTestNode> extrude{
    std::make_shared<PropertyTestNode>(&extrudeInstantiation, "linear_extrude")};

  PropertyTestModel()
  {
    extrude->children.push_back(cube);
    root->children.push_back(extrude);
  }
};

}  // namespace

void TestPropertyManager::reflectsSelectedEvaluatedFeature()
{
  PropertyTestModel model;
  PropertyManagerDock dock;
  dock.setModelRoot(model.root);
  dock.selectNode(model.cube->index());

  QCOMPARE(dock.selectedNodeIndex(), model.cube->index());
  QCOMPARE(dock.fieldValue("Type"), QString("cube"));
  QCOMPARE(dock.fieldValue("Definition"), QString("cube()"));
  QCOMPARE(dock.fieldValue("Children"), QString("0"));
  QCOMPARE(dock.fieldValue("Path"), QString("root > linear_extrude > cube"));
}

void TestPropertyManager::reflectsSelectedParametricFeature()
{
  OpenSCAD::Sketch::Document profile;
  const auto p0 = profile.addPoint(0.0, 0.0);
  const auto p1 = profile.addPoint(10.0, 0.0);
  const auto p2 = profile.addPoint(10.0, 5.0);
  const auto p3 = profile.addPoint(0.0, 5.0);
  profile.addLine(p0, p1);
  profile.addLine(p1, p2);
  profile.addLine(p2, p3);
  profile.addLine(p3, p0);

  OpenSCAD::Part::Document part;
  const auto sketch = part.addSketch(profile);
  const auto boss = part.addBossExtrude(sketch);
  PropertyManagerDock dock;
  dock.setPartDocument(&part);
  dock.selectPartFeature(sketch);

  QVERIFY(dock.selectedPartFeatureId().has_value());
  QCOMPARE(*dock.selectedPartFeatureId(), sketch);
  QCOMPARE(dock.fieldValue("Type"), QString("Sketch"));
  QCOMPARE(dock.fieldValue("Definition"),
           QString("4 point(s), 4 line(s), 0 circle(s), 0 relation(s)"));
  QCOMPARE(dock.fieldValue("Children"), QString("1"));

  dock.selectPartFeature(boss);
  QCOMPARE(dock.fieldValue("Type"), QString("Boss-Extrude"));
  QVERIFY(dock.fieldValue("Definition").contains("Depth: 10"));

  auto *editButton = dock.findChild<QPushButton *>("propertyManagerEditDefinition");
  QVERIFY(editButton != nullptr);
  QSignalSpy editRequested(&dock, &PropertyManagerDock::editPartFeatureRequested);
  editButton->click();
  QCOMPARE(editRequested.count(), 1);
  QCOMPARE(editRequested.takeFirst().at(0).toULongLong(), static_cast<qulonglong>(boss));
}

void TestPropertyManager::rejectsUnknownNodeIdentifier()
{
  PropertyTestModel model;
  PropertyManagerDock dock;
  dock.setModelRoot(model.root);
  dock.selectNode(999999);

  QCOMPARE(dock.selectedNodeIndex(), -1);
  QCOMPARE(dock.fieldValue("Definition"), QString("-"));
}
