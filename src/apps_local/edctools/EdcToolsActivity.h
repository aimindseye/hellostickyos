// Ported from EDC Sticky (https://github.com/markussstaub-dot/reterminal-sticky) & Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 markussstaub-dot, z4b333 — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class EdcToolsActivity final : public Activity {
 public:
  EdcToolsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~EdcToolsActivity() override;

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
