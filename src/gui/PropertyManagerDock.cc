#include "gui/PropertyManagerDock.h"

#include <deque>
#include <memory>

#include <QFormLayout>
#include <QFont>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

#include "core/ModuleInstantiation.h"
#include "core/node.h"

namespace {

QString displayName(const AbstractNode& node)
{
  QString name = QString::fromStdString(node.verbose_name()).trimmed();
  if (name.isEmpty()) name = QString::fromStdString(node.name());
  return name;
}

QString partFeatureTypeName(OpenSCAD::Part::FeatureType type)
{
  switch (type) {
  case OpenSCAD::Part::FeatureType::Sketch:      return QObject::tr("Sketch");
  case OpenSCAD::Part::FeatureType::BossExtrude: return QObject::tr("Boss-Extrude");
  case OpenSCAD::Part::FeatureType::CutExtrude:  return QObject::tr("Cut-Extrude");
  }
  return QObject::tr("Feature");
}

}  // namespace

PropertyManagerDock::PropertyManagerDock(QWidget *parent) : Dock(parent)
{
  setObjectName("propertyManagerDock");
  setMinimumWidth(250);

  auto *scrollArea = new QScrollArea(this);
  scrollArea->setWidgetResizable(true);
  scrollArea->setFrameShape(QFrame::NoFrame);

  auto *content = new QWidget(scrollArea);
  auto *layout = new QVBoxLayout(content);
  layout->setContentsMargins(8, 8, 8, 8);
  layout->setSpacing(8);

  selectionTitle = new QLabel(tr("No feature selected"), content);
  selectionTitle->setObjectName("propertyManagerSelectionTitle");
  QFont titleFont = selectionTitle->font();
  titleFont.setBold(true);
  selectionTitle->setFont(titleFont);
  selectionTitle->setWordWrap(true);
  layout->addWidget(selectionTitle);

  auto *form = new QFormLayout();
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);

  const QStringList fieldNames{tr("Type"), tr("Definition"), tr("Source"), tr("Path"),
                               tr("Children"), tr("Node ID")};
  for (const QString& fieldName : fieldNames) {
    auto *value = new QLabel(QStringLiteral("-"), content);
    value->setObjectName(QStringLiteral("propertyManager") + fieldName.simplified().remove(' '));
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    value->setWordWrap(true);
    valueLabels.insert(fieldName, value);
    form->addRow(fieldName + QStringLiteral(":"), value);
  }
  layout->addLayout(form);

  editDefinitionButton = new QPushButton(tr("Edit Definition"), content);
  editDefinitionButton->setObjectName("propertyManagerEditDefinition");
  editDefinitionButton->setEnabled(false);
  editDefinitionButton->setToolTip(tr("Open the source definition for the selected feature"));
  layout->addWidget(editDefinitionButton);
  layout->addStretch(1);

  scrollArea->setWidget(content);
  setWidget(scrollArea);

  connect(editDefinitionButton, &QPushButton::clicked, this, [this]() {
    if (currentPartFeatureId) {
      emit editPartFeatureRequested(*currentPartFeatureId);
    } else if (currentNodeIndex >= 0) {
      emit editDefinitionRequested(currentNodeIndex);
    }
  });
}

void PropertyManagerDock::setModelRoot(const std::shared_ptr<AbstractNode>& root)
{
  modelRoot = root;
  partDocument = nullptr;
  clearSelection();
}

void PropertyManagerDock::setPartDocument(const OpenSCAD::Part::Document *part)
{
  partDocument = part;
  modelRoot.reset();
  clearSelection();
}

void PropertyManagerDock::clearSelection()
{
  currentNodeIndex = -1;
  currentPartFeatureId.reset();
  selectionTitle->setText(tr("No feature selected"));
  for (auto *label : valueLabels) label->setText(QStringLiteral("-"));
  editDefinitionButton->setEnabled(false);
}

