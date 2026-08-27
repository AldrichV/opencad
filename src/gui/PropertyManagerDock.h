#pragma once

#include <memory>

#include <QHash>
#include <QString>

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
  void clearSelection();
  void selectNode(int nodeIndex);

  [[nodiscard]] int selectedNodeIndex() const;
  [[nodiscard]] QString fieldValue(const QString& fieldName) const;

signals:
  void editDefinitionRequested(int nodeIndex);

private:
  void setField(const QString& fieldName, const QString& value);

  std::shared_ptr<AbstractNode> modelRoot;
  QHash<QString, QLabel *> valueLabels;
  QLabel *selectionTitle;
  QPushButton *editDefinitionButton;
  int currentNodeIndex{-1};
};
