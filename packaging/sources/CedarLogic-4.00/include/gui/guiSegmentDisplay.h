#pragma once
#include "guiGate.h"

// Each input drives one physical segment; no numeric/character decoder is hidden.
class guiGateSEGMENT_DISPLAY : public guiGate {
public:
  void drawToScene(cl::render::Scene&, const cl::render::RenderStyle&) override;
  unsigned long long appearanceHash() const override;
private:
  bool busLayout() const;
  int segmentCount() const;
  bool activeLow() const;
};
