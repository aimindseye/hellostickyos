// Ported from InkSalah (https://github.com/limengdu/reTerminal_Sticky_InkSalah)
// Copyright (c) 2026 limengdu — MIT License
#include "InkSalahActivity.h"

#include <Arduino.h>
#include <HalClock.h>
#include <HalStorage.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "prayer_calculator.h"
#include "prayer_time.h"
#include "settings_model.h"

namespace {

constexpr char kTag[] = "InkSalah";
constexpr char kSavePath[] = "/.crosspoint/inksalah.bin";
constexpr int kW = 480;
constexpr int kH = 800;

struct CityPreset {
  const char* name;
  double lat;
  double lon;
  int16_t tzMin;
  uint8_t method;
  uint8_t asr;
};

constexpr CityPreset kCities[] = {
    {"Makkah, SA", 21.4225, 39.8262, 180, 4, 0},
    {"Madinah, SA", 24.4672, 39.6112, 180, 4, 0},
    {"Ho Chi Minh, VN", 10.8231, 106.6297, 420, 3, 0},
    {"Hanoi, VN", 21.0285, 105.8542, 420, 3, 0},
    {"Jakarta, ID", -6.2088, 106.8456, 420, 3, 0},
    {"Kuala Lumpur, MY", 3.1390, 101.6869, 480, 3, 0},
    {"Singapore, SG", 1.3521, 103.8198, 480, 3, 0},
    {"Istanbul, TR", 41.0082, 28.9784, 180, 13, 0},
    {"Cairo, EG", 30.0444, 31.2357, 120, 5, 0},
    {"Dubai, AE", 25.2048, 55.2708, 240, 16, 0},
    {"Karachi, PK", 24.8607, 67.0011, 300, 1, 1},
    {"Dhaka, BD", 23.8103, 90.4125, 360, 1, 1},
    {"London, UK", 51.5074, -0.1278, 0, 3, 0},
    {"Paris, FR", 48.8566, 2.3522, 60, 12, 0},
    {"Berlin, DE", 52.5200, 13.4050, 60, 3, 0},
    {"New York, US", 40.7128, -74.0060, -300, 2, 0},
    {"Toronto, CA", 43.6532, -79.3832, -300, 2, 0},
    {"Los Angeles, US", 34.0522, -118.2437, -480, 2, 0},
    {"Tokyo, JP", 35.6762, 139.6503, 540, 3, 0},
    {"Sydney, AU", -33.8688, 151.2093, 600, 3, 0},
};
constexpr int kCityCount = static_cast<int>(sizeof(kCities) / sizeof(kCities[0]));

struct PersistedCfg {
  uint32_t magic = 0x49534C48u;
  int16_t cityIdx = 0;
  uint8_t method = 4;
  uint8_t asr = 0;
};

int qiblaBearingDeg(double latDeg, double lonDeg) {
  constexpr double kPi = 3.14159265358979323846;
  const double phi1 = latDeg * kPi / 180.0;
  const double phi2 = 21.4225 * kPi / 180.0;
  const double dLon = (39.8262 - lonDeg) * kPi / 180.0;
  const double y = std::sin(dLon) * std::cos(phi2);
  const double x = std::cos(phi1) * std::sin(phi2) - std::sin(phi1) * std::cos(phi2) * std::cos(dLon);
  int deg = static_cast<int>(std::lround(std::atan2(y, x) * 180.0 / kPi)) % 360;
  if (deg < 0) deg += 360;
  return deg;
}

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

}  // namespace

struct InkSalahActivity::Impl {
  SalahSettings settings = {};
  PrayerDay day = {};
  int cityIdx = 0;
  bool dirty = false;
  bool fullRefresh = true;
  uint32_t lastClockMs = 0;

  void applyCity(int idx, bool usePresetMethod) {
    cityIdx = ((idx % kCityCount) + kCityCount) % kCityCount;
    const auto& c = kCities[cityIdx];
    std::snprintf(settings.city, sizeof(settings.city), "%s", c.name);
    settings.latitude = c.lat;
    settings.longitude = c.lon;
    settings.utc_offset_minutes = c.tzMin;
    if (usePresetMethod) {
      settings.calculation_method = c.method;
      settings.asr_school = c.asr;
    }
    recalculate();
  }

