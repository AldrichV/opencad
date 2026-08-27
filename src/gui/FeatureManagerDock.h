#pragma once

#include <memory>

#include <QHash>
#include <QStringList>

#include "gui/Dock.h"

class AbstractNode;
class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

/**
 * SolidWorks-style FeatureManager backed by OpenSCAD's evaluated node tree.
 *
 * The dock deliberately uses AbstractNode identifiers instead of maintaining a
 * second model representation. This keeps source navigation and viewport
 * selection attached to the same tree that OpenSCAD renders.
 */
class FeatureManagerDock : public Dock
{
  Q_OBJECT

public:
  explicit FeatureManagerDock(QWidget *parent = nullptr);

  void rebuild(const std::shared_ptr<AbstractNode>& root, const QString& documentName);
  void clearModel();
  void selectNode(int nodeIndex);
  void activateNode(int nodeIndex);

  [[nodiscard]] int featureCount() const;
  [[nodiscard]] QStringList featureLabels() const;

signals:
  void nodeActivated(int nodeIndex);

private slots:
  void onItemClicked(QTreeWidgetItem *item, int column);
  void applyFilter(const QString& text);

private:
  QTreeWidgetItem *addEvaluatedNode(QTreeWidgetItem *parent, const std::shared_ptr<AbstractNode>& node);
  bool updateItemVisibility(QTreeWidgetItem *item, const QString& filter);
  QString featureLabel(const AbstractNode& node);
  QString featureBaseName(const AbstractNode& node) const;

  QLineEdit *filterEdit;
  QLabel *statusLabel;
  QTreeWidget *treeWidget;
  QHash<int, QTreeWidgetItem *> itemsByNodeId;
  QHash<QString, int> featureNameCounters;
  int evaluatedFeatureCount{0};
};
