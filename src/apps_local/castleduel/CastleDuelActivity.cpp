// Ported from Sticky Lab / EDC Sticky (burgduell.h)
// Copyright (c) 2026 markussstaub-dot — MIT License
#include "CastleDuelActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../../components/UITheme.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxText.h"

namespace {

constexpr float kDegToRad = 3.14159265f / 180.0f;

constexpr int kFireX = 748;
constexpr int kFireY = 444;
constexpr int kFireR = 32;

constexpr int kModeX = 12;
constexpr int kModeY = 420;
constexpr int kModeW = 148;
constexpr int kModeH = 48;

constexpr int kBtnY = 450;
constexpr int kBtnR = 20;
constexpr int kAngleMinusX = 198;
constexpr int kAnglePlusX = 312;
constexpr int kPowerMinusX = 398;
constexpr int kPowerPlusX = 512;

bool isViLang() { return I18N.getLanguage() == Language::VI; }

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool inCircle(int x, int y, int cx, int cy, int r) {
  const int dx = x - cx;
  const int dy = y - cy;
  return dx * dx + dy * dy <= r * r;
}

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

}  // namespace

CastleDuelActivity::CastleDuelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("CastleDuel", renderer, mappedInput) {}

CastleDuelActivity::~CastleDuelActivity() {
  renderer.setOrientation(savedOrientation_);
}

std::unique_ptr<Activity> CastleDuelActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<CastleDuelActivity>(renderer, mappedInput);
}

void CastleDuelActivity::onEnter() {
  Activity::onEnter();
  mappedInput.setEdgeBackEnabled(true);
  toybox::ensureFonts(renderer);
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::LandscapeCounterClockwise);
  newWorld();
  fullRefresh_ = true;
  requestUpdate();
}

