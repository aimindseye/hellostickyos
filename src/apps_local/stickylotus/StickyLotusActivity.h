// Ported from Sticky Lotus (https://github.com/inkOne/sticky-lotus)
// Copyright (c) 2026 ink — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class StickyLotusActivity final : public Activity {
 public:
  StickyLotusActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~StickyLotusActivity() override;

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
  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Orientation::Portrait;
};
