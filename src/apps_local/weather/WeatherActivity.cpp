// Ported from Sticky Tiempo / Weather (https://github.com/estebangel-crypto/sticky-weather)
// Copyright (c) 2026 estebangel-crypto — MIT License
#include "WeatherActivity.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <EnvironmentSensor.h>
#include <HalStorage.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../../activities/network/WifiSelectionActivity.h"
#include "../../network/HttpDownloader.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"

namespace {

constexpr char kTag[] = "StickyWeather";
constexpr char kCachePath[] = "/.crosspoint/weather.json";
constexpr int kW = 480;
constexpr int kH = 800;

struct City {
  const char* name;
  double lat;
  double lon;
};

constexpr City kCities[] = {
    {"Ho Chi Minh", 10.8231, 106.6297},
    {"Hanoi", 21.0285, 105.8542},
    {"Singapore", 1.3521, 103.8198},
    {"Tokyo", 35.6762, 139.6503},
    {"London", 51.5074, -0.1278},
    {"Paris", 48.8566, 2.3522},
    {"Berlin", 52.5200, 13.4050},
    {"Madrid", 40.4168, -3.7038},
    {"New York", 40.7128, -74.0060},
    {"Sydney", -33.8688, 151.2093},
};
constexpr int kCityCount = static_cast<int>(sizeof(kCities) / sizeof(kCities[0]));

const char* wmoLabel(int code) {
  if (code == 0) return "Clear Sky";
  if (code <= 3) return "Partly Cloudy";
  if (code == 45 || code == 48) return "Foggy";
  if (code >= 51 && code <= 67) return "Rain / Drizzle";
  if (code >= 71 && code <= 77) return "Snow";
  if (code >= 80 && code <= 82) return "Showers";
  if (code >= 95) return "Thunderstorm";
  return "Cloudy";
}

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

}  // namespace

struct WeatherActivity::Impl {
  int cityIdx = 0;
  bool useF = false;
  bool hasData = false;
  float tempC = 0.0f;
  float feelsC = 0.0f;
  int hum = 0;
  float windKmh = 0.0f;
  int wcode = 0;
  char statusMsg[64] = "Tap Refresh or connect Wi-Fi";

  struct DayFc {
    char date[16]{};
    float tmin = 0;
    float tmax = 0;
    int code = 0;
  } days[5];
  int dayCount = 0;

  freeink::EnvironmentSensor env;
  bool envOk = false;
  float roomT = 0.0f;
  float roomH = 0.0f;
  bool fullRefresh = true;

  float dispTemp(float c) const { return useF ? (c * 9.0f / 5.0f + 32.0f) : c; }
  char unitChar() const { return useF ? 'F' : 'C'; }

  bool parseJson(const std::string& raw) {
    JsonDocument doc;
    if (deserializeJson(doc, raw) != DeserializationError::Ok) return false;
    JsonObject cur = doc["current"];
    if (cur.isNull()) return false;
    tempC = cur["temperature_2m"] | 0.0f;
    feelsC = cur["apparent_temperature"] | tempC;
    hum = cur["relative_humidity_2m"] | 0;
    windKmh = cur["wind_speed_10m"] | 0.0f;
    wcode = cur["weather_code"] | 0;

    dayCount = 0;
    JsonArray dates = doc["daily"]["time"];
    JsonArray tmax = doc["daily"]["temperature_2m_max"];
    JsonArray tmin = doc["daily"]["temperature_2m_min"];
    JsonArray codes = doc["daily"]["weather_code"];
    for (int i = 0; i < 5 && i < static_cast<int>(dates.size()); ++i) {
      const char* ds = dates[i] | "";
      std::snprintf(days[i].date, sizeof(days[i].date), "%s", ds);
      days[i].tmax = tmax[i] | 0.0f;
      days[i].tmin = tmin[i] | 0.0f;
      days[i].code = codes[i] | 0;
      dayCount++;
    }
    hasData = true;
    return true;
  }

  void loadCache() {
    std::string raw;
    if (Storage.readFileToString(kTag, kCachePath, 16384, raw)) {
      if (parseJson(raw)) {
        std::snprintf(statusMsg, sizeof(statusMsg), "Cached forecast (tap Refresh for live)");
      }
    }
  }

  bool fetchLive() {
    if (WiFi.status() != WL_CONNECTED) {
      std::snprintf(statusMsg, sizeof(statusMsg), "Wi-Fi offline - tap Connect Wi-Fi");
      return false;
    }
    const auto& c = kCities[cityIdx];
    char url[256];
    std::snprintf(url, sizeof(url),
                  "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
                  "&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code,wind_speed_10m"
                  "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=5",
                  c.lat, c.lon);
    std::string body;
    if (!HttpDownloader::fetchUrl(url, body) || !parseJson(body)) {
      std::snprintf(statusMsg, sizeof(statusMsg), "Open-Meteo fetch failed (HTTP %d)", HttpDownloader::lastStatus());
      return false;
    }
    Storage.ensureDirectoryExists("/.crosspoint");
    HalFile f;
    if (Storage.openFileForWrite(kTag, kCachePath, f)) {
      f.write(reinterpret_cast<const uint8_t*>(body.data()), body.size());
      f.close();
    }
    std::snprintf(statusMsg, sizeof(statusMsg), "Updated via Open-Meteo");
    return true;
  }
};

WeatherActivity::WeatherActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("StickyWeather", renderer, mappedInput) {}

