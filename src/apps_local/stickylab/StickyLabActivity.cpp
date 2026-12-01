// Ported from Sticky Lab (https://github.com/markussstaub-dot/sticky-lab)
// Copyright (c) 2026 markussstaub-dot — MIT License
#include "StickyLabActivity.h"

#include <Arduino.h>
#include <BatteryMonitor.h>
#include <EnvironmentSensor.h>
#include <Imu.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"

namespace {
constexpr int kW = 480;
constexpr int kH = 800;

enum class Station : uint8_t { DitherLab = 0, RefreshBench, TouchPad, SensorsPower };

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}
}  // namespace

struct StickyLabActivity::Impl {
  Station station = Station::DitherLab;
  freeink::Imu imu;
  freeink::EnvironmentSensor env;
  bool imuOk = false;
  bool envOk = false;
  freeink::Imu::Sample imuSample{};
  float tempC = 0.0f;
  float humPct = 0.0f;
  BatteryMonitor::Status bat{};
  uint32_t lastFullMs = 0;
  uint32_t lastFastMs = 0;
  uint32_t lastSensorMs = 0;
  int touchCount = 0;
  std::pair<int, int> touchPts[32]{};
  bool reqFull = true;

  void sampleHardware() {
    if (imuOk) imu.read(imuSample);
    if (envOk) env.read(tempC, humPct);
    static const BatteryMonitor monitor;
    bat = monitor.readStatus();
  }
};

StickyLabActivity::StickyLabActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("StickyLab", renderer, mappedInput) {}

StickyLabActivity::~StickyLabActivity() = default;

std::unique_ptr<Activity> StickyLabActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) StickyLabActivity(renderer, mappedInput));
}

void StickyLabActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);

  impl_.reset(new Impl());
  impl_->imuOk = impl_->imu.begin();
  impl_->envOk = impl_->env.begin();
  impl_->sampleHardware();
  impl_->lastSensorMs = millis();
  requestUpdate();
}