void CastleDuelActivity::onExit() {
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void CastleDuelActivity::newWorld() {
  const float a1 = static_cast<float>(random(10, 40));
  const float a2 = static_cast<float>(random(5, 25));
  const float p1 = static_cast<float>(random(0, 628)) / 100.0f;
  const float p2 = static_cast<float>(random(0, 628)) / 100.0f;
  const float f1 = static_cast<float>(random(6, 14)) / 1000.0f;
  const float f2 = static_cast<float>(random(15, 30)) / 1000.0f;

  for (int x = 0; x < kW; ++x) {
    const float h = 328.0f - a1 * std::sin(x * f1 + p1) - a2 * std::sin(x * f2 + p2) -
                    40.0f * std::sin(x * 3.14159265f / kW);
    terrain_[x] = static_cast<int16_t>(clampInt(static_cast<int>(std::lround(h)), kFieldY + 60, kHudY - 24));
  }

  castleX_[0] = 70;
  castleX_[1] = kW - 70;
  for (int b = 0; b < 2; ++b) {
    const int16_t y = terrain_[castleX_[b]];
    for (int x = castleX_[b] - kCastleW / 2 - 6; x <= castleX_[b] + kCastleW / 2 + 6; ++x) {
      terrain_[x] = y;
    }
  }

  hp_[0] = 3;
  hp_[1] = 3;
  turn_ = 0;
  turns_ = 0;
  gameOver_ = false;
  aiPending_ = false;
  trailCount_ = 0;
  wind_ = static_cast<int>(random(-5, 6));
  angle_[0] = angle_[1] = 45;
  power_[0] = power_[1] = 55;
  std::snprintf(statusMsg_, sizeof(statusMsg_), "%s",
                isViLang() ? "Phe Cờ Đặc bắn trước" : "Solid flag starts");
}

void CastleDuelActivity::cannonPos(int player, int& x, int& y) const {
  x = castleX_[player] + (player == 0 ? 10 : -10);
  y = terrain_[castleX_[player]] - kCastleH - 10;
}

int CastleDuelActivity::simulateShot(int player, int ang, int pwr, int& hitX, int& hitY, bool recordTrail) {
  int kx = 0, ky = 0;
  cannonPos(player, kx, ky);
  const float a = static_cast<float>(ang) * kDegToRad;
  const int dir = (player == 0) ? 1 : -1;
  const float v = static_cast<float>(pwr) * 0.105f;
  float vx = dir * std::cos(a) * v;
  float vy = -std::sin(a) * v;
  float x = static_cast<float>(kx);
  float y = static_cast<float>(ky);

  if (recordTrail) trailCount_ = 0;

  for (int i = 0; i < 2000; ++i) {
    vx += static_cast<float>(wind_) * 0.004f;
    vy += 0.12f;
    x += vx;
    y += vy;
    if (recordTrail && trailCount_ < kMaxTrail && (i & 1)) {
      trailX_[trailCount_] = static_cast<int16_t>(x);
      trailY_[trailCount_] = static_cast<int16_t>(y);
      ++trailCount_;
    }
    const int ix = static_cast<int>(x);
    const int iy = static_cast<int>(y);
    if (ix < 0 || ix >= kW || iy > kHudY) {
      hitX = ix;
      hitY = iy;
      return -2;
    }
    for (int bb = 0; bb < 2; ++bb) {
      const int x0 = castleX_[bb] - kCastleW / 2;
      const int y0 = terrain_[castleX_[bb]] - kCastleH - 34;
      if (i > 6 && ix >= x0 && ix < x0 + kCastleW && iy >= y0 && iy < terrain_[castleX_[bb]]) {
        hitX = ix;
        hitY = iy;
        return bb;
      }
    }
    if (iy >= kFieldY && iy >= terrain_[ix]) {
      hitX = ix;
      hitY = iy;
      return -1;
    }
  }
  hitX = static_cast<int>(x);
  hitY = static_cast<int>(y);
  return -2;
}

void CastleDuelActivity::carveCrater(int cx, int cy, int r) {
  const int xStart = std::max(0, cx - r);
  const int xEnd = std::min(kW, cx + r);
  for (int x = xStart; x < xEnd; ++x) {
    const int dx = x - cx;
    const int dy = static_cast<int>(std::sqrt(static_cast<float>(r * r - dx * dx)));
    const int lowered = std::min(kHudY - 4, cy + dy);
    terrain_[x] = static_cast<int16_t>(std::max(static_cast<int>(terrain_[x]), lowered));
  }
}

void CastleDuelActivity::fireShot() {
  if (gameOver_) return;
  int hx = 0, hy = 0;
  const int hit = simulateShot(turn_, angle_[turn_], power_[turn_], hx, hy, true);
  const char* who = (turn_ == 0) ? (isViLang() ? "Cờ Đặc" : "Solid")
                                 : (vsAi_ ? "Sticky" : (isViLang() ? "Cờ Viền" : "Ring"));
  if (hit >= 0) {
    hp_[hit] = std::max(0, hp_[hit] - 1);
    carveCrater(hx, terrain_[castleX_[hit]], 10);
    if (hp_[hit] == 0) {
      gameOver_ = true;
      const char* winner = (hit == 0) ? (vsAi_ ? "Sticky" : (isViLang() ? "Cờ Viền" : "Ring"))
                                      : (isViLang() ? "Cờ Đặc" : "Solid");
      std::snprintf(statusMsg_, sizeof(statusMsg_), isViLang() ? "%s thắng!" : "%s wins!", winner);
    } else {
      std::snprintf(statusMsg_, sizeof(statusMsg_), isViLang() ? "%s bắn trúng!" : "%s hits!", who);
    }
    haptic_feedback::touchAction(true);
  } else if (hit == -1) {
    carveCrater(hx, hy, 16);
    std::snprintf(statusMsg_, sizeof(statusMsg_), isViLang() ? "%s: trượt" : "%s: missed", who);
    haptic_feedback::touchAction();
  } else {
    std::snprintf(statusMsg_, sizeof(statusMsg_), isViLang() ? "%s: ra ngoài" : "%s: out", who);
    haptic_feedback::touchAction();
  }
  ++turns_;
  if (!gameOver_) {
    turn_ = 1 - turn_;
    const int dw = static_cast<int>(random(-2, 3));
    wind_ = clampInt(wind_ + dw, -6, 6);
  }
}

void CastleDuelActivity::runAiTurn() {
  int bestPower = 55;
  const int w = static_cast<int>(random(35, 60));
  int bestDist = 9999;
  for (int k = 15; k <= 100; ++k) {
    int hx = 0, hy = 0;
    const int t = simulateShot(1, w, k, hx, hy, false);
    const int dist = (t == 0) ? 0 : ((t == -2) ? 9999 : std::abs(hx - castleX_[0]));
    if (dist < bestDist) {
      bestDist = dist;
      bestPower = k;
    }
  }
  const int spread = std::max(2, 14 - turns_);
  angle_[1] = w;
  const int dk = static_cast<int>(random(-spread, spread + 1));
  power_[1] = clampInt(bestPower + dk, 10, 100);
  fireShot();
}

void CastleDuelActivity::drawCastle(int player) const {
  const int x0 = castleX_[player] - kCastleW / 2;
  const int y0 = terrain_[castleX_[player]] - kCastleH;
  renderer.fillRect(x0, y0, kCastleW, kCastleH, true);
  for (int i = 0; i < 3; ++i) {
    if (i < hp_[player]) {
      renderer.fillRect(x0 + 2 + i * 16, y0 - 8, 10, 8, true);
    }
  }
  renderer.fillRect(castleX_[player] - 6, y0 + kCastleH - 16, 12, 16, false);

  const int tx = castleX_[player] + (player == 0 ? 10 : -10);
  renderer.fillRect(tx - 5, y0 - 18, 10, 18, true);
  renderer.drawLine(tx, y0 - 34, tx, y0 - 18, true);

  const int fx = (player == 0) ? tx : tx - 14;
  if (player == 0) {
    for (int row = 0; row <= 10; ++row) {
      const int span = 14 - std::abs(row - 5) * 2;
      renderer.drawLine(fx, y0 - 34 + row, fx + span, y0 - 34 + row, true);
    }
  } else {
    renderer.drawLine(fx + 14, y0 - 34, fx, y0 - 29, true);
    renderer.drawLine(fx, y0 - 29, fx + 14, y0 - 24, true);
    renderer.drawLine(fx + 14, y0 - 34, fx + 14, y0 - 24, true);
  }
  if (hp_[player] == 0) {
    renderer.drawLine(x0 - 4, y0 - 10, x0 + kCastleW + 4, y0 + kCastleH, true);
    renderer.drawLine(x0 - 4, y0 + kCastleH, x0 + kCastleW + 4, y0 - 10, true);
  }
}

void CastleDuelActivity::drawField(bool showAim) const {
  renderer.fillRect(0, kFieldY, kW, kFieldH, false);
  for (int x = 0; x < kW; ++x) {
    const int topY = terrain_[x];
    renderer.drawLine(x, topY, x, topY + 2, true);
    for (int y = topY + 3; y < kHudY; ++y) {
      if (((x + y) & 1) != 0) renderer.drawPixel(x, y, true);
    }
  }

  drawCastle(0);
  drawCastle(1);

  for (int i = 0; i < trailCount_; i += 3) {
    renderer.fillRect(trailX_[i] - 1, trailY_[i] - 1, 3, 3, true);
  }

  char buf[32];
  if (wind_ == 0) {
    std::snprintf(buf, sizeof(buf), "%s", isViLang() ? "Lặng gió" : "No wind");
  } else {
    std::snprintf(buf, sizeof(buf), isViLang() ? "Gió %d" : "Wind %d", std::abs(wind_));
  }
  const int tw = renderer.getTextWidth(toybox::kButtonFontId, buf);
  renderer.drawText(toybox::kButtonFontId, (kW - tw) / 2, kFieldY + 8, buf, true);

  if (statusMsg_[0]) {
    renderer.drawText(toybox::kButtonFontId, 12, kFieldY + 8, statusMsg_, true);
  }

  if (wind_ != 0) {
    const int len = std::abs(wind_) * 8;
    const int wx = (kW - len) / 2;
    const int wy = kFieldY + 34;
    renderer.fillRect(wx, wy - 1, len, 3, true);
    if (wind_ > 0) {
      renderer.drawLine(wx + len, wy - 5, wx + len + 8, wy, true);
      renderer.drawLine(wx + len, wy + 5, wx + len + 8, wy, true);
    } else {
      renderer.drawLine(wx, wy - 5, wx - 8, wy, true);
      renderer.drawLine(wx, wy + 5, wx - 8, wy, true);
    }
  }

  if (showAim && !gameOver_ && !(vsAi_ && turn_ == 1)) {
    int kx = 0, ky = 0;
    cannonPos(turn_, kx, ky);
    const float a = static_cast<float>(angle_[turn_]) * kDegToRad;
    const int dir = (turn_ == 0) ? 1 : -1;
    const float len = static_cast<float>(power_[turn_]) * 2.5f;
    for (float t = 10.0f; t < len; t += 10.0f) {
      const int px = static_cast<int>(kx + dir * std::cos(a) * t);
      const int py = static_cast<int>(ky - std::sin(a) * t);
      if (px >= 0 && px < kW && py >= kFieldY && py < kHudY) {
        renderer.fillRect(px - 1, py - 1, 3, 3, true);
      }
    }
  }
}

void CastleDuelActivity::drawHud() const {
  renderer.fillRect(0, kHudY, kW, kH - kHudY, false);
  renderer.drawLine(0, kHudY, kW, kHudY, true);

  auto drawCentered = [&](int fontId, int bx, int by, int bw, int bh, const char* txt, bool black) {
    const int tw = renderer.getTextWidth(fontId, txt);
    toybox::drawCapsCentered(renderer, fontId, bx + (bw - tw) / 2, by, bh, txt, black);
  };

  // Mode pill
  renderer.drawRoundedRect(kModeX, kModeY, kModeW, kModeH, 2, 10, true);
  const char* modeLbl = vsAi_ ? (isViLang() ? "Đấu Sticky" : "vs. Sticky")
                              : (isViLang() ? "2 Người" : "2 Players");
  drawCentered(toybox::kButtonFontId, kModeX, kModeY, kModeW, kModeH, modeLbl, true);

  if (gameOver_) {
    renderer.drawText(toybox::kUiFontId, 180, kModeY + 4, statusMsg_, true);
    renderer.drawText(toybox::kButtonFontId, 180, kModeY + 30,
                      isViLang() ? "Chạm để chơi ván mới" : "Tap anywhere for new game", true);
    return;
  }

  auto drawRoundBtn = [&](int cx, const char* lbl) {
    renderer.drawRoundedRect(cx - kBtnR, kBtnY - kBtnR, kBtnR * 2, kBtnR * 2, 2, kBtnR, true);
    drawCentered(toybox::kUiFontId, cx - kBtnR, kBtnY - kBtnR, kBtnR * 2, kBtnR * 2, lbl, true);
  };

  char buf[24];
  const char* angTitle = isViLang() ? "Góc" : "Angle";
  const int aw = renderer.getTextWidth(toybox::kTileFontId, angTitle);
  renderer.drawText(toybox::kTileFontId, (kAngleMinusX + kAnglePlusX - aw) / 2, kHudY + 6, angTitle, true);
  drawRoundBtn(kAngleMinusX, "-");
  drawRoundBtn(kAnglePlusX, "+");
  std::snprintf(buf, sizeof(buf), "%d", angle_[turn_]);
  drawCentered(toybox::kUiFontId, kAngleMinusX + kBtnR, kBtnY - 16,
               kAnglePlusX - kAngleMinusX - kBtnR * 2, 32, buf, true);

  const char* pwrTitle = isViLang() ? "Lực" : "Power";
  const int pw = renderer.getTextWidth(toybox::kTileFontId, pwrTitle);
  renderer.drawText(toybox::kTileFontId, (kPowerMinusX + kPowerPlusX - pw) / 2, kHudY + 6, pwrTitle, true);
  drawRoundBtn(kPowerMinusX, "-");
  drawRoundBtn(kPowerPlusX, "+");
  std::snprintf(buf, sizeof(buf), "%d", power_[turn_]);
  drawCentered(toybox::kUiFontId, kPowerMinusX + kBtnR, kBtnY - 16,
               kPowerPlusX - kPowerMinusX - kBtnR * 2, 32, buf, true);

  const char* turnLbl = aiPending_ ? (isViLang() ? "Sticky ngắm..." : "Sticky aims...")
                                   : (turn_ == 0 ? (isViLang() ? "Lượt Cờ Đặc" : "Solid flag")
                                                 : (vsAi_ ? "Sticky" : (isViLang() ? "Lượt Cờ Viền" : "Ring flag")));
  const int tw = renderer.getTextWidth(toybox::kTileFontId, turnLbl);
  renderer.drawText(toybox::kTileFontId, 635 - tw / 2, kBtnY - 8, turnLbl, true);

  // Double-ring Fire button
  renderer.drawRoundedRect(kFireX - kFireR, kFireY - kFireR, kFireR * 2, kFireR * 2, 2, kFireR, true);
  renderer.drawRoundedRect(kFireX - (kFireR - 4), kFireY - (kFireR - 4), (kFireR - 4) * 2, (kFireR - 4) * 2, 2,
                           kFireR - 4, true);
  drawCentered(toybox::kButtonFontId, kFireX - kFireR, kFireY - kFireR, kFireR * 2, kFireR * 2,
               isViLang() ? "BẮN" : "FIRE", true);
}

void CastleDuelActivity::render(RenderLock&&) {
  renderer.clearScreen();

  char title[48];
  std::snprintf(title, sizeof(title), isViLang() ? "PHÁO THÀNH  %d:%d" : "CASTLE DUEL  %d:%d", hp_[0], hp_[1]);
  pixelui::drawHeader(renderer, title, true);

  drawField(true);
  drawHud();

  if (fullRefresh_) {
    fullRefresh_ = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}

bool CastleDuelActivity::handleTap(int x, int y) {
  if (inRect(x, y, 0, 0, 88, kHeaderH)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return false;
  }

  if (aiPending_) return false;

  if (gameOver_) {
    haptic_feedback::touchAction();
    newWorld();
    fullRefresh_ = true;
    return true;
  }

  if (inRect(x, y, kModeX, kModeY, kModeW, kModeH)) {
    haptic_feedback::touchAction();
    vsAi_ = !vsAi_;
    if (vsAi_ && turn_ == 1) {
      aiPending_ = true;
      aiAtMs_ = millis() + 350;
    }
    return true;
  }

  if (vsAi_ && turn_ == 1) return false;

  if (y >= kHudY) {
    int w = angle_[turn_];
    int k = power_[turn_];
    if (inCircle(x, y, kAngleMinusX, kBtnY, kBtnR + 10)) w -= 5;
    else if (inCircle(x, y, kAnglePlusX, kBtnY, kBtnR + 10)) w += 5;
    else if (inCircle(x, y, kPowerMinusX, kBtnY, kBtnR + 10)) k -= 5;
    else if (inCircle(x, y, kPowerPlusX, kBtnY, kBtnR + 10)) k += 5;

    w = clampInt(w, 5, 85);
    k = clampInt(k, 10, 100);
    if (w != angle_[turn_] || k != power_[turn_]) {
      haptic_feedback::touchAction();
      angle_[turn_] = w;
      power_[turn_] = k;
      return true;
    }

    if (inCircle(x, y, kFireX, kFireY, kFireR + 8)) {
      fireShot();
      if (vsAi_ && turn_ == 1 && !gameOver_) {
        aiPending_ = true;
        aiAtMs_ = millis() + 400;
      }
      return true;
    }
    return false;
  }

  if (y >= kFieldY && y < kHudY) {
    int kx = 0, ky = 0;
    cannonPos(turn_, kx, ky);
    const float ddx = static_cast<float>(x - kx) * (turn_ == 0 ? 1.0f : -1.0f);
    const float ddy = static_cast<float>(ky - y);
    angle_[turn_] = clampInt(static_cast<int>(std::lround(std::atan2(ddy, std::max(ddx, 1.0f)) / kDegToRad)), 5, 85);
    power_[turn_] = clampInt(static_cast<int>(std::sqrt(ddx * ddx + ddy * ddy) / 2.5f), 10, 100);
    std::snprintf(statusMsg_, sizeof(statusMsg_), "%s", isViLang() ? "Đang ngắm" : "Aiming");
    haptic_feedback::touchAction();
    return true;
  }
  return false;
}

void CastleDuelActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (aiPending_ && static_cast<int32_t>(millis() - aiAtMs_) >= 0) {
    aiPending_ = false;
    runAiTurn();
    requestUpdate();
    return;
  }

  if (!aiPending_ && !gameOver_ && !(vsAi_ && turn_ == 1)) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
      angle_[turn_] = clampInt(angle_[turn_] + 3, 5, 85);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      angle_[turn_] = clampInt(angle_[turn_] - 3, 5, 85);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      fireShot();
      if (vsAi_ && turn_ == 1 && !gameOver_) {
        aiPending_ = true;
        aiAtMs_ = millis() + 400;
      }
      requestUpdate();
      return;
    }
  }

  int tx = 0, ty = 0;
  if (mappedInput.wasScreenTapped(tx, ty)) {
    if (handleTap(tx, ty)) requestUpdate();
  }
}
