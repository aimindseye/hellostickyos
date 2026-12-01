// Ported from RxNudge (MIT License)
#include "RxNudgeActivity.h"

#include <Arduino.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <esp_timer.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "app_core/app_model.h"
#include "core/civil.h"
#include "core/clock.h"
#include "core/codec.h"
#include "core/demo_data.h"
#include "core/dose_log.h"
#include "core/json.h"
#include "core/presets.h"

namespace {

constexpr char kTag[] = "RxNudge";
constexpr char kDbPath[] = "/.crosspoint/rxnudge/db.json";
constexpr char kLogPath[] = "/.crosspoint/rxnudge/log.jsonl";
constexpr int kW = 480;
constexpr int kH = 800;

class SystemClock final : public core::IClock {
 public:
  int64_t nowUtc() const override {
    time_t now = std::time(nullptr);
    if (now < 1700000000L) return 1781524800LL;  // Safe fallback if RTC unsynced
    return static_cast<int64_t>(now);
  }
};

class StorageLogSink final : public core::IDoseLogSink {
 public:
  bool append(const core::DoseLogEntry& e) override {
    if (!Storage.ready()) return false;
    Storage.ensureDirectoryExists("/.crosspoint");
    Storage.ensureDirectoryExists("/.crosspoint/rxnudge");
    const std::string line = core::encodeLogEntry(e).dump(false) + "\n";
    HalFile f;
    if (!Storage.openFileForAppend(kTag, kLogPath, f)) return false;
    f.write(reinterpret_cast<const uint8_t*>(line.data()), line.size());
    f.close();
    return true;
  }
};

enum class View : uint8_t { Today = 0, Prn, History, AddQuick };

const char* stateShort(app::RowState s) {
  switch (s) {
    case app::RowState::Due:
      return "DUE";
    case app::RowState::Snoozed:
      return "SNOOZE";
    case app::RowState::Taken:
      return "TAKEN";
    case app::RowState::TakenLate:
      return "LATE";
    case app::RowState::Skipped:
      return "SKIP";
    case app::RowState::Missed:
      return "MISSED";
    default:
      return "WAIT";
  }
}

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

}  // namespace

struct RxNudgeActivity::Impl {
  SystemClock clock;
  StorageLogSink sink;
  core::Database db;
  std::unique_ptr<app::AppModel> model;

  View view = View::Today;
  int profIdx = 0;
  int selectedRow = 0;
  int scroll = 0;
  int quickIdx = 0;
  bool dirtyDb = false;
  bool fullRefresh = true;
  uint32_t lastTickMs = 0;

  void load() {
    bool loaded = false;
    std::string raw;
    if (Storage.readFileToString(kTag, kDbPath, 65536, raw)) {
      core::JsonValue root;
      if (core::parseJson(raw, root)) {
        std::string err;
        if (core::decodeDatabase(root, db, &err)) {
          loaded = true;
        }
      }
    }
    core::PosixTz tz;
    core::parsePosixTz(db.settings.tz, tz);
    if (!loaded || db.profiles.empty()) {
      const int32_t today = core::utcToLocal(tz, clock.nowUtc()).days;
      db = core::makeDemoDatabase(today);
      core::parsePosixTz(db.settings.tz, tz);
      dirtyDb = true;
    }
    model.reset(new app::AppModel(clock, db, &sink));

    std::vector<core::DoseLogEntry> logs;
    std::string logRaw;
    if (Storage.readFileToString(kTag, kLogPath, 131072, logRaw)) {
      size_t pos = 0;
      while (pos < logRaw.size()) {
        size_t eol = logRaw.find('\n', pos);
        if (eol == std::string::npos) eol = logRaw.size();
        const std::string line = logRaw.substr(pos, eol - pos);
        pos = eol + 1;
        if (line.empty()) continue;
        core::JsonValue j;
        core::DoseLogEntry e;
        if (core::parseJson(line, j) && core::decodeLogEntry(j, e)) {
          logs.push_back(std::move(e));
        }
      }
    } else if (!loaded) {
      logs = core::makeDemoLog(db, tz, clock.nowUtc(), 7);
    }
    model->setRecentLog(logs);
    model->startEngine(clock.nowUtc());
    model->process();
  }