WeatherActivity::~WeatherActivity() = default;

std::unique_ptr<Activity> WeatherActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) WeatherActivity(renderer, mappedInput));
}

void WeatherActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);

  impl_.reset(new Impl());
  impl_->envOk = impl_->env.begin();
  if (impl_->envOk) impl_->env.read(impl_->roomT, impl_->roomH);
  impl_->loadCache();
  if (WiFi.status() == WL_CONNECTED) impl_->fetchLive();
  requestUpdate();
}

void WeatherActivity::onExit() {
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void WeatherActivity::loop() {
  if (!impl_) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->cityIdx = (impl_->cityIdx + kCityCount - 1) % kCityCount;
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->cityIdx = (impl_->cityIdx + 1) % kCityCount;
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
    impl_->cityIdx = (impl_->cityIdx + kCityCount - 1) % kCityCount;
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
  } else if (inRect(tx, ty, kW - 88, 78, 68, 54)) {
    impl_->cityIdx = (impl_->cityIdx + 1) % kCityCount;
    haptic_feedback::touchAction();
    impl_->fetchLive();
    requestUpdate();
  } else if (inRect(tx, ty, 20, 712, 140, 64)) {
    impl_->useF = !impl_->useF;
    haptic_feedback::touchAction();
    requestUpdate();
  } else if (inRect(tx, ty, 170, 712, 140, 64)) {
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
  } else if (inRect(tx, ty, 320, 712, 140, 64)) {
    haptic_feedback::touchAction();
    if (impl_->envOk) impl_->env.read(impl_->roomT, impl_->roomH);
    impl_->fetchLive();
    impl_->fullRefresh = true;
    requestUpdate();
  }
}

void WeatherActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "STICKY TIEMPO", false);

  renderer.drawRoundedRect(20, 78, 68, 54, 2, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 46, 78, 54, "<", true);
  renderer.drawRoundedRect(kW - 88, 78, 68, 54, 2, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, kW - 62, 78, 54, ">", true);
  const char* cname = kCities[impl_->cityIdx].name;
  toybox::drawCapsCentered(renderer, toybox::kUiFontId,
                           96 + (kW - 192 - renderer.getTextWidth(toybox::kUiFontId, cname)) / 2, 78, 54, cname, true);

  char b[80];
  if (impl_->hasData) {
    renderer.fillRoundedRect(20, 148, kW - 40, 166, 12, Black);
    std::snprintf(b, sizeof(b), "%.1f %c", impl_->dispTemp(impl_->tempC), impl_->unitChar());
    renderer.drawText(toybox::kHugeFontId, 38, 162, b, false);
    renderer.drawText(toybox::kDisplayFontId, 38, 240, wmoLabel(impl_->wcode), false);
    std::snprintf(b, sizeof(b), "Feels %.1f %c  |  %d%% RH  |  %.0f km/h", impl_->dispTemp(impl_->feelsC),
                  impl_->unitChar(), impl_->hum, impl_->windKmh);
    renderer.drawText(toybox::kButtonFontId, 38, 280, b, false);
  } else {
    renderer.drawRoundedRect(20, 148, kW - 40, 140, 2, 12, true);
    renderer.drawText(toybox::kUiFontId, 38, 198, impl_->statusMsg, true);
  }

  if (impl_->envOk) {
    std::snprintf(b, sizeof(b), "Room SHT40: %.1f %c  |  %.0f%% RH", impl_->dispTemp(impl_->roomT), impl_->unitChar(),
                  impl_->roomH);
    renderer.drawText(toybox::kButtonFontId, 24, 332, b, true);
  }
  renderer.drawText(toybox::kTileFontId, 24, 362, impl_->statusMsg, true);

  // 5-day forecast
  for (int i = 0; i < impl_->dayCount && i < 5; ++i) {
    const int fy = 398 + i * 58;
    renderer.drawRoundedRect(20, fy, kW - 40, 50, 1, 8, true);
    renderer.drawText(toybox::kButtonFontId, 34, fy + 15, impl_->days[i].date, true);
    std::snprintf(b, sizeof(b), "%s", wmoLabel(impl_->days[i].code));
    renderer.drawText(toybox::kTileFontId, 170, fy + 16, b, true);
    std::snprintf(b, sizeof(b), "%.0f / %.0f%c", impl_->dispTemp(impl_->days[i].tmin),
                  impl_->dispTemp(impl_->days[i].tmax), impl_->unitChar());
    const int tw = renderer.getTextWidth(toybox::kButtonFontId, b);
    renderer.drawText(toybox::kButtonFontId, kW - 34 - tw, fy + 15, b, true);
  }

  renderer.drawRoundedRect(20, 712, 140, 64, 2, 10, true);
  std::snprintf(b, sizeof(b), "UNIT: %c", impl_->unitChar());
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           20 + (140 - renderer.getTextWidth(toybox::kButtonFontId, b)) / 2, 712, 64, b, true);
  renderer.drawRoundedRect(170, 712, 140, 64, 2, 10, true);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           170 + (140 - renderer.getTextWidth(toybox::kButtonFontId, "WI-FI")) / 2, 712, 64, "WI-FI",
                           true);
  renderer.fillRoundedRect(320, 712, 140, 64, 10, Black);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           320 + (140 - renderer.getTextWidth(toybox::kButtonFontId, "REFRESH")) / 2, 712, 64, "REFRESH",
                           false);

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
