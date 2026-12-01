// Ported from Sticky Lab / EDC Sticky (burgduell.h)
// Copyright (c) 2026 markussstaub-dot — MIT License
#pragma once

#include <cstdint>
#include <memory>

#include "../../activities/Activity.h"

class CastleDuelActivity final : public Activity {
 public:
  CastleDuelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~CastleDuelActivity() override;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  bool allowsEdgeBack() const override { return true; }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int kW = 800;
  static constexpr int kH = 480;
  static constexpr int kHeaderH = 54;
  static constexpr int kFieldY = kHeaderH + 4;
  static constexpr int kHudY = 408;
  static constexpr int kFieldH = kHudY - kFieldY;
  static constexpr int kCastleW = 46;
  static constexpr int kCastleH = 40;
  static constexpr int kMaxTrail = 400;

  int16_t terrain_[kW]{};
  int castleX_[2]{70, kW - 70};
  int hp_[2]{3, 3};
  int turn_ = 0;
  int angle_[2]{45, 45};
  int power_[2]{55, 55};
  int wind_ = 0;
  bool vsAi_ = true;
  bool gameOver_ = false;
  int turns_ = 0;
  bool aiPending_ = false;
  uint32_t aiAtMs_ = 0;
  bool fullRefresh_ = true;

  int16_t trailX_[kMaxTrail]{};
  int16_t trailY_[kMaxTrail]{};
  int trailCount_ = 0;
  char statusMsg_[64]{};

  GfxRenderer::Orientation savedOrientation_ = GfxRenderer::Orientation::Portrait;

  void newWorld();
  void cannonPos(int player, int& x, int& y) const;
  int simulateShot(int player, int ang, int pwr, int& hitX, int& hitY, bool recordTrail);
  void carveCrater(int cx, int cy, int r);
  void fireShot();
  void runAiTurn();
  void drawCastle(int player) const;
  void drawField(bool showAim) const;
  void drawHud() const;
  bool handleTap(int x, int y);
};
