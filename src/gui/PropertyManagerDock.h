#pragma once

#include <memory>
#include <optional>

#include <QHash>
#include <QString>

#include "core/PartDocument.h"
#include "gui/Dock.h"

class AbstractNode;
class QLabel;
class QPushButton;

/**
 * SolidWorks-style PropertyManager for the selected evaluated feature.
 *
 * The panel reads the same AbstractNode graph used for rendering and source
 * navigation. It does not keep an independent property model, so selection
 * and displayed definition data cannot drift away from the compiled design.
 */
class PropertyManagerDock : public Dock
{
  Q_OBJECT

public:
  explicit PropertyManagerDock(QWidget *parent = nullptr);

  void setModelRoot(const std::shared_ptr<AbstractNode>& root);
  void setPartDocument(const OpenSCAD::Part::Document *part);
  void clearSelection();
  void selectNode(int nodeIndex);
  void selectPartFeature(OpenSCAD::Part::FeatureId featureId);

  [[nodiscard]] int selectedNodeIndex() const;
  [[nodiscard]] std::optional<OpenSCAD::Part::FeatureId> selectedPartFeatureId() const;
  [[nodiscard]] QString fieldValue(const QString& fieldName) const;

signals:
  void editDefinitionRequested(int nodeIndex);
  void editPartFeatureRequested(qulonglong featureId);

private:
  void setField(const QString& fieldName, const QString& value);

  std::shared_ptr<AbstractNode> modelRoot;
  const OpenSCAD::Part::Document *partDocument{nullptr};
  QHash<QString, QLabel *> valueLabels;
  QLabel *selectionTitle;
  QPushButton *editDefinitionButton;
  int currentNodeIndex{-1};
  std::optional<OpenSCAD::Part::FeatureId> currentPartFeatureId;
};
