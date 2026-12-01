// Ported from Sticky Tiempo / Weather (https://github.com/estebangel-crypto/sticky-weather)
// Copyright (c) 2026 estebangel-crypto — MIT License
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class WeatherActivity final : public Activity {
 public:
  WeatherActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~WeatherActivity() override;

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
