// Ported from Sticky Stream Deck Controller (https://github.com/gokuxmaker/Sticky-Stream-Deck-Controller — MIT License)
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class StreamDeckActivity final : public Activity {
 public:
  StreamDeckActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~StreamDeckActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  int lastPressed_ = -1;
  uint32_t flashUntilMs_ = 0;
  bool fullRefresh_ = true;
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Portrait;
};
