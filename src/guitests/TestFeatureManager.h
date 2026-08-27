#pragma once

#include "UXTest.h"

class TestFeatureManager : public UXTest
{
  Q_OBJECT;

private slots:
  void matchesSolidWorks2025DefaultPartSequence();
  void reflectsParametricPartHistory();
  void reflectsEvaluatedModelTree();
  void activatesFeatureByNodeIdentifier();
};
