#pragma once

#include "UXTest.h"

class TestFeatureManager : public UXTest
{
  Q_OBJECT;

private slots:
  void reflectsEvaluatedModelTree();
  void activatesFeatureByNodeIdentifier();
};
