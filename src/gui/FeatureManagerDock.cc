#include "gui/FeatureManagerDock.h"

#include <memory>
#include <string>

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QStyle>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>

#include "core/node.h"

namespace {

constexpr int NodeIndexRole = Qt::UserRole;
constexpr int PartFeatureIdRole = Qt::UserRole + 1;

QString titleCase(QString value)
{
  value.replace('_', ' ');
  if (!value.isEmpty()) value[0] = value[0].toUpper();
  return value;
}

QTreeWidgetItem *addReferenceItem(QTreeWidgetItem *parent, const QString& label, const QIcon& icon)
{
  auto *item = new QTreeWidgetItem(parent, QStringList(label));
  item->setIcon(0, icon);
  item->setForeground(0, QBrush(QColor(95, 95, 95)));
  return item;
}

}  // namespace

FeatureManagerDock::FeatureManagerDock(QWidget *parent) : Dock(parent)
{
  setObjectName("featureManagerDock");
  setMinimumWidth(250);

  auto *content = new QWidget(this);
  auto *layout = new QVBoxLayout(content);
  layout->setContentsMargins(6, 6, 6, 6);
  layout->setSpacing(5);

  filterEdit = new QLineEdit(content);
  filterEdit->setObjectName("featureManagerFilter");
  filterEdit->setClearButtonEnabled(true);
  filterEdit->setPlaceholderText(tr("Filter features"));
  filterEdit->setToolTip(tr("Filter the evaluated feature tree"));
  layout->addWidget(filterEdit);

  treeWidget = new QTreeWidget(content);
  treeWidget->setObjectName("featureManagerTree");
  treeWidget->setHeaderHidden(true);
  treeWidget->setAnimated(true);
  treeWidget->setUniformRowHeights(true);
  treeWidget->setSelectionMode(QAbstractItemView::SingleSelection);
  layout->addWidget(treeWidget, 1);

  statusLabel = new QLabel(tr("No evaluated model"), content);
  statusLabel->setObjectName("featureManagerStatus");
  statusLabel->setStyleSheet("color: palette(mid); padding: 2px;");
  layout->addWidget(statusLabel);

  setWidget(content);

  connect(filterEdit, &QLineEdit::textChanged, this, &FeatureManagerDock::applyFilter);
  connect(treeWidget, &QTreeWidget::itemClicked, this, &FeatureManagerDock::onItemClicked);
}

void FeatureManagerDock::clearModel()
{
  const QSignalBlocker blocker(treeWidget);
  treeWidget->clear();
  itemsByNodeId.clear();
  itemsByPartFeatureId.clear();
  featureNameCounters.clear();
  evaluatedFeatureCount = 0;
  statusLabel->setText(tr("No evaluated model"));
}

void FeatureManagerDock::rebuild(const std::shared_ptr<AbstractNode>& root, const QString& documentName)
{
  clearModel();
  auto *partItem = createPartRoot(documentName);

  if (root && root->name() == "root") {
    for (const auto& child : root->getChildren()) {
      addEvaluatedNode(partItem, child);
    }
  } else if (root) {
    // An explicit OpenSCAD root modifier can make a feature node the evaluated root.
    addEvaluatedNode(partItem, root);
  }

  partItem->setExpanded(true);
  statusLabel->setText(tr("%1 evaluated feature(s)").arg(evaluatedFeatureCount));
  applyFilter(filterEdit->text());
}

QTreeWidgetItem *FeatureManagerDock::createPartRoot(const QString& documentName)
{
  const QString partName = documentName.trimmed().isEmpty() ? tr("Untitled Part") : documentName;
  auto *partItem = new QTreeWidgetItem(treeWidget, QStringList(partName));
  partItem->setIcon(0, style()->standardIcon(QStyle::SP_ComputerIcon));
  partItem->setToolTip(0, tr("Active part document"));

  // Order captured from a new SOLIDWORKS 2025 SP5 part (33.5.0) through
  // IModelDoc2::FirstFeature after creating Sketch1 and Boss-Extrude1.
  addReferenceItem(partItem, tr("Comments"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Favorites"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("History"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Selection Sets"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Sensors"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Design Binder"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Annotations"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Surface Bodies"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Solid Bodies"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Lights and Cameras"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Markups"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Equations"), style()->standardIcon(QStyle::SP_DirIcon));
  addReferenceItem(partItem, tr("Material <not specified>"),
                   style()->standardIcon(QStyle::SP_FileDialogInfoView));
  addReferenceItem(partItem, tr("Front Plane"), style()->standardIcon(QStyle::SP_FileIcon));
  addReferenceItem(partItem, tr("Top Plane"), style()->standardIcon(QStyle::SP_FileIcon));
  addReferenceItem(partItem, tr("Right Plane"), style()->standardIcon(QStyle::SP_FileIcon));
  addReferenceItem(partItem, tr("Origin"), style()->standardIcon(QStyle::SP_DialogResetButton));
  return partItem;
}

void FeatureManagerDock::rebuildPart(const OpenSCAD::Part::Document& part,
                                     const QString& documentName)
{
  clearModel();
  auto *partItem = createPartRoot(documentName);
  for (const auto& feature : part.features()) {
    auto *item = new QTreeWidgetItem(partItem, QStringList(QString::fromStdString(feature.name)));
    item->setData(0, PartFeatureIdRole, QVariant::fromValue<qulonglong>(feature.id));
    item->setIcon(0, style()->standardIcon(feature.type == OpenSCAD::Part::FeatureType::Sketch
                                             ? QStyle::SP_FileIcon
                                             : QStyle::SP_DirIcon));
    if (feature.suppressed) {
      item->setForeground(0, QBrush(QColor(145, 145, 145)));
      item->setToolTip(0, tr("Suppressed feature"));
    }
    itemsByPartFeatureId.insert(feature.id, item);
    ++evaluatedFeatureCount;
  }
  partItem->setExpanded(true);
  statusLabel->setText(tr("%1 parametric feature(s)").arg(evaluatedFeatureCount));
  applyFilter(filterEdit->text());
}

