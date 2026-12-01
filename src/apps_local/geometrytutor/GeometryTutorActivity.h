// Ported from StickyOS Tutor7 (https://github.com/Sticky-OS/sticky-os)
// Copyright (c) 2026 The Sticky OS contributors — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class GeometryTutorActivity final : public Activity {
 public:
  GeometryTutorActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~GeometryTutorActivity() override;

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
