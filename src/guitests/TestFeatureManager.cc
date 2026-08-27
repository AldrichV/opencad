#include "TestFeatureManager.h"

#include <memory>
#include <string>
#include <utility>

#include <QSignalSpy>
#include <QStringList>
#include <QTest>
#include <QTreeWidget>

#include "core/ModuleInstantiation.h"
#include "core/node.h"
#include "gui/FeatureManagerDock.h"

namespace {

class NamedTestNode : public AbstractNode
{
public:
  NamedTestNode(const ModuleInstantiation *instantiation, std::string nodeName)
    : AbstractNode(instantiation), nodeName(std::move(nodeName))
  {
  }

  std::string name() const override { return nodeName; }

private:
  std::string nodeName;
};

struct TestModel
{
  ModuleInstantiation cubeInstantiation{"cube"};
  ModuleInstantiation extrudeInstantiation{"linear_extrude"};
  std::shared_ptr<RootNode> root{std::make_shared<RootNode>()};
  std::shared_ptr<NamedTestNode> cube{
    std::make_shared<NamedTestNode>(&cubeInstantiation, "cube")};
  std::shared_ptr<NamedTestNode> extrude{
    std::make_shared<NamedTestNode>(&extrudeInstantiation, "linear_extrude")};

  TestModel()
  {
    extrude->children.push_back(cube);
    root->children.push_back(extrude);
  }
};

OpenSCAD::Sketch::Document rectangleProfile()
{
  OpenSCAD::Sketch::Document sketch;
  const auto p0 = sketch.addPoint(0.0, 0.0);
  const auto p1 = sketch.addPoint(10.0, 0.0);
  const auto p2 = sketch.addPoint(10.0, 5.0);
  const auto p3 = sketch.addPoint(0.0, 5.0);
  sketch.addLine(p0, p1);
  sketch.addLine(p1, p2);
  sketch.addLine(p2, p3);
  sketch.addLine(p3, p0);
  return sketch;
}

}  // namespace

void TestFeatureManager::matchesSolidWorks2025DefaultPartSequence()
{
  TestModel model;
  FeatureManagerDock dock;
  dock.rebuild(model.root, "Part1");

  auto *tree = dock.findChild<QTreeWidget *>("featureManagerTree");
  QVERIFY(tree != nullptr);
  QCOMPARE(tree->topLevelItemCount(), 1);
  const auto *part = tree->topLevelItem(0);
  const QStringList expected{"Comments",       "Favorites",          "History",
                             "Selection Sets", "Sensors",            "Design Binder",
                             "Annotations",    "Surface Bodies",     "Solid Bodies",
                             "Lights and Cameras", "Markups",        "Equations",
                             "Material <not specified>", "Front Plane", "Top Plane",
                             "Right Plane",    "Origin"};
  QVERIFY(part->childCount() >= expected.size());
  for (int index = 0; index < expected.size(); ++index) {
    QCOMPARE(part->child(index)->text(0), expected.at(index));
  }
}

void TestFeatureManager::reflectsParametricPartHistory()
{
  OpenSCAD::Part::Document part;
  const auto sketch = part.addSketch(rectangleProfile());
  const auto boss = part.addBossExtrude(sketch);
  FeatureManagerDock dock;
  dock.rebuildPart(part, "Part1");

  auto *tree = dock.findChild<QTreeWidget *>("featureManagerTree");
  QVERIFY(tree != nullptr);
  const auto *root = tree->topLevelItem(0);
  QCOMPARE(root->child(17)->text(0), QString("Sketch1"));
  QCOMPARE(root->child(18)->text(0), QString("Boss-Extrude1"));
  QCOMPARE(dock.featureCount(), 2);

  QSignalSpy activated(&dock, &FeatureManagerDock::partFeatureActivated);
  dock.activatePartFeature(boss);
  QCOMPARE(activated.count(), 1);
  QCOMPARE(activated.takeFirst().at(0).toULongLong(), static_cast<qulonglong>(boss));
}

void TestFeatureManager::reflectsEvaluatedModelTree()
{
  TestModel model;
  FeatureManagerDock dock;
  dock.rebuild(model.root, "Bracket.scad");

  QCOMPARE(dock.featureCount(), 2);
  QCOMPARE(dock.featureLabels(), QStringList({"Boss-Extrude1", "Cube1"}));
}

void TestFeatureManager::activatesFeatureByNodeIdentifier()
{
  TestModel model;
  FeatureManagerDock dock;
  dock.rebuild(model.root, "Bracket.scad");

  QSignalSpy activated(&dock, &FeatureManagerDock::nodeActivated);
  dock.activateNode(model.cube->index());

  QCOMPARE(activated.count(), 1);
  QCOMPARE(activated.takeFirst().at(0).toInt(), model.cube->index());
}