QTreeWidgetItem *FeatureManagerDock::addEvaluatedNode(QTreeWidgetItem *parent,
                                                       const std::shared_ptr<AbstractNode>& node)
{
  if (!node) return nullptr;

  auto *item = new QTreeWidgetItem(parent, QStringList(featureLabel(*node)));
  item->setData(0, NodeIndexRole, node->index());
  item->setIcon(0, style()->standardIcon(node->getChildren().empty() ? QStyle::SP_FileIcon
                                                                     : QStyle::SP_DirIcon));
  item->setToolTip(0, QString::fromStdString(node->toString()));
  itemsByNodeId.insert(node->index(), item);
  evaluatedFeatureCount++;

  for (const auto& child : node->getChildren()) {
    addEvaluatedNode(item, child);
  }
  return item;
}

QString FeatureManagerDock::featureLabel(const AbstractNode& node)
{
  const QString baseName = featureBaseName(node);
  const int sequence = featureNameCounters.value(baseName, 0) + 1;
  featureNameCounters.insert(baseName, sequence);
  return QStringLiteral("%1%2").arg(baseName).arg(sequence);
}

QString FeatureManagerDock::featureBaseName(const AbstractNode& node) const
{
  QString sourceName = QString::fromStdString(node.verbose_name()).trimmed();
  if (sourceName.startsWith("module ")) sourceName.remove(0, 7);
  if (sourceName.isEmpty() && node.modinst) sourceName = QString::fromStdString(node.modinst->name());
  if (sourceName.isEmpty()) sourceName = QString::fromStdString(node.name());

  const QString key = sourceName.toLower();
  if (key == "linear_extrude") return tr("Boss-Extrude");
  if (key == "rotate_extrude") return tr("Revolve");
  if (key == "difference") return tr("Cut-Difference");
  if (key == "intersection") return tr("Combine-Intersect");
  if (key == "union") return tr("Combine-Union");
  if (key == "projection") return tr("Projected-Sketch");
  if (key == "offset") return tr("Offset");
  if (key == "hull") return tr("Boundary-Hull");
  if (key == "minkowski") return tr("Minkowski");
  if (key == "translate") return tr("Move-Copy");
  if (key == "rotate") return tr("Rotate");
  if (key == "mirror") return tr("Mirror");
  if (key == "scale" || key == "resize") return tr("Scale");
  if (key == "multmatrix") return tr("Transform");
  return titleCase(sourceName);
}

void FeatureManagerDock::onItemClicked(QTreeWidgetItem *item, int)
{
  if (!item) return;
  const QVariant nodeIndex = item->data(0, NodeIndexRole);
  if (nodeIndex.isValid()) {
    emit nodeActivated(nodeIndex.toInt());
    return;
  }
  const QVariant partFeatureId = item->data(0, PartFeatureIdRole);
  if (partFeatureId.isValid()) emit partFeatureActivated(partFeatureId.toULongLong());
}

void FeatureManagerDock::selectNode(int nodeIndex)
{
  auto *item = itemsByNodeId.value(nodeIndex, nullptr);
  if (!item) return;
  const QSignalBlocker blocker(treeWidget);
  treeWidget->setCurrentItem(item);
  treeWidget->scrollToItem(item, QAbstractItemView::PositionAtCenter);
}

void FeatureManagerDock::selectPartFeature(OpenSCAD::Part::FeatureId featureId)
{
  auto *item = itemsByPartFeatureId.value(featureId, nullptr);
  if (!item) return;
  const QSignalBlocker blocker(treeWidget);
  treeWidget->setCurrentItem(item);
  treeWidget->scrollToItem(item, QAbstractItemView::PositionAtCenter);
}

void FeatureManagerDock::activateNode(int nodeIndex)
{
  if (!itemsByNodeId.contains(nodeIndex)) return;
  selectNode(nodeIndex);
  emit nodeActivated(nodeIndex);
}

void FeatureManagerDock::activatePartFeature(OpenSCAD::Part::FeatureId featureId)
{
  if (!itemsByPartFeatureId.contains(featureId)) return;
  selectPartFeature(featureId);
  emit partFeatureActivated(featureId);
}

void FeatureManagerDock::applyFilter(const QString& text)
{
  const QString filter = text.trimmed();
  for (int i = 0; i < treeWidget->topLevelItemCount(); ++i) {
    updateItemVisibility(treeWidget->topLevelItem(i), filter);
  }
}

bool FeatureManagerDock::updateItemVisibility(QTreeWidgetItem *item, const QString& filter)
{
  if (!item) return false;
  bool childMatches = false;
  for (int i = 0; i < item->childCount(); ++i) {
    childMatches = updateItemVisibility(item->child(i), filter) || childMatches;
  }

  const bool selfMatches = filter.isEmpty() || item->text(0).contains(filter, Qt::CaseInsensitive);
  const bool visible = selfMatches || childMatches;
  item->setHidden(!visible);
  if (!filter.isEmpty() && visible) item->setExpanded(true);
  return visible;
}

int FeatureManagerDock::featureCount() const
{
  return evaluatedFeatureCount;
}

QStringList FeatureManagerDock::featureLabels() const
{
  QStringList result;
  for (auto it = itemsByNodeId.constBegin(); it != itemsByNodeId.constEnd(); ++it) {
    result.append(it.value()->text(0));
  }
  result.sort(Qt::CaseInsensitive);
  return result;
}
