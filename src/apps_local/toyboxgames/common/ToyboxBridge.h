// Shared CrossNext <-> Toybox ToolsCanvas/ToolsHost bridge for ported Toybox games & tools.
// Original Toybox engine: https://github.com/z4b333/sticky-toybox (MIT License)
#pragma once

#include <memory>

#include "../../../activities/Activity.h"

class ToolApp;

namespace toyboxport {

class ToyboxAppActivity : public Activity {
 public:
  ToyboxAppActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* activityName,
                    const char* prefsNamespace, std::unique_ptr<ToolApp> app);
  ~ToyboxAppActivity() override;

  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool drawsOwnStationeryFrame() const override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::string prefsNs_;
  std::unique_ptr<ToolApp> app_;
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Portrait;
};

}  // namespace toyboxport
