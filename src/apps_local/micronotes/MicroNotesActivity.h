// Ported from Sticky MicroNotes (MIT License)
#pragma once

#include <memory>

#include "../../activities/Activity.h"

class MicroNotesActivity final : public Activity {
 public:
  MicroNotesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~MicroNotesActivity() override;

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
