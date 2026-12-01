// Ported from Pregnancy Journal (https://github.com/sky18Dragon/Pregnancy-Journal)
// Copyright (c) 2026 limengdu — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class PregnancyActivity final : public Activity {
 public:
  PregnancyActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~PregnancyActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Portrait;
};
