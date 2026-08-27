#include "TestFeatureManager.h"

#include <memory>
#include <string>
#include <utility>

#include <QSignalSpy>
#include <QStringList>
#include <QTest>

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

}  // namespace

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