  void load() {
    settings_store_defaults(settings);
    PersistedCfg cfg{};
    HalFile f;
    if (Storage.openFileForRead(kTag, kSavePath, f) &&
        f.read(reinterpret_cast<uint8_t*>(&cfg), sizeof(cfg)) == sizeof(cfg) && cfg.magic == 0x49534C48u) {
      applyCity(cfg.cityIdx, false);
      if (settings_calculation_method_valid(cfg.method)) settings.calculation_method = cfg.method;
      settings.asr_school = cfg.asr ? 1 : 0;
    } else {
      applyCity(2, true);  // Default: Ho Chi Minh
    }
    recalculate();
  }

  void save() {
    if (!dirty || !Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    PersistedCfg cfg{};
    cfg.cityIdx = static_cast<int16_t>(cityIdx);
    cfg.method = settings.calculation_method;
    cfg.asr = settings.asr_school;
    HalFile f;
    if (Storage.openFileForWrite(kTag, kSavePath, f)) {
      f.write(reinterpret_cast<const uint8_t*>(&cfg), sizeof(cfg));
      f.close();
    }
    dirty = false;
  }

  void recalculate() {
    struct tm t{};
    PrayerDate date{2026, 6, 15};
    if (halClock.localTime(t) && t.tm_year + 1900 >= 2024) {
      date.year = static_cast<uint16_t>(t.tm_year + 1900);
      date.month = static_cast<uint8_t>(t.tm_mon + 1);
      date.day = static_cast<uint8_t>(t.tm_mday);
    }
    prayer_calculate_day(settings, date, day);
  }
};

InkSalahActivity::InkSalahActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("InkSalah", renderer, mappedInput) {}

InkSalahActivity::~InkSalahActivity() = default;

std::unique_ptr<Activity> InkSalahActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) InkSalahActivity(renderer, mappedInput));
}

void InkSalahActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  impl_.reset(new Impl());
  impl_->load();
  impl_->lastClockMs = millis();
  requestUpdate();
}

void InkSalahActivity::prepareForSleep() {
  if (impl_) impl_->save();
}

void InkSalahActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void InkSalahActivity::loop() {
  if (!impl_) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->applyCity(impl_->cityIdx - 1, true);
    impl_->dirty = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->applyCity(impl_->cityIdx + 1, true);
    impl_->dirty = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (millis() - impl_->lastClockMs >= 30000) {
    impl_->lastClockMs = millis();
    impl_->recalculate();
    requestUpdate();
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }
  // City cycling bar [y=72..140]
  if (inRect(tx, ty, 20, 76, 68, 56)) {
    impl_->applyCity(impl_->cityIdx - 1, true);
    impl_->dirty = true;
    haptic_feedback::touchAction();
    requestUpdate();
  } else if (inRect(tx, ty, kW - 88, 76, 68, 56)) {
    impl_->applyCity(impl_->cityIdx + 1, true);
    impl_->dirty = true;
    haptic_feedback::touchAction();
    requestUpdate();
  } else if (inRect(tx, ty, 20, 650, 290, 62)) {
    // Cycle calculation method
    const size_t cnt = settings_calculation_method_count();
    size_t cur = 0;
    for (size_t i = 0; i < cnt; ++i) {
      if (const auto* def = settings_calculation_method_at(i)) {
        if (def->id == impl_->settings.calculation_method) {
          cur = i;
          break;
        }
      }
    }
    if (const auto* nxt = settings_calculation_method_at((cur + 1) % cnt)) {
      impl_->settings.calculation_method = nxt->id;
      impl_->recalculate();
      impl_->dirty = true;
      haptic_feedback::touchAction();
      requestUpdate();
    }
  } else if (inRect(tx, ty, 322, 650, 138, 62)) {
    impl_->settings.asr_school = impl_->settings.asr_school ? 0 : 1;
    impl_->recalculate();
    impl_->dirty = true;
    haptic_feedback::touchAction();
    requestUpdate();
  }
}

void InkSalahActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "INKSALAH PRAYER", false);

  // City selector
  renderer.drawRoundedRect(20, 76, 68, 56, 2, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 46, 76, 56, "<", true);
  renderer.drawRoundedRect(kW - 88, 76, 68, 56, 2, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, kW - 62, 76, 56, ">", true);
  toybox::drawCapsCentered(renderer, toybox::kUiFontId,
                           96 + (kW - 192 - renderer.getTextWidth(toybox::kUiFontId, impl_->settings.city)) / 2, 76, 56,
                           impl_->settings.city, true);

  // Next prayer hero banner
  uint8_t h = 12, m = 0;
  halClock.getTime(h, m);
  const uint16_t nowMin = static_cast<uint16_t>(h * 60 + m);
  constexpr PrayerId kOrder[5] = {PrayerId::Fajr, PrayerId::Dhuhr, PrayerId::Asr, PrayerId::Maghrib, PrayerId::Isha};
  constexpr PrayerTimeSlot kOrderSlot[5] = {PrayerTimeSlot::Fajr, PrayerTimeSlot::Dhuhr, PrayerTimeSlot::Asr,
                                            PrayerTimeSlot::Maghrib, PrayerTimeSlot::Isha};
  int nextIdx = 0;
  uint16_t nextMin = impl_->day.minutes[static_cast<size_t>(kOrderSlot[0])] + 24 * 60;
  for (int i = 0; i < 5; ++i) {
    const uint16_t pm = impl_->day.minutes[static_cast<size_t>(kOrderSlot[i])];
    if (pm > nowMin) {
      nextIdx = i;
      nextMin = pm;
      break;
    }
  }
  const int diff = nextMin - nowMin;
  const char* kNames[5] = {"Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"};

  renderer.fillRoundedRect(20, 148, kW - 40, 118, 12, Black);
  char nextTitle[48];
  std::snprintf(nextTitle, sizeof(nextTitle), "NEXT: %s  %02u:%02u", kNames[nextIdx],
                static_cast<unsigned>((nextMin % 1440) / 60), static_cast<unsigned>(nextMin % 60));
  renderer.drawText(toybox::kDisplayFontId, 38, 166, nextTitle, false);

  char sub[64];
  std::snprintf(sub, sizeof(sub), "In %dh %dm   |   Qibla %d deg", diff / 60, diff % 60,
                qiblaBearingDeg(impl_->settings.latitude, impl_->settings.longitude));
  renderer.drawText(toybox::kUiFontId, 38, 218, sub, false);

  // Date & Hijri strip
  char dateLine[64];
  std::snprintf(dateLine, sizeof(dateLine), "%s  %04u-%02u-%02u  |  %u %s %u AH", impl_->day.weekday,
                impl_->day.date.year, impl_->day.date.month, impl_->day.date.day, impl_->day.hijri_day,
                impl_->day.hijri_month_name, impl_->day.hijri_year);
  renderer.drawText(toybox::kTileFontId, 24, 280, dateLine, true);

  // Prayer rows
  struct RowSpec {
    const char* name;
    PrayerTimeSlot slot;
    bool highlight;
  } rows[6] = {
      {"Fajr", PrayerTimeSlot::Fajr, nextIdx == 0},
      {"Sunrise", PrayerTimeSlot::Sunrise, false},
      {"Dhuhr", PrayerTimeSlot::Dhuhr, nextIdx == 1},
      {"Asr", PrayerTimeSlot::Asr, nextIdx == 2},
      {"Maghrib", PrayerTimeSlot::Maghrib, nextIdx == 3},
      {"Isha", PrayerTimeSlot::Isha, nextIdx == 4},
  };
  for (int i = 0; i < 6; ++i) {
    const int ry = 312 + i * 54;
    if (rows[i].highlight) {
      renderer.drawRoundedRect(20, ry, kW - 40, 46, 3, 8, true);
    } else {
      renderer.drawLine(24, ry + 45, kW - 24, ry + 45, true);
    }
    const uint16_t pm = impl_->day.minutes[static_cast<size_t>(rows[i].slot)];
    char tbuf[12];
    std::snprintf(tbuf, sizeof(tbuf), "%02u:%02u", static_cast<unsigned>(pm / 60), static_cast<unsigned>(pm % 60));
    toybox::drawCapsCentered(renderer, toybox::kUiFontId, 36, ry, 46, rows[i].name, true);
    const int tw = renderer.getTextWidth(toybox::kDisplayFontId, tbuf);
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, kW - 36 - tw, ry, 46, tbuf, true);
  }

  // Method & Asr buttons at bottom
  renderer.drawRoundedRect(20, 650, 290, 62, 2, 10, true);
  char mbuf[40];
  std::snprintf(mbuf, sizeof(mbuf), "METHOD: %s", settings_method_short_name(impl_->settings.calculation_method));
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           20 + (290 - renderer.getTextWidth(toybox::kButtonFontId, mbuf)) / 2, 650, 62, mbuf, true);

  renderer.drawRoundedRect(322, 650, 138, 62, 2, 10, true);
  const char* albl = impl_->settings.asr_school ? "HANAFI" : "STD ASR";
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           322 + (138 - renderer.getTextWidth(toybox::kButtonFontId, albl)) / 2, 650, 62, albl, true);

  const char* foot = "From limengdu/inksalah (MIT)";
  renderer.drawText(toybox::kTileFontId, (kW - renderer.getTextWidth(toybox::kTileFontId, foot)) / 2, 744, foot, true);

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