void StickyLabActivity::onExit() {
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void StickyLabActivity::loop() {
  if (!impl_) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->station = static_cast<Station>((static_cast<int>(impl_->station) + 3) % 4);
    impl_->reqFull = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->station = static_cast<Station>((static_cast<int>(impl_->station) + 1) % 4);
    impl_->reqFull = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  if (impl_->station == Station::SensorsPower && millis() - impl_->lastSensorMs >= 1000) {
    impl_->lastSensorMs = millis();
    impl_->sampleHardware();
    requestUpdate();
  }

  int tx = 0, ty = 0;
  if (impl_->station == Station::TouchPad && mappedInput.isScreenTouchHeld(tx, ty) && ty > 64 && ty < 720) {
    if (impl_->touchCount == 0 ||
        std::abs(impl_->touchPts[(impl_->touchCount - 1) % 32].first - tx) > 6 ||
        std::abs(impl_->touchPts[(impl_->touchCount - 1) % 32].second - ty) > 6) {
      impl_->touchPts[impl_->touchCount % 32] = {tx, ty};
      impl_->touchCount++;
      requestUpdate();
    }
    return;
  }

  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (ty >= 724) {
    impl_->station = static_cast<Station>(std::clamp(tx / (kW / 4), 0, 3));
    impl_->reqFull = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  if (impl_->station == Station::RefreshBench) {
    if (inRect(tx, ty, 30, 380, 200, 74)) {
      impl_->reqFull = true;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 250, 380, 200, 74)) {
      impl_->reqFull = false;
      haptic_feedback::touchAction();
      requestUpdate();
    }
  } else if (impl_->station == Station::TouchPad && inRect(tx, ty, 330, 74, 130, 44)) {
    impl_->touchCount = 0;
    impl_->reqFull = true;
    haptic_feedback::touchAction();
    requestUpdate();
  } else if (impl_->station == Station::SensorsPower) {
    impl_->sampleHardware();
    haptic_feedback::touchAction();
    requestUpdate();
  }
}

void StickyLabActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "STICKY LAB WORKBENCH", false);

  if (impl_->station == Station::DitherLab) {
    renderer.drawText(toybox::kUiFontId, 20, 82, "Dither & Pattern Test", true);
    renderer.fillRectDither(20, 126, 100, 110, White);
    renderer.drawRect(20, 126, 100, 110, true);
    renderer.fillRectDither(130, 126, 100, 110, LightGray);
    renderer.drawRect(130, 126, 100, 110, true);
    renderer.fillRectDither(240, 126, 100, 110, DarkGray);
    renderer.drawRect(240, 126, 100, 110, true);
    renderer.fillRect(350, 126, 110, 110, true);

    renderer.drawText(toybox::kTileFontId, 44, 246, "White        LightGray      DarkGray        Black", true);

    // Resolution stripes 1px..4px
    for (int step = 1; step <= 4; ++step) {
      const int sy = 286 + (step - 1) * 96;
      for (int x = 20; x < 460; x += step * 2) {
        renderer.fillRect(x, sy, step, 68, true);
      }
      char lb[24];
      std::snprintf(lb, sizeof(lb), "%dpx pitch (%d%% duty)", step, 50);
      renderer.drawText(toybox::kTileFontId, 20, sy + 74, lb, true);
    }
  } else if (impl_->station == Station::RefreshBench) {
    renderer.drawText(toybox::kDisplayFontId, 24, 92, "Waveform & Latency", true);
    char b[64];
    std::snprintf(b, sizeof(b), "Last FULL refresh: %lu ms", static_cast<unsigned long>(impl_->lastFullMs));
    renderer.drawText(toybox::kUiFontId, 24, 152, b, true);
    std::snprintf(b, sizeof(b), "Last FAST refresh: %lu ms", static_cast<unsigned long>(impl_->lastFastMs));
    renderer.drawText(toybox::kUiFontId, 24, 194, b, true);

    // High-contrast checkerboard stress pattern
    for (int r = 0; r < 6; ++r) {
      for (int c = 0; c < 14; ++c) {
        if (((r + c) & 1) == 0) renderer.fillRect(30 + c * 30, 244 + r * 18, 30, 18, true);
      }
    }

    renderer.fillRoundedRect(30, 380, 200, 74, 10, Black);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 66, 380, 74, "FULL TEST", false);
    renderer.drawRoundedRect(250, 380, 200, 74, 2, 10, true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 286, 380, 74, "FAST TEST", true);
  } else if (impl_->station == Station::TouchPad) {
    renderer.drawText(toybox::kUiFontId, 20, 82, "GT911 Touch Crosshair & Trail", true);
    renderer.drawRoundedRect(330, 74, 130, 44, 1, 8, true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 366, 74, 44, "CLEAR", true);
    renderer.drawRect(16, 130, kW - 32, 570, true);

    const int n = std::min(impl_->touchCount, 32);
    for (int i = 0; i < n; ++i) {
      const auto& p = impl_->touchPts[i];
      renderer.fillRect(p.first - 4, p.second - 4, 9, 9, true);
    }
    if (impl_->touchCount > 0) {
      const auto& last = impl_->touchPts[(impl_->touchCount - 1) % 32];
      char xy[32];
      std::snprintf(xy, sizeof(xy), "Last touch: (%d, %d) [%d]", last.first, last.second, impl_->touchCount);
      renderer.drawText(toybox::kTileFontId, 24, 704, xy, true);
    }
  } else {
    renderer.drawText(toybox::kDisplayFontId, 20, 86, "Live Hardware Probes", true);
    char b[72];
    renderer.drawRoundedRect(20, 146, kW - 40, 140, 2, 10, true);
    renderer.drawText(toybox::kButtonFontId, 34, 160, "6-AXIS IMU", true);
    if (impl_->imuOk) {
      std::snprintf(b, sizeof(b), "Accel: X=%+.2fg  Y=%+.2fg  Z=%+.2fg", impl_->imuSample.ax, impl_->imuSample.ay,
                    impl_->imuSample.az);
      renderer.drawText(toybox::kUiFontId, 34, 198, b, true);
      std::snprintf(b, sizeof(b), "Gyro:  X=%+.1f   Y=%+.1f   Z=%+.1f dps", impl_->imuSample.gx, impl_->imuSample.gy,
                    impl_->imuSample.gz);
      renderer.drawText(toybox::kButtonFontId, 34, 240, b, true);
    } else {
      renderer.drawText(toybox::kUiFontId, 34, 204, "IMU not detected", true);
    }

    renderer.drawRoundedRect(20, 304, kW - 40, 130, 2, 10, true);
    renderer.drawText(toybox::kButtonFontId, 34, 318, "ENVIRONMENT (SHT40)", true);
    if (impl_->envOk) {
      const float dew = impl_->tempC - ((100.0f - impl_->humPct) / 5.0f);
      std::snprintf(b, sizeof(b), "%.1f C    |    %.0f%% RH", impl_->tempC, impl_->humPct);
      renderer.drawText(toybox::kDisplayFontId, 34, 352, b, true);
      std::snprintf(b, sizeof(b), "Approx dew point: %.1f C", dew);
      renderer.drawText(toybox::kTileFontId, 34, 398, b, true);
    } else {
      renderer.drawText(toybox::kUiFontId, 34, 360, "SHT40 unavailable", true);
    }

    renderer.drawRoundedRect(20, 452, kW - 40, 140, 2, 10, true);
    renderer.drawText(toybox::kButtonFontId, 34, 466, "POWER & FUEL GAUGE", true);
    std::snprintf(b, sizeof(b), "SoC: %u%%   Cell: %u mV   %s", static_cast<unsigned>(impl_->bat.percentage),
                  static_cast<unsigned>(impl_->bat.millivolts), impl_->bat.charging ? "CHARGING" : "DISCHARGING");
    renderer.drawText(toybox::kUiFontId, 34, 504, b, true);
    std::snprintf(b, sizeof(b), "PM1 VIN: %ld mV   VOUT: %ld mV", static_cast<long>(impl_->bat.pm1VinMv),
                  static_cast<long>(impl_->bat.pm1VinOutMv));
    renderer.drawText(toybox::kTileFontId, 34, 544, b, true);
  }

  renderer.drawLine(0, 724, kW, 724, true);
  const char* tabs[4] = {"DITHER", "REFRESH", "TOUCH", "SENSORS"};
  for (int i = 0; i < 4; ++i) {
    const int x = i * (kW / 4);
    const bool active = (static_cast<int>(impl_->station) == i);
    if (active) renderer.fillRect(x, 725, kW / 4, 75, true);
    const int tw = renderer.getTextWidth(toybox::kButtonFontId, tabs[i]);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, x + (kW / 4 - tw) / 2, 725, 75, tabs[i], !active);
  }

  const uint32_t t0 = millis();
  if (impl_->reqFull) {
    impl_->reqFull = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    impl_->lastFullMs = millis() - t0;
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    impl_->lastFastMs = millis() - t0;
  }
}
