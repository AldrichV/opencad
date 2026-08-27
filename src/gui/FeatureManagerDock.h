#pragma once

#include <memory>

#include <QHash>
#include <QStringList>

#include "core/PartDocument.h"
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
  void rebuildPart(const OpenSCAD::Part::Document& part, const QString& documentName);
  void clearModel();
  void selectNode(int nodeIndex);
  void selectPartFeature(OpenSCAD::Part::FeatureId featureId);
  void activateNode(int nodeIndex);
  void activatePartFeature(OpenSCAD::Part::FeatureId featureId);

  [[nodiscard]] int featureCount() const;
  [[nodiscard]] QStringList featureLabels() const;

signals:
  void nodeActivated(int nodeIndex);
  void partFeatureActivated(qulonglong featureId);

private slots:
  void onItemClicked(QTreeWidgetItem *item, int column);
  void applyFilter(const QString& text);

private:
  QTreeWidgetItem *addEvaluatedNode(QTreeWidgetItem *parent, const std::shared_ptr<AbstractNode>& node);
  QTreeWidgetItem *createPartRoot(const QString& documentName);
  bool updateItemVisibility(QTreeWidgetItem *item, const QString& filter);
  QString featureLabel(const AbstractNode& node);
  QString featureBaseName(const AbstractNode& node) const;

  QLineEdit *filterEdit;
  QLabel *statusLabel;
  QTreeWidget *treeWidget;
  QHash<int, QTreeWidgetItem *> itemsByNodeId;
  QHash<qulonglong, QTreeWidgetItem *> itemsByPartFeatureId;
  QHash<QString, int> featureNameCounters;
  int evaluatedFeatureCount{0};
};
