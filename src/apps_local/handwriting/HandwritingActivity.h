// Ported from Sticky Handwriting Pad (https://github.com/limengdu/reterminal_sticky_handwriting_pad)
// Copyright (c) 2026 limengdu — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class HandwritingActivity final : public Activity {
 public:
  HandwritingActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~HandwritingActivity() override;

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
