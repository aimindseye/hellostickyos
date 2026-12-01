// CrossNext Activity wrapper for PocketBGG (from PocketPlay v0.7.0)
// Copyright (c) 2026 Srijith — MIT License
#pragma once

#include <memory>

#include "../../../../activities/Activity.h"

class App;

namespace pocketplay {

class PocketBggActivity final : public Activity {
 public:
  PocketBggActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~PocketBggActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  bool preventAutoSleep() override;
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  App& app_;
  bool dirty_ = true;
  bool fullRefresh_ = true;
  bool waitingForWifi_ = false;

  void applyResult(int res);
};

}  // namespace pocketplay
