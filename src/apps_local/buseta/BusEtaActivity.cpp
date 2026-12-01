// Ported from Sticky Bus ETA (MIT License)
#include "BusEtaActivity.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HalStorage.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <vector>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../../activities/network/WifiSelectionActivity.h"
#include "../../network/HttpDownloader.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"

namespace {

constexpr char kTag[] = "BusETA";
constexpr char kSavePath[] = "/.crosspoint/buseta.bin";
constexpr int kW = 480;
constexpr int kH = 800;

struct StopPreset {
  bool isHk;  // false = Singapore busrouter.sg, true = Hong Kong KMB
  const char* id;
  const char* label;
};

constexpr StopPreset kPresets[] = {
    {false, "10011", "SG 10011 - Outram Pk"},
    {false, "01012", "SG 01012 - Hotel Grand Pacific"},
    {false, "09048", "SG 09048 - Orchard Stn"},
    {false, "81111", "SG 81111 - Paya Lebar Stn"},
    {true, "BFA3460955AC620C", "HK KMB - Tsim Sha Tsui"},
    {true, "24998A1A6C7C7B2A", "HK KMB - Central Pier"},
};
constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

struct BusRow {
  char route[16]{};
  char nextMin[16]{};
  char subMin[16]{};
};

int parseIsoMinutesDiff(const char* iso) {
  if (!iso || std::strlen(iso) < 16) return -1;
  // Compare against current UTC if synced, else parse HH:MM directly
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
  if (std::sscanf(iso, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) < 5) return -1;
  time_t now = std::time(nullptr);
  if (now > 1700000000L) {
    struct tm t{};
    localtime_r(&now, &t);
    int diff = (h * 60 + mi) - (t.tm_hour * 60 + t.tm_min);
    if (diff < -60) diff += 1440;
    return std::max(0, diff);
  }
  return -1;
}

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

}  // namespace

struct BusEtaActivity::Impl {
  int presetIdx = 0;
  std::vector<BusRow> rows;
  char statusMsg[64] = "Tap Refresh or connect Wi-Fi";
  bool fullRefresh = true;
  uint32_t lastRefreshMs = 0;

  void load() {
    HalFile f;
    int32_t saved = 0;
    if (Storage.openFileForRead(kTag, kSavePath, f) &&
        f.read(reinterpret_cast<uint8_t*>(&saved), sizeof(saved)) == sizeof(saved)) {
      presetIdx = ((saved % kPresetCount) + kPresetCount) % kPresetCount;
      f.close();
    }
  }

  void save() {
    if (!Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    HalFile f;
    if (Storage.openFileForWrite(kTag, kSavePath, f)) {
      int32_t idx = presetIdx;
      f.write(reinterpret_cast<const uint8_t*>(&idx), sizeof(idx));
      f.close();
    }
  }

  bool fetchLive() {
    if (WiFi.status() != WL_CONNECTED) {
      std::snprintf(statusMsg, sizeof(statusMsg), "Wi-Fi offline - tap Wi-Fi to connect");
      return false;
    }
    const auto& p = kPresets[presetIdx];
    char url[192];
    if (!p.isHk) {
      std::snprintf(url, sizeof(url), "https://arrivelah2.busrouter.sg/?id=%s", p.id);
    } else {
      std::snprintf(url, sizeof(url), "https://data.etabus.gov.hk/v1/transport/kmb/stop-eta/%s", p.id);
    }
    std::string body;
    if (!HttpDownloader::fetchUrl(url, body)) {
      std::snprintf(statusMsg, sizeof(statusMsg), "Fetch failed (HTTP %d)", HttpDownloader::lastStatus());
      return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
      std::snprintf(statusMsg, sizeof(statusMsg), "Invalid JSON response");
      return false;
    }

    rows.clear();
    if (!p.isHk) {
      JsonArray services = doc["services"];
      for (JsonObject svc : services) {
        if (rows.size() >= 8) break;
        BusRow r;
        std::snprintf(r.route, sizeof(r.route), "%s", svc["no"] | "?");
        int32_t dur = svc["next"]["duration_ms"] | -1;
        if (dur >= 0) {
          const int m = static_cast<int>(dur / 60000);
          std::snprintf(r.nextMin, sizeof(r.nextMin), m <= 0 ? "Arr" : "%d min", m);
        } else {
          std::snprintf(r.nextMin, sizeof(r.nextMin), "-");
        }
        int32_t dur2 = svc["subsequent"]["duration_ms"] | -1;
        if (dur2 >= 0) {
          std::snprintf(r.subMin, sizeof(r.subMin), "%d min", static_cast<int>(dur2 / 60000));
        } else {
          std::snprintf(r.subMin, sizeof(r.subMin), "-");
        }
        rows.push_back(r);
      }
    } else {
      JsonArray data = doc["data"];
      for (JsonObject entry : data) {
        if (rows.size() >= 8) break;
        BusRow r;
        std::snprintf(r.route, sizeof(r.route), "%s", entry["route"] | "?");
        const char* eta = entry["eta"] | "";
        const int dm = parseIsoMinutesDiff(eta);
        if (dm >= 0) {
          std::snprintf(r.nextMin, sizeof(r.nextMin), dm == 0 ? "Arr" : "%d min", dm);
        } else {
          std::snprintf(r.nextMin, sizeof(r.nextMin), std::strlen(eta) >= 16 ? eta + 11 : "--:--");
          r.nextMin[5] = 0;
        }
        std::snprintf(r.subMin, sizeof(r.subMin), "%s", entry["dest_en"] | "");
        rows.push_back(r);
      }
    }

    std::snprintf(statusMsg, sizeof(statusMsg), "%u services loaded", static_cast<unsigned>(rows.size()));
    lastRefreshMs = millis();
    return true;
  }
};

BusEtaActivity::BusEtaActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("BusETA", renderer, mappedInput) {}

BusEtaActivity::~BusEtaActivity() = default;

std::unique_ptr<Activity> BusEtaActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) BusEtaActivity(renderer, mappedInput));
}

void BusEtaActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  impl_.reset(new Impl());
  impl_->load();
  if (WiFi.status() == WL_CONNECTED) impl_->fetchLive();
  requestUpdate();
}

void BusEtaActivity::onExit() {
  if (impl_) impl_->save();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void BusEtaActivity::loop() {
  if (!impl_) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->presetIdx = (impl_->presetIdx + kPresetCount - 1) % kPresetCount;
    impl_->save();
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->presetIdx = (impl_->presetIdx + 1) % kPresetCount;
    impl_->save();
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
    return;
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (inRect(tx, ty, 20, 78, 68, 54)) {
    impl_->presetIdx = (impl_->presetIdx + kPresetCount - 1) % kPresetCount;
    impl_->save();
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
  } else if (inRect(tx, ty, kW - 88, 78, 68, 54)) {
    impl_->presetIdx = (impl_->presetIdx + 1) % kPresetCount;
    impl_->save();
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
  } else if (inRect(tx, ty, 20, 712, 210, 64)) {
    haptic_feedback::touchAction();
    auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
    if (wifi) {
      startActivityForResult(std::move(wifi), [this](const ActivityResult&) {
        if (impl_) {
          impl_->fetchLive();
          impl_->fullRefresh = true;
          requestUpdate();
        }
      });
    }
  } else if (inRect(tx, ty, 250, 712, 210, 64)) {
    haptic_feedback::touchAction();
    impl_->fetchLive();
    impl_->fullRefresh = true;
    requestUpdate();
  }
}

void BusEtaActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "BUS ETA (SG / HK)", false);

  renderer.drawRoundedRect(20, 78, 68, 54, 2, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 46, 78, 54, "<", true);
  renderer.drawRoundedRect(kW - 88, 78, 68, 54, 2, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, kW - 62, 78, 54, ">", true);
  const char* slbl = kPresets[impl_->presetIdx].label;
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           96 + (kW - 192 - renderer.getTextWidth(toybox::kButtonFontId, slbl)) / 2, 78, 54, slbl, true);

  renderer.drawText(toybox::kTileFontId, 24, 146, impl_->statusMsg, true);

  if (impl_->rows.empty()) {
    renderer.drawRoundedRect(20, 184, kW - 40, 140, 2, 10, true);
    renderer.drawText(toybox::kUiFontId, 38, 236, "No ETA data yet. Connect Wi-Fi & tap Refresh.", true);
  } else {
    for (int i = 0; i < static_cast<int>(impl_->rows.size()) && i < 8; ++i) {
      const int ry = 176 + i * 64;
      const auto& r = impl_->rows[i];
      renderer.drawRoundedRect(20, ry, kW - 40, 56, 1, 8, true);
      renderer.fillRoundedRect(26, ry + 6, 86, 44, 6, Black);
      toybox::drawCapsCentered(renderer, toybox::kUiFontId,
                               26 + (86 - renderer.getTextWidth(toybox::kUiFontId, r.route)) / 2, ry + 6, 44, r.route,
                               false);
      renderer.drawText(toybox::kDisplayFontId, 132, ry + 10, r.nextMin, true);
      const int sw = renderer.getTextWidth(toybox::kButtonFontId, r.subMin);
      renderer.drawText(toybox::kButtonFontId, kW - 34 - sw, ry + 18, r.subMin, true);
    }
  }

  renderer.drawRoundedRect(20, 712, 210, 64, 2, 10, true);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           20 + (210 - renderer.getTextWidth(toybox::kButtonFontId, "WI-FI")) / 2, 712, 64, "WI-FI",
                           true);
  renderer.fillRoundedRect(250, 712, 210, 64, 10, Black);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           250 + (210 - renderer.getTextWidth(toybox::kButtonFontId, "REFRESH")) / 2, 712, 64,
                           "REFRESH", false);

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
