// Ported from Sticky Lab (https://github.com/markussstaub-dot/sticky-lab)
// Copyright (c) 2026 markussstaub-dot — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class StickyLabActivity final : public Activity {
 public:
  StickyLabActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~StickyLabActivity() override;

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
