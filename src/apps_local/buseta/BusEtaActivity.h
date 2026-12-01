// Ported from reTerminal Sticky Bus ETA (https://github.com/Clair2929/reterminal-sticky-bus-eta — MIT License)
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class BusEtaActivity final : public Activity {
 public:
  BusEtaActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~BusEtaActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Portrait;
};
