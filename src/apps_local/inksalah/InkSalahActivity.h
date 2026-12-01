// Ported from InkSalah (https://github.com/limengdu/reTerminal_Sticky_InkSalah)
// Copyright (c) 2026 limengdu — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class InkSalahActivity final : public Activity {
 public:
  InkSalahActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~InkSalahActivity() override;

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
