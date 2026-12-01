// Ported from EDC Sticky (https://github.com/markussstaub-dot/reterminal-sticky) & Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 markussstaub-dot, z4b333 — MIT License
#include "EdcToolsActivity.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Imu.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "level_calc.h"
#include "rechner.h"

namespace {

constexpr char kTag[] = "EdcTools";
constexpr int kW = 480;
constexpr int kH = 800;

enum class Tab : uint8_t { Level = 0, Convert, InfoCard };

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

void drawCircleOutline(GfxRenderer& r, int cx, int cy, int rad, bool black) {
  const int r2 = rad * rad;
  for (int dy = -rad; dy <= rad; ++dy) {
    const int dx = static_cast<int>(std::sqrt(static_cast<double>(r2 - dy * dy)));
    r.drawPixel(cx - dx, cy + dy, black);
    r.drawPixel(cx + dx, cy + dy, black);
  }
  const int r2h = r2;
  for (int dx = -rad; dx <= rad; ++dx) {
    const int dy = static_cast<int>(std::sqrt(static_cast<double>(r2h - dx * dx)));
    r.drawPixel(cx + dx, cy - dy, black);
    r.drawPixel(cx + dx, cy + dy, black);
  }
}

void fillCircleScan(GfxRenderer& r, int cx, int cy, int rad, bool black) {
  const int r2 = rad * rad;
  for (int dy = -rad; dy <= rad; ++dy) {
    const int dx = static_cast<int>(std::sqrt(static_cast<double>(r2 - dy * dy)));
    r.fillRect(cx - dx, cy + dy, 2 * dx + 1, 1, black);
  }
}

}  // namespace

struct EdcToolsActivity::Impl {
  freeink::Imu imu;
  bool imuOk = false;
  lvl::Reading levelReading{};
  int zeroX = 0, zeroY = 0, zeroEdge = 0;

  Umrechner conv{};
  Tab tab = Tab::Level;
  std::string cardText;
  uint32_t lastSampleMs = 0;
  bool fullRefresh = true;

  void initUnits() {
    uNeu(conv);
    const UPaar pairs[] = {
        {"km", "mi", 0.621371, 0.0},
        {"kg", "lb", 2.2046226, 0.0},
        {"C", "F", 1.8, 32.0},
        {"cm", "in", 0.3937008, 0.0},
        {"m", "ft", 3.28084, 0.0},
        {"L", "gal", 0.264172, 0.0},
        {"km/h", "mph", 0.621371, 0.0},
        {"kW", "hp", 1.34102, 0.0},
        {"bar", "psi", 14.5038, 0.0},
    };
    for (const auto& p : pairs) {
      if (conv.anzahl < 12) conv.paare[conv.anzahl++] = p;
    }
    strlcpy(conv.eingabe, "10", sizeof(conv.eingabe));
  }

  void sampleImu() {
    if (!imuOk) return;
    freeink::Imu::Sample s{};
    if (!imu.read(s)) return;
    const int ax = static_cast<int>(s.ax * 16384.0f);
    const int ay = static_cast<int>(s.ay * 16384.0f);
    const int az = static_cast<int>(s.az * 16384.0f);
    levelReading = lvl::read(ax, ay, az, static_cast<int>(levelReading.mode));
  }

  void loadCard() {
    if (!Storage.readFileToString(kTag, "/.crosspoint/edc_card.txt", 2048, cardText) || cardText.empty()) {
      cardText =
          "EMERGENCY / EDC OWNER CARD\n"
          "Put your info in /.crosspoint/edc_card.txt\n\n"
          "ICE Contact: Set in SD card\n"
          "Allergies: None listed\n"
          "Device: reTerminal E1001 Sticky\n"
          "Firmware: CrossNext";
    }
  }
};

EdcToolsActivity::EdcToolsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("EdcTools", renderer, mappedInput) {}

EdcToolsActivity::~EdcToolsActivity() = default;

std::unique_ptr<Activity> EdcToolsActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) EdcToolsActivity(renderer, mappedInput));
}

void EdcToolsActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);

  impl_.reset(new Impl());
  impl_->imuOk = impl_->imu.begin();
  impl_->initUnits();
  impl_->loadCard();
  impl_->sampleImu();
  impl_->lastSampleMs = millis();
  requestUpdate();
}

void EdcToolsActivity::prepareForSleep() {}

void EdcToolsActivity::onExit() {
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void EdcToolsActivity::loop() {
  if (!impl_) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (impl_->tab == Tab::Level) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      impl_->zeroX = impl_->levelReading.x;
      impl_->zeroY = impl_->levelReading.y;
      impl_->zeroEdge = impl_->levelReading.edge;
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
    if (impl_->imuOk && millis() - impl_->lastSampleMs >= 450) {
      impl_->lastSampleMs = millis();
      impl_->sampleImu();
      requestUpdate();
    }
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (ty >= 724) {
    impl_->tab = static_cast<Tab>(std::clamp(tx / (kW / 3), 0, 2));
    impl_->fullRefresh = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  if (impl_->tab == Tab::Level) {
    if (inRect(tx, ty, 40, 616, 190, 64)) {
      impl_->zeroX = impl_->levelReading.x;
      impl_->zeroY = impl_->levelReading.y;
      impl_->zeroEdge = impl_->levelReading.edge;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 250, 616, 190, 64)) {
      impl_->zeroX = impl_->zeroY = impl_->zeroEdge = 0;
      haptic_feedback::touchAction();
      requestUpdate();
    }
  } else if (impl_->tab == Tab::Convert) {
    // Pair prev/next at y=86
    if (inRect(tx, ty, 20, 86, 68, 52)) {
      impl_->conv.paar = (impl_->conv.paar + impl_->conv.anzahl - 1) % impl_->conv.anzahl;
      impl_->conv.umgedreht = false;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, kW - 88, 86, 68, 52)) {
      impl_->conv.paar = (impl_->conv.paar + 1) % impl_->conv.anzahl;
      impl_->conv.umgedreht = false;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 100, 86, kW - 200, 52)) {
      uTaste(impl_->conv, "⇄");
      haptic_feedback::touchAction();
      requestUpdate();
    } else {
      // Keypad 4x4 grid [y=280..680]
      static constexpr const char* kKeys[4][4] = {
          {"7", "8", "9", "⌫"},
          {"4", "5", "6", "C"},
          {"1", "2", "3", "±"},
          {"0", ",", "⇄", " "},
      };
      for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
          if (kKeys[r][c][0] == ' ') continue;
          const int kx = 24 + c * 110;
          const int ky = 290 + r * 98;
          if (inRect(tx, ty, kx, ky, 100, 86)) {
            uTaste(impl_->conv, kKeys[r][c]);
            haptic_feedback::touchAction();
            requestUpdate();
            return;
          }
        }
      }
    }
  }
}

void EdcToolsActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "EDC FIELD TOOLS", false);

  if (impl_->tab == Tab::Level) {
    if (!impl_->imuOk) {
      renderer.drawText(toybox::kDisplayFontId, 40, 260, "IMU sensor unavailable", true);
    } else {
      const auto& r = impl_->levelReading;
      const int dx = r.x - impl_->zeroX;
      const int dy = r.y - impl_->zeroY;
      const int de = r.edge - impl_->zeroEdge;
      const bool level = lvl::isLevel(r, impl_->zeroX, impl_->zeroY, impl_->zeroEdge);

      constexpr int cx = 240, cy = 310, rad = 165;
      drawCircleOutline(renderer, cx, cy, rad, true);
      drawCircleOutline(renderer, cx, cy, 36, true);
      renderer.drawLine(cx - rad, cy, cx + rad, cy, true);
      renderer.drawLine(cx, cy - rad, cx, cy + rad, true);

      int bx = cx, by = cy;
      if (r.mode == lvl::FLAT) {
        bx = std::clamp(cx + dx * 3, cx - rad + 24, cx + rad - 24);
        by = std::clamp(cy + dy * 3, cy - rad + 24, cy + rad - 24);
      } else {
        bx = std::clamp(cx + de * 3, cx - rad + 24, cx + rad - 24);
      }
      fillCircleScan(renderer, bx, by, 22, true);

      char ang[48];
      if (r.mode == lvl::FLAT) {
        std::snprintf(ang, sizeof(ang), "X %+d.%d deg   Y %+d.%d deg", dx / 10, std::abs(dx % 10), dy / 10,
                      std::abs(dy % 10));
      } else {
        std::snprintf(ang, sizeof(ang), "EDGE %+d.%d deg", de / 10, std::abs(de % 10));
      }
      renderer.drawText(toybox::kDisplayFontId, (kW - renderer.getTextWidth(toybox::kDisplayFontId, ang)) / 2, 512, ang,
                        true);
      const char* status = level ? "LEVEL" : "TILTED";
      renderer.drawText(toybox::kUiFontId, (kW - renderer.getTextWidth(toybox::kUiFontId, status)) / 2, 560, status, true);
    }
    renderer.fillRoundedRect(40, 616, 190, 64, 10, Black);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 88, 616, 64, "SET ZERO", false);
    renderer.drawRoundedRect(250, 616, 190, 64, 2, 10, true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 314, 616, 64, "RESET", true);
  } else if (impl_->tab == Tab::Convert) {
    char hdr[40];
    std::snprintf(hdr, sizeof(hdr), "%s  ->  %s", uVon(impl_->conv), uNach(impl_->conv));
    renderer.drawRoundedRect(20, 86, 68, 52, 2, 8, true);
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 46, 86, 52, "<", true);
    renderer.drawRoundedRect(kW - 88, 86, 68, 52, 2, 8, true);
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, kW - 62, 86, 52, ">", true);
    renderer.drawRoundedRect(96, 86, kW - 192, 52, 1, 8, true);
    toybox::drawCapsCentered(renderer, toybox::kUiFontId,
                             96 + (kW - 192 - renderer.getTextWidth(toybox::kUiFontId, hdr)) / 2, 86, 52, hdr, true);

    char out[64];
    uAnzeige(impl_->conv, out, sizeof(out));
    renderer.drawRoundedRect(20, 156, kW - 40, 106, 2, 10, true);
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 34, 156, 106, out, true);

    static constexpr const char* kKeys[4][4] = {
        {"7", "8", "9", "<X"},
        {"4", "5", "6", "C"},
        {"1", "2", "3", "+/-"},
        {"0", ".", "SWAP", ""},
    };
    for (int r = 0; r < 4; ++r) {
      for (int c = 0; c < 4; ++c) {
        if (!kKeys[r][c][0]) continue;
        const int kx = 24 + c * 110;
        const int ky = 290 + r * 98;
        renderer.drawRoundedRect(kx, ky, 100, 86, 2, 10, true);
        const int lw = renderer.getTextWidth(toybox::kUiFontId, kKeys[r][c]);
        toybox::drawCapsCentered(renderer, toybox::kUiFontId, kx + (100 - lw) / 2, ky, 86, kKeys[r][c], true);
      }
    }
  } else {
    renderer.drawRoundedRect(24, 92, kW - 48, 580, 2, 12, true);
    int y = 118;
    size_t pos = 0;
    while (pos < impl_->cardText.size() && y < 650) {
      size_t eol = impl_->cardText.find('\n', pos);
      if (eol == std::string::npos) eol = impl_->cardText.size();
      std::string line = impl_->cardText.substr(pos, eol - pos);
      pos = eol + 1;
      renderer.drawText(y == 118 ? toybox::kDisplayFontId : toybox::kUiFontId, 42, y, line.c_str(), true);
      y += 38;
    }
  }

  renderer.drawLine(0, 724, kW, 724, true);
  const char* tabs[3] = {"LEVEL", "CONVERT", "ICE CARD"};
  for (int i = 0; i < 3; ++i) {
    const int x = i * (kW / 3);
    const bool active = (static_cast<int>(impl_->tab) == i);
    if (active) renderer.fillRect(x, 725, kW / 3, 75, true);
    const int tw = renderer.getTextWidth(toybox::kButtonFontId, tabs[i]);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, x + (kW / 3 - tw) / 2, 725, 75, tabs[i], !active);
  }

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
