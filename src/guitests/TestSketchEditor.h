#pragma once

#include "UXTest.h"

class TestSketchEditor : public UXTest
{
  Q_OBJECT;

private slots:
  void createsClosedRectangleProfile();
  void createsCircularProfile();
  void loadsPersistentSketchForEditing();
  void infersHorizontalLineRelation();
  void rejectsOpenProfile();
};
