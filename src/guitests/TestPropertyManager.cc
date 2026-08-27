#include "TestPropertyManager.h"

#include <memory>
#include <string>
#include <utility>

#include <QTest>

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

void TestPropertyManager::rejectsUnknownNodeIdentifier()
{
  PropertyTestModel model;
  PropertyManagerDock dock;
  dock.setModelRoot(model.root);
  dock.selectNode(999999);

  QCOMPARE(dock.selectedNodeIndex(), -1);
  QCOMPARE(dock.fieldValue("Definition"), QString("-"));
}
