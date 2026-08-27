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
    if (currentNodeIndex >= 0) emit editDefinitionRequested(currentNodeIndex);
  });
}

void PropertyManagerDock::setModelRoot(const std::shared_ptr<AbstractNode>& root)
{
  modelRoot = root;
  clearSelection();
}

void PropertyManagerDock::clearSelection()
{
  currentNodeIndex = -1;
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

int PropertyManagerDock::selectedNodeIndex() const
{
  return currentNodeIndex;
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
