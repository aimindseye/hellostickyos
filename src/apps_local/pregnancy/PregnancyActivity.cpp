// Ported from Pregnancy Journal (https://github.com/sky18Dragon/Pregnancy-Journal)
// Copyright (c) 2026 limengdu — MIT License
#include "PregnancyActivity.h"

#include <Arduino.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <esp_timer.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "content_service.h"
#include "kick_counter.h"
#include "pregnancy_state.h"

namespace {

constexpr char kTag[] = "Pregnancy";
constexpr char kSavePath[] = "/.crosspoint/pregnancy.bin";
constexpr int kW = 480;
constexpr int kH = 800;

struct PersistedState {
  uint32_t magic = 0x5052474Eu;
  PregnancyProfile profile = {};
  uint16_t todayKicks = 0;
  int32_t kicksDayIdx = 0;
};

enum class Tab : uint8_t { Dashboard = 0, Baby, Mom, Kicks, Setup };

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

PregnancyDate todayDate() {
  struct tm t{};
  if (halClock.localTime(t) && t.tm_year + 1900 >= 2024) {
    return {static_cast<uint16_t>(t.tm_year + 1900), static_cast<uint8_t>(t.tm_mon + 1),
            static_cast<uint8_t>(t.tm_mday)};
  }
  return {2026, 6, 15};
}

}  // namespace

struct PregnancyActivity::Impl {
  PregnancyProfile profile = {};
  PregnancyDate today = {};
  PregnancyProgress progress = {};
  WeekContent content = {};
  KickCounter kicks;
  bool kickActive = false;
  uint16_t todayKicks = 0;
  int32_t kicksDayIdx = 0;

  Tab tab = Tab::Dashboard;
  int editYear = 2026;
  int editMonth = 12;
  int editDay = 1;
  bool dirty = false;
  bool fullRefresh = true;
  uint32_t lastTickMs = 0;

  void load() {
    today = todayDate();
    PersistedState st{};
    HalFile f;
    bool loaded = false;
    if (Storage.openFileForRead(kTag, kSavePath, f) &&
        f.read(reinterpret_cast<uint8_t*>(&st), sizeof(st)) == sizeof(st) && st.magic == 0x5052474Eu &&
        pregnancy_profile_valid(st.profile)) {
      profile = st.profile;
      loaded = true;
    }
    int32_t todayIdx = 0;
    pregnancy_date_to_day_index(today, todayIdx);
    if (loaded && st.kicksDayIdx == todayIdx) {
      todayKicks = st.todayKicks;
      kicksDayIdx = todayIdx;
    } else {
      todayKicks = 0;
      kicksDayIdx = todayIdx;
    }

    if (!loaded) {
      int32_t defIdx = todayIdx + 140;
      PregnancyDate due{};
      pregnancy_date_from_day_index(defIdx, due);
      pregnancy_profile_from_due_date(due, profile);
      tab = Tab::Setup;
    }
    editYear = profile.estimated_due_date.year;
    editMonth = profile.estimated_due_date.month;
    editDay = profile.estimated_due_date.day;
    recompute();
  }

  void save() {
    if (!dirty || !Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    PersistedState st{};
    st.profile = profile;
    st.todayKicks = todayKicks;
    st.kicksDayIdx = kicksDayIdx;
    HalFile f;
    if (Storage.openFileForWrite(kTag, kSavePath, f)) {
      f.write(reinterpret_cast<const uint8_t*>(&st), sizeof(st));
      f.close();
    }
    dirty = false;
  }

  void recompute() {
    pregnancy_progress_calculate(today, profile, progress);
    content = pregnancy_content_for_week(std::clamp<int>(progress.weeks, 1, 40));
  }
};

PregnancyActivity::PregnancyActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Pregnancy", renderer, mappedInput) {}

PregnancyActivity::~PregnancyActivity() = default;

std::unique_ptr<Activity> PregnancyActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) PregnancyActivity(renderer, mappedInput));
}

void PregnancyActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  impl_.reset(new Impl());
  impl_->load();
  impl_->lastTickMs = millis();
  requestUpdate();
}

void PregnancyActivity::prepareForSleep() {
  if (impl_) impl_->save();
}

void PregnancyActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void PregnancyActivity::loop() {
  if (!impl_) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (impl_->tab != Tab::Setup) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
      impl_->tab = static_cast<Tab>((static_cast<int>(impl_->tab) + 3) % 4);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      impl_->tab = static_cast<Tab>((static_cast<int>(impl_->tab) + 1) % 4);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
  }

  if (impl_->kickActive && millis() - impl_->lastTickMs >= 1000) {
    impl_->lastTickMs = millis();
    if (impl_->tab == Tab::Kicks) requestUpdate();
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;

  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (impl_->tab == Tab::Setup) {
    auto clampDate = [&]() {
      if (impl_->editMonth < 1) impl_->editMonth = 12;
      if (impl_->editMonth > 12) impl_->editMonth = 1;
      if (impl_->editDay < 1) impl_->editDay = 28;
      if (impl_->editDay > 31) impl_->editDay = 1;
    };
    if (inRect(tx, ty, 40, 220, 90, 60)) { impl_->editYear--; haptic_feedback::touchAction(); requestUpdate(); }
    else if (inRect(tx, ty, 350, 220, 90, 60)) { impl_->editYear++; haptic_feedback::touchAction(); requestUpdate(); }
    else if (inRect(tx, ty, 40, 310, 90, 60)) { impl_->editMonth--; clampDate(); haptic_feedback::touchAction(); requestUpdate(); }
    else if (inRect(tx, ty, 350, 310, 90, 60)) { impl_->editMonth++; clampDate(); haptic_feedback::touchAction(); requestUpdate(); }
    else if (inRect(tx, ty, 40, 400, 90, 60)) { impl_->editDay--; clampDate(); haptic_feedback::touchAction(); requestUpdate(); }
    else if (inRect(tx, ty, 350, 400, 90, 60)) { impl_->editDay++; clampDate(); haptic_feedback::touchAction(); requestUpdate(); }
    else if (inRect(tx, ty, 40, 560, 400, 76)) {
      PregnancyDate due{static_cast<uint16_t>(impl_->editYear), static_cast<uint8_t>(impl_->editMonth),
                        static_cast<uint8_t>(std::min(impl_->editDay, 28))};
      if (pregnancy_date_valid({static_cast<uint16_t>(impl_->editYear), static_cast<uint8_t>(impl_->editMonth),
                                static_cast<uint8_t>(impl_->editDay)})) {
        due.day = static_cast<uint8_t>(impl_->editDay);
      }
      pregnancy_profile_from_due_date(due, impl_->profile);
      impl_->recompute();
      impl_->dirty = true;
      impl_->save();
      impl_->tab = Tab::Dashboard;
      impl_->fullRefresh = true;
      haptic_feedback::touchAction();
      requestUpdate();
    }
    return;
  }

  // Bottom 4-tab bar [y=726..800]
  if (ty >= 724) {
    const int idx = std::clamp(tx / (kW / 4), 0, 3);
    impl_->tab = static_cast<Tab>(idx);
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  if (impl_->tab == Tab::Dashboard && inRect(tx, ty, 316, 78, 144, 44)) {
    impl_->tab = Tab::Setup;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  if (impl_->tab == Tab::Kicks) {
    const int64_t nowUs = esp_timer_get_time();
    if (!impl_->kickActive && inRect(tx, ty, 40, 300, 400, 120)) {
      uint8_t h = 12, m = 0;
      halClock.getTime(h, m);
      impl_->kicks.begin(impl_->today, h, m, KickPeriod::Morning, nowUs, KickMode::CountToTen);
      impl_->kickActive = true;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (impl_->kickActive) {
      if (inRect(tx, ty, 40, 260, 400, 190)) {
        if (impl_->kicks.add(nowUs)) {
          impl_->todayKicks++;
          impl_->dirty = true;
        }
        haptic_feedback::touchAction();
        requestUpdate();
      } else if (inRect(tx, ty, 40, 480, 190, 74)) {
        if (impl_->kicks.undo() && impl_->todayKicks > 0) {
          impl_->todayKicks--;
          impl_->dirty = true;
        }
        haptic_feedback::touchAction();
        requestUpdate();
      } else if (inRect(tx, ty, 250, 480, 190, 74)) {
        impl_->kickActive = false;
        impl_->save();
        haptic_feedback::touchAction();
        requestUpdate();
      }
    }
  }
}

void PregnancyActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "PREGNANCY JOURNAL", false);

  auto drawWrapped = [&](int x, int y, int maxW, const char* txt, int fontId) -> int {
    if (!txt || !txt[0]) return y;
    const int lh = renderer.getLineHeight(fontId) + 4;
    char line[96] = {};
    const char* p = txt;
    while (*p && y < 700) {
      while (*p == ' ') ++p;
      if (!*p) break;
      const char* e = p;
      while (*e && *e != ' ' && *e != '\n') ++e;
      char w[48];
      const size_t wl = std::min<size_t>(sizeof(w) - 1, static_cast<size_t>(e - p));
      std::memcpy(w, p, wl);
      w[wl] = 0;
      char cand[96];
      if (line[0]) std::snprintf(cand, sizeof(cand), "%s %s", line, w);
      else std::snprintf(cand, sizeof(cand), "%s", w);
      if (renderer.getTextWidth(fontId, cand) <= maxW) {
        std::snprintf(line, sizeof(line), "%s", cand);
      } else {
        renderer.drawText(fontId, x, y, line, true);
        y += lh;
        std::snprintf(line, sizeof(line), "%s", w);
      }
      if (*e == '\n') {
        renderer.drawText(fontId, x, y, line, true);
        y += lh;
        line[0] = 0;
        p = e + 1;
      } else {
        p = e;
      }
    }
    if (line[0] && y < 700) {
      renderer.drawText(fontId, x, y, line, true);
      y += lh;
    }
    return y;
  };

  if (impl_->tab == Tab::Setup) {
    renderer.drawText(toybox::kDisplayFontId, 40, 110, "Set Estimated Due Date", true);
    auto row = [&](int y, const char* lbl, int val) {
      renderer.drawText(toybox::kButtonFontId, 40, y - 26, lbl, true);
      renderer.drawRoundedRect(40, y, 90, 60, 2, 8, true);
      renderer.drawRoundedRect(350, y, 90, 60, 2, 8, true);
      renderer.drawRoundedRect(142, y, 196, 60, 1, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 76, y, 60, "-", true);
      toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 386, y, 60, "+", true);
      char buf[16];
      std::snprintf(buf, sizeof(buf), "%d", val);
      toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, 142 + (196 - renderer.getTextWidth(toybox::kDisplayFontId, buf)) / 2,
                               y, 60, buf, true);
    };
    row(220, "YEAR", impl_->editYear);
    row(310, "MONTH", impl_->editMonth);
    row(400, "DAY", impl_->editDay);

    renderer.fillRoundedRect(40, 560, 400, 76, 10, Black);
    const char* sv = "SAVE DUE DATE";
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, (kW - renderer.getTextWidth(toybox::kDisplayFontId, sv)) / 2,
                             560, 76, sv, false);
  } else {
    char buf[96];
    if (impl_->tab == Tab::Dashboard) {
      renderer.drawText(toybox::kButtonFontId, 24, 88, pregnancy_stage_name(impl_->progress.stage), true);
      renderer.drawRoundedRect(316, 78, 144, 44, 1, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kTileFontId, 344, 78, 44, "EDIT DATE", true);

      std::snprintf(buf, sizeof(buf), "%dw %dd", impl_->progress.weeks, impl_->progress.days);
      renderer.drawText(toybox::kHugeFontId, 24, 132, buf, true);

      // Progress bar
      renderer.drawRoundedRect(24, 232, kW - 48, 22, 2, 11, true);
      const int fw = ((kW - 56) * std::clamp<int>(impl_->progress.percent, 0, 100)) / 100;
      if (fw > 4) renderer.fillRoundedRect(28, 236, fw, 14, 7, Black);

      std::snprintf(buf, sizeof(buf), "%d%%  |  %d days until due (%04u-%02u-%02u)", impl_->progress.percent,
                    impl_->progress.days_until_due_date, impl_->profile.estimated_due_date.year,
                    impl_->profile.estimated_due_date.month, impl_->profile.estimated_due_date.day);
      renderer.drawText(toybox::kTileFontId, 24, 268, buf, true);

      // Baby size box
      renderer.drawRoundedRect(24, 308, kW - 48, 140, 2, 10, true);
      renderer.drawText(toybox::kButtonFontId, 40, 324, "BABY THIS WEEK", true);
      renderer.drawText(toybox::kDisplayFontId, 40, 356, impl_->content.baby_size_text ? impl_->content.baby_size_text : "Growing", true);
      renderer.drawText(toybox::kUiFontId, 40, 406, impl_->content.baby_weight_text ? impl_->content.baby_weight_text : "", true);

      // Daily tip
      renderer.drawRoundedRect(24, 466, kW - 48, 230, 1, 10, true);
      renderer.drawText(toybox::kButtonFontId, 40, 482, "DAILY NOTE", true);
      drawWrapped(40, 514, kW - 80, impl_->content.daily_advice, toybox::kUiFontId);
    } else if (impl_->tab == Tab::Baby) {
      std::snprintf(buf, sizeof(buf), "Week %d - Baby Growth", std::clamp<int>(impl_->progress.weeks, 1, 40));
      renderer.drawText(toybox::kDisplayFontId, 24, 86, buf, true);
      renderer.drawText(toybox::kUiFontId, 24, 136, impl_->content.baby_size_text ? impl_->content.baby_size_text : "", true);
      renderer.drawText(toybox::kButtonFontId, 24, 174, impl_->content.baby_weight_text ? impl_->content.baby_weight_text : "", true);
      renderer.drawLine(24, 214, kW - 24, 214, true);
      drawWrapped(24, 232, kW - 48, impl_->content.baby_development, toybox::kUiFontId);
    } else if (impl_->tab == Tab::Mom) {
      std::snprintf(buf, sizeof(buf), "Week %d - Maternal Care", std::clamp<int>(impl_->progress.weeks, 1, 40));
      renderer.drawText(toybox::kDisplayFontId, 24, 86, buf, true);
      renderer.drawLine(24, 136, kW - 24, 136, true);
      int nextY = drawWrapped(24, 156, kW - 48, impl_->content.mother_changes, toybox::kUiFontId);
      renderer.drawLine(24, nextY + 12, kW - 24, nextY + 12, true);
      drawWrapped(24, nextY + 28, kW - 48, impl_->content.daily_advice, toybox::kUiFontId);
    } else if (impl_->tab == Tab::Kicks) {
      renderer.drawText(toybox::kDisplayFontId, 24, 86, "Kick Counter", true);
      std::snprintf(buf, sizeof(buf), "Today's recorded kicks: %u", static_cast<unsigned>(impl_->todayKicks));
      renderer.drawText(toybox::kUiFontId, 24, 140, buf, true);

      if (!impl_->kickActive) {
        renderer.fillRoundedRect(40, 300, 400, 120, 14, Black);
        const char* st = "START KICK SESSION";
        toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, (kW - renderer.getTextWidth(toybox::kDisplayFontId, st)) / 2,
                                 300, 120, st, false);
        renderer.drawText(toybox::kButtonFontId, 40, 444, "Count-to-10 fetal movement timer.", true);
      } else {
        const int64_t nowUs = esp_timer_get_time();
        std::snprintf(buf, sizeof(buf), "Kicks: %u / 10   (%u min)", static_cast<unsigned>(impl_->kicks.count()),
                      static_cast<unsigned>(impl_->kicks.elapsed_minutes(nowUs)));
        renderer.drawText(toybox::kUiFontId, 40, 208, buf, true);

        renderer.fillRoundedRect(40, 260, 400, 190, 16, Black);
        const char* tapLbl = impl_->kicks.target_reached() ? "10 REACHED!" : "TAP ON KICK";
        toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, (kW - renderer.getTextWidth(toybox::kDisplayFontId, tapLbl)) / 2,
                                 260, 190, tapLbl, false);

        renderer.drawRoundedRect(40, 480, 190, 74, 2, 10, true);
        toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 40 + (190 - renderer.getTextWidth(toybox::kButtonFontId, "UNDO")) / 2,
                                 480, 74, "UNDO", true);
        renderer.drawRoundedRect(250, 480, 190, 74, 2, 10, true);
        toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 250 + (190 - renderer.getTextWidth(toybox::kButtonFontId, "FINISH")) / 2,
                                 480, 74, "FINISH", true);
      }
    }

    // Bottom 4-tab bar
    renderer.drawLine(0, 724, kW, 724, true);
    const char* tabs[4] = {"TODAY", "BABY", "MOM", "KICKS"};
    for (int i = 0; i < 4; ++i) {
      const int x = i * (kW / 4);
      const bool active = (static_cast<int>(impl_->tab) == i);
      if (active) renderer.fillRect(x, 725, kW / 4, 75, true);
      const int tw = renderer.getTextWidth(toybox::kButtonFontId, tabs[i]);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, x + (kW / 4 - tw) / 2, 725, 75, tabs[i], !active);
    }
  }

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
