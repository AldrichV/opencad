#pragma once

#include "UXTest.h"

class TestPropertyManager : public UXTest
{
  Q_OBJECT;

private slots:
  void reflectsSelectedEvaluatedFeature();
  void reflectsSelectedParametricFeature();
  void rejectsUnknownNodeIdentifier();
};
