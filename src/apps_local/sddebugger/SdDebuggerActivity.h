// Ported from Sticky SD Card Debugger (MIT License)
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class SdDebuggerActivity final : public Activity {
 public:
  SdDebuggerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~SdDebuggerActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void runProbe();

  bool sdReady_ = false;
  uint64_t freeBytes_ = 0;
  int rootCount_ = 0;
  int bookCount_ = 0;
  int recipeCount_ = 0;
  bool rwOk_ = false;
  uint32_t writeMs_ = 0;
  uint32_t readMs_ = 0;
  uint16_t batPct_ = 0;
  uint16_t batMv_ = 0;
  bool batCharging_ = false;
  bool fullRefresh_ = true;
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Portrait;
};