void PropertyManagerDock::selectNode(int nodeIndex)
{
  if (!modelRoot) {
    clearSelection();
    return;
  }

  std::deque<std::shared_ptr<const AbstractNode>> path;
  const auto node = modelRoot->getNodeByID(nodeIndex, path);
  if (!node) {
    clearSelection();
    return;
  }

  currentNodeIndex = nodeIndex;
  currentPartFeatureId.reset();
  const QString nodeName = displayName(*node);
  selectionTitle->setText(nodeName);
  setField(tr("Type"), nodeName);
  setField(tr("Definition"), QString::fromStdString(node->toString()));
  setField(tr("Children"), QString::number(node->getChildren().size()));
  setField(tr("Node ID"), QString::number(nodeIndex));

  QStringList hierarchy;
  for (auto it = path.crbegin(); it != path.crend(); ++it) hierarchy.append(displayName(**it));
  setField(tr("Path"), hierarchy.join(QStringLiteral(" > ")));

  bool hasSourceLocation = false;
  if (node->modinst && !node->modinst->location().isNone()) {
    const auto& location = node->modinst->location();
    const QString filename = QString::fromStdString(location.fileName());
    setField(tr("Source"), tr("%1:%2:%3").arg(filename).arg(location.firstLine()).arg(
                               location.firstColumn()));
    hasSourceLocation = true;
  } else {
    setField(tr("Source"), tr("Generated / no source location"));
  }
  editDefinitionButton->setEnabled(hasSourceLocation);
}

void PropertyManagerDock::selectPartFeature(OpenSCAD::Part::FeatureId featureId)
{
  if (!partDocument) {
    clearSelection();
    return;
  }
  const auto *feature = partDocument->feature(featureId);
  if (!feature) {
    clearSelection();
    return;
  }

  currentNodeIndex = -1;
  currentPartFeatureId = featureId;
  const QString featureName = QString::fromStdString(feature->name);
  const QString typeName = partFeatureTypeName(feature->type);
  selectionTitle->setText(featureName);
  setField(tr("Type"), typeName);
  setField(tr("Source"), tr("Native parametric part feature"));
  setField(tr("Path"), tr("Part > %1").arg(featureName));
  setField(tr("Node ID"), QString::number(featureId));

  int dependentCount = 0;
  for (const auto& candidate : partDocument->features())
    if (candidate.profileFeature && *candidate.profileFeature == featureId) ++dependentCount;
  setField(tr("Children"), QString::number(dependentCount));

  if (feature->type == OpenSCAD::Part::FeatureType::Sketch) {
    setField(tr("Definition"),
             tr("%1 point(s), %2 line(s), %3 circle(s), %4 relation(s)")
               .arg(feature->sketch.points().size())
               .arg(feature->sketch.lines().size())
               .arg(feature->sketch.circles().size())
               .arg(feature->sketch.constraints().size()));
  } else {
    const QString endCondition = feature->extrude.endCondition == OpenSCAD::Part::EndCondition::Blind
                                   ? tr("Blind")
                                   : tr("Mid Plane");
    setField(tr("Definition"),
             tr("Depth: %1 mm; End condition: %2; Reverse direction: %3")
               .arg(feature->extrude.depth)
               .arg(endCondition)
               .arg(feature->extrude.reverseDirection ? tr("Yes") : tr("No")));
  }
  editDefinitionButton->setEnabled(true);
}

int PropertyManagerDock::selectedNodeIndex() const
{
  return currentNodeIndex;
}

std::optional<OpenSCAD::Part::FeatureId> PropertyManagerDock::selectedPartFeatureId() const
{
  return currentPartFeatureId;
}

QString PropertyManagerDock::fieldValue(const QString& fieldName) const
{
  auto *label = valueLabels.value(fieldName, nullptr);
  return label ? label->text() : QString();
}

void PropertyManagerDock::setField(const QString& fieldName, const QString& value)
{
  auto *label = valueLabels.value(fieldName, nullptr);
  if (label) label->setText(value);
}
