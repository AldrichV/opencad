#pragma once

#include "UXTest.h"

class TestSketchEditor : public UXTest
{
  Q_OBJECT;

private slots:
  void createsClosedRectangleProfile();
  void infersHorizontalLineRelation();
  void rejectsOpenProfile();
};