  void saveDb() {
    if (!dirtyDb || !Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    Storage.ensureDirectoryExists("/.crosspoint/rxnudge");
    const std::string json = core::encodeDatabase(db).dump(false);
    HalFile f;
    if (Storage.openFileForWrite(kTag, kDbPath, f)) {
      f.write(reinterpret_cast<const uint8_t*>(json.data()), json.size());
      f.close();
    }
    dirtyDb = false;
  }

  uint8_t activeProfileId() const {
    if (db.profiles.empty()) return 1;
    return db.profiles[std::clamp(profIdx, 0, static_cast<int>(db.profiles.size()) - 1)].id;
  }
};

RxNudgeActivity::RxNudgeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("RxNudge", renderer, mappedInput) {}

RxNudgeActivity::~RxNudgeActivity() = default;

std::unique_ptr<Activity> RxNudgeActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) RxNudgeActivity(renderer, mappedInput));
}

void RxNudgeActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  impl_.reset(new Impl());
  impl_->load();
  impl_->lastTickMs = millis();
  requestUpdate();
}

void RxNudgeActivity::prepareForSleep() {
  if (impl_) impl_->saveDb();
}

void RxNudgeActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void RxNudgeActivity::loop() {
  if (!impl_ || !impl_->model) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (millis() - impl_->lastTickMs >= 15000) {
    impl_->lastTickMs = millis();
    if (!impl_->model->process().empty()) requestUpdate();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->selectedRow = std::max(0, impl_->selectedRow - 1);
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->selectedRow++;
    haptic_feedback::touchAction();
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

  // Bottom 4-tab bar [y=724..800]
  if (ty >= 724) {
    impl_->view = static_cast<View>(std::clamp(tx / (kW / 4), 0, 3));
    impl_->selectedRow = 0;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  // Profile switch pill [top right under header]
  if (inRect(tx, ty, 300, 74, 160, 44) && impl_->db.profiles.size() > 1) {
    impl_->profIdx = (impl_->profIdx + 1) % static_cast<int>(impl_->db.profiles.size());
    impl_->selectedRow = 0;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  const uint8_t pid = impl_->activeProfileId();
  if (impl_->view == View::Today) {
    const auto vm = impl_->model->today(pid);
    // Tap a dose row
    for (int i = 0; i < 6 && i + impl_->scroll < static_cast<int>(vm.rows.size()); ++i) {
      if (inRect(tx, ty, 16, 134 + i * 76, kW - 32, 68)) {
        impl_->selectedRow = i + impl_->scroll;
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
    }
    // Action bar [y=616..684]
    if (!vm.rows.empty()) {
      const int idx = std::clamp(impl_->selectedRow, 0, static_cast<int>(vm.rows.size()) - 1);
      const uint64_t evId = vm.rows[idx].eventId;
      if (inRect(tx, ty, 16, 616, 140, 66)) {
        app::DoseCommand cmd;
        cmd.type = app::CommandType::Take;
        cmd.add(evId);
        impl_->model->execute(cmd);
        haptic_feedback::touchAction();
        requestUpdate();
      } else if (inRect(tx, ty, 170, 616, 140, 66)) {
        app::DoseCommand cmd;
        cmd.type = app::CommandType::Snooze;
        cmd.minutes = 10;
        cmd.add(evId);
        impl_->model->execute(cmd);
        haptic_feedback::touchAction();
        requestUpdate();
      } else if (inRect(tx, ty, 324, 616, 140, 66)) {
        app::DoseCommand cmd;
        cmd.type = app::CommandType::Skip;
        cmd.add(evId);
        impl_->model->execute(cmd);
        haptic_feedback::touchAction();
        requestUpdate();
      }
    }
  } else if (impl_->view == View::Prn) {
    const auto vm = impl_->model->prn(pid);
    for (int i = 0; i < 5 && i < static_cast<int>(vm.rows.size()); ++i) {
      if (inRect(tx, ty, 16, 140 + i * 96, kW - 32, 84) && vm.rows[i].allowed) {
        app::DoseCommand cmd;
        cmd.type = app::CommandType::TakePrn;
        cmd.medId = vm.rows[i].medId;
        impl_->model->execute(cmd);
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
    }
  } else if (impl_->view == View::AddQuick) {
    constexpr int kQuickCnt = 4;
    for (int i = 0; i < kQuickCnt; ++i) {
      if (inRect(tx, ty, 20, 150 + i * 84, kW - 40, 72)) {
        impl_->quickIdx = i;
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
    }
    if (inRect(tx, ty, 20, 560, kW - 40, 74)) {
      struct QuickMed {
        const char* name;
        const char* dose;
        core::ScheduleTemplate tpl;
      };
      constexpr QuickMed kTemplates[4] = {
          {"Vitamin D3", "1000 IU", core::ScheduleTemplate::OnceMorning},
          {"Omega-3 Fish Oil", "1 capsule", core::ScheduleTemplate::TwiceDaily},
          {"Ibuprofen (PRN)", "200 mg", core::ScheduleTemplate::AsNeeded},
          {"Magnesium", "400 mg", core::ScheduleTemplate::Bedtime},
      };
      core::Medication m;
      m.id = core::nextMedicationId(impl_->db);
      m.profileId = pid;
      m.name = kTemplates[impl_->quickIdx].name;
      m.doseText = kTemplates[impl_->quickIdx].dose;
      m.startDay = impl_->model->today();
      core::applyScheduleTemplate(m, kTemplates[impl_->quickIdx].tpl);
      impl_->db.meds.push_back(std::move(m));
      impl_->dirtyDb = true;
      impl_->saveDb();
      impl_->model->process();
      impl_->view = View::Today;
      haptic_feedback::touchAction();
      requestUpdate();
    }
  }
}

void RxNudgeActivity::render(RenderLock&&) {
  if (!impl_ || !impl_->model) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "RX NUDGE", false);

  const uint8_t pid = impl_->activeProfileId();
  const auto home = impl_->model->home(0, 4);
  renderer.drawText(toybox::kTileFontId, 20, 82, home.clock.c_str(), true);

  std::string profName = "Profile";
  for (const auto& p : impl_->db.profiles) {
    if (p.id == pid) {
      profName = p.name;
      break;
    }
  }
  renderer.drawRoundedRect(300, 74, 160, 40, 1, 8, true);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           300 + (160 - renderer.getTextWidth(toybox::kButtonFontId, profName.c_str())) / 2, 74, 40,
                           profName.c_str(), true);

  if (impl_->view == View::Today) {
    const auto vm = impl_->model->today(pid);
    char prog[48];
    std::snprintf(prog, sizeof(prog), "TODAY: %d of %d taken", vm.taken, vm.total);
    renderer.drawText(toybox::kUiFontId, 20, 102, prog, true);

    if (vm.rows.empty()) {
      renderer.drawText(toybox::kUiFontId, 20, 260, "No doses scheduled today.", true);
    } else {
      impl_->selectedRow = std::clamp(impl_->selectedRow, 0, static_cast<int>(vm.rows.size()) - 1);
      if (impl_->selectedRow < impl_->scroll) impl_->scroll = impl_->selectedRow;
      if (impl_->selectedRow >= impl_->scroll + 6) impl_->scroll = impl_->selectedRow - 5;

      for (int i = 0; i < 6 && i + impl_->scroll < static_cast<int>(vm.rows.size()); ++i) {
        const auto& r = vm.rows[i + impl_->scroll];
        const int ry = 136 + i * 76;
        const bool sel = (i + impl_->scroll == impl_->selectedRow);
        renderer.drawRoundedRect(16, ry, kW - 32, 68, sel ? 3 : 1, 8, true);
        renderer.drawText(toybox::kButtonFontId, 28, ry + 8, r.time.c_str(), true);
        renderer.drawText(toybox::kUiFontId, 112, ry + 8, r.med.c_str(), true);
        renderer.drawText(toybox::kTileFontId, 112, ry + 40, r.dose.c_str(), true);

        const char* st = stateShort(r.state);
        const int sw = renderer.getTextWidth(toybox::kButtonFontId, st);
        renderer.drawText(toybox::kButtonFontId, kW - 30 - sw, ry + 22, st, true);
      }

      // Action buttons
      renderer.fillRoundedRect(16, 616, 140, 66, 10, Black);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                               16 + (140 - renderer.getTextWidth(toybox::kButtonFontId, "TAKE")) / 2, 616, 66, "TAKE",
                               false);
      renderer.drawRoundedRect(170, 616, 140, 66, 2, 10, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                               170 + (140 - renderer.getTextWidth(toybox::kButtonFontId, "SNOOZE")) / 2, 616, 66,
                               "SNOOZE", true);
      renderer.drawRoundedRect(324, 616, 140, 66, 2, 10, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                               324 + (140 - renderer.getTextWidth(toybox::kButtonFontId, "SKIP")) / 2, 616, 66, "SKIP",
                               true);
    }
  } else if (impl_->view == View::Prn) {
    const auto vm = impl_->model->prn(pid);
    renderer.drawText(toybox::kDisplayFontId, 20, 108, "As-Needed (PRN)", true);
    if (vm.rows.empty()) {
      renderer.drawText(toybox::kUiFontId, 20, 220, "No PRN medications configured.", true);
    } else {
      for (int i = 0; i < 5 && i < static_cast<int>(vm.rows.size()); ++i) {
        const auto& r = vm.rows[i];
        const int ry = 156 + i * 96;
        renderer.drawRoundedRect(16, ry, kW - 32, 84, r.allowed ? 2 : 1, 10, true);
        renderer.drawText(toybox::kUiFontId, 30, ry + 12, (r.med + " (" + r.dose + ")").c_str(), true);
        renderer.drawText(toybox::kTileFontId, 30, ry + 48, r.status.c_str(), true);
      }
    }
  } else if (impl_->view == View::History) {
    const auto vm = impl_->model->history(pid, app::HistoryMode::Week, impl_->model->today(), true);
    renderer.drawText(toybox::kDisplayFontId, 20, 112, "7-Day Adherence", true);
    char b[64];
    std::snprintf(b, sizeof(b), "%d%% adherence   |   Streak %d days", vm.percent, vm.streak);
    renderer.drawText(toybox::kUiFontId, 20, 166, b, true);
    std::snprintf(b, sizeof(b), "On time: %d   Late: %d   Skipped: %d   Missed: %d", vm.onTime, vm.late, vm.skipped,
                  vm.missed);
    renderer.drawText(toybox::kButtonFontId, 20, 208, b, true);

    int y = 264;
    for (const auto& pm : vm.perMed) {
      if (y > 670) break;
      renderer.drawRoundedRect(20, y, kW - 40, 56, 1, 8, true);
      renderer.drawText(toybox::kUiFontId, 34, y + 14, pm.med.c_str(), true);
      char pct[24];
      std::snprintf(pct, sizeof(pct), "%d%% (%d/%d)", pm.percent, pm.taken, pm.total);
      const int pw = renderer.getTextWidth(toybox::kButtonFontId, pct);
      renderer.drawText(toybox::kButtonFontId, kW - 36 - pw, y + 18, pct, true);
      y += 66;
    }
  } else if (impl_->view == View::AddQuick) {
    renderer.drawText(toybox::kDisplayFontId, 20, 108, "Quick Add Schedule", true);
    const char* labels[4] = {
        "Vitamin D3 - 1000 IU (Morning)",
        "Omega-3 - 1 cap (Twice Daily)",
        "Ibuprofen - 200 mg (As Needed)",
        "Magnesium - 400 mg (Bedtime)",
    };
    for (int i = 0; i < 4; ++i) {
      const bool sel = (impl_->quickIdx == i);
      renderer.drawRoundedRect(20, 150 + i * 84, kW - 40, 72, sel ? 3 : 1, 10, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 36, 150 + i * 84, 72, labels[i], true);
    }
    renderer.fillRoundedRect(20, 560, kW - 40, 74, 12, Black);
    const char* add = "ADD MEDICATION";
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, (kW - renderer.getTextWidth(toybox::kDisplayFontId, add)) / 2,
                             560, 74, add, false);
  }

  // Bottom 4-tab bar
  renderer.drawLine(0, 724, kW, 724, true);
  const char* tabs[4] = {"TODAY", "PRN", "STATS", "+ ADD"};
  for (int i = 0; i < 4; ++i) {
    const int x = i * (kW / 4);
    const bool active = (static_cast<int>(impl_->view) == i);
    if (active) renderer.fillRect(x, 725, kW / 4, 75, true);
    const int tw = renderer.getTextWidth(toybox::kButtonFontId, tabs[i]);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, x + (kW / 4 - tw) / 2, 725, 75, tabs[i], !active);
  }

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
