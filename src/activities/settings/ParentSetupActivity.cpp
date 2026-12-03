#include "ParentSetupActivity.h"

#include <algorithm>
#include <charconv>
#include <cstdio>

#include "AboutActivity.h"
#include "ClockSettingsActivity.h"
#include "CrossPointSettings.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "apps_local/flashcards/FlashSettingsActivity.h"
#include "apps_local/tools/FontManagementActivity.h"
#include "hellosticky/parent_config_io.h"
#include "hellosticky/stationery_shell.h"
#include "hellosticky/study_gate.h"
#include "util/DictionaryRegistry.h"

namespace paper = hellosticky::stationery;
namespace config = hellosticky;
namespace pin = hellosticky::parentpin;
using Button = MappedInputManager::Button;
using hellosticky::bento::Box;

namespace {

constexpr const char* setupRows[] = {"Reading", "Study-to-Play", "Quiet hours", "Wi-Fi", "Clock",
                                     "Card text", "Maintenance", "Change PIN"};
constexpr const char* readingRows[] = {"Definition dictionary", "Manage fonts"};
constexpr const char* maintenanceRows[] = {"Device information"};
constexpr const char* quietGroup = "quiet_hours";
constexpr const char* goalsGroup = "study_to_play";
constexpr const char* questOptions = "quest_options";

struct Goal {
  const char* label;
  const char* field;
  int config::ParentConfig::*member;
  int max;
  const char* subgroup = nullptr;
};

constexpr Goal goals[] = {
    {"Reading minutes", "reading_minutes", &config::ParentConfig::reqReadingMinutes, 1440, questOptions},
    {"Flashcards reviewed", "flashcards_reviewed", &config::ParentConfig::reqFlashcards, 999, questOptions},
    {"Tutor accuracy %", "tutor_lessons_min_accuracy_pct", &config::ParentConfig::reqTutorAccuracyPct, 100, questOptions},
    {"Spiral questions correct", "spiral_review_pass_score", &config::ParentConfig::reqSpiralPassScore, 3, questOptions},
    {"Daily reset hour", "reset_hour_local", &config::ParentConfig::resetHourLocal, 23},
};

Box row(int width, int height, int index, int count) {
  const int top = paper::headerBottom + 12;
  const int pitch = std::min(69, (height - top - 64) / count);
  return {paper::contentInset, top + index * pitch, width - 2 * paper::contentInset, pitch - 6};
}

Box keyBox(int width, int height, int key) {
  constexpr int top = paper::headerBottom + 92;
  const int pitchX = (width - 2 * paper::contentInset) / 3;
  const int pitchY = std::min(88, (height - top - 62) / 4);
  return {paper::contentInset + key % 3 * pitchX, top + key / 3 * pitchY, pitchX - 7, pitchY - 7};
}

std::string hhmm(int minutes) {
  char text[8];
  std::snprintf(text, sizeof(text), "%02d:%02d", minutes / 60, minutes % 60);
  return text;
}

bool isTime(std::string_view value) {
  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  return value.size() == 5 && digit(value[0]) && digit(value[1]) && value[2] == ':' &&
         value[3] >= '0' && value[3] <= '5' && digit(value[4]) &&
         (value[0] < '2' || (value[0] == '2' && value[1] <= '3'));
}

}  // namespace

void ParentSetupActivity::onEnter() {
  Activity::onEnter();
  switch (pin::state()) {
    case pin::State::Unset: show(View::Create); break;
    case pin::State::Set: show(View::Unlock); break;
    case pin::State::Unavailable: show(View::Unavailable); break;
  }
}

void ParentSetupActivity::onExit() {
  digits.fill(0);
  candidate.fill(0);
  Activity::onExit();
}

void ParentSetupActivity::show(View screen) {
  view = screen;
  digits.fill(0);
  if (view != View::Confirm) candidate.fill(0);
  digitCount = selected = 0;
  buttonFocus = false;
  status.clear();
  requestUpdate();
}

bool ParentSetupActivity::keypad() const {
  return view == View::Unlock || view == View::Create || view == View::Confirm;
}

void ParentSetupActivity::authorize() {
  if (confirmOnly) {
    setResult(ActivityResult(MenuResult{.action = 1}));
    finish();
  } else {
    show(View::Setup);
  }
}

void ParentSetupActivity::submitPin() {
  if (digitCount != pin::length) {
    status = "Enter all six digits.";
    return;
  }
  if (view == View::Create) {
    candidate = digits;
    show(View::Confirm);
    return;
  }
  if (view == View::Confirm) {
    if (candidate != digits) {
      show(View::Create);
      status = "The PINs did not match. Try again.";
    } else if (pin::save({digits.data(), digits.size()})) {
      changingPin = false;
      authorize();
    } else {
      status = "Could not save the PIN.";
    }
  } else {
    switch (pin::verify({digits.data(), digits.size()}, millis())) {
      case pin::Check::Accepted: authorize(); break;
      case pin::Check::Incorrect: status = "Incorrect PIN. Try again."; break;
      case pin::Check::TryLater: status = "Too many tries. Wait one minute."; break;
      case pin::Check::Unavailable: status = "PIN storage is unavailable."; break;
    }
  }
  digits.fill(0);
  digitCount = 0;
}

void ParentSetupActivity::pressKey(int key) {
  if (key == 11) {
    submitPin();
  } else if (key == 9) {
    if (digitCount) digits[--digitCount] = 0;
    status.clear();
  } else if (digitCount < pin::length) {
    digits[digitCount++] = key == 10 ? '0' : static_cast<char>('1' + key);
    status.clear();
  }
  requestUpdate();
}

void ParentSetupActivity::saveDictionary(const char* option) {
  const auto original = std::string(SETTINGS.dictionaryName);
  const auto oldAuto = SETTINGS.dictionaryAuto;
  std::snprintf(SETTINGS.dictionaryName, sizeof(SETTINGS.dictionaryName), "%s", option);
  SETTINGS.dictionaryAuto = false;
  if (!SETTINGS.saveToFile()) {
    std::snprintf(SETTINGS.dictionaryName, sizeof(SETTINGS.dictionaryName), "%s", original.c_str());
    SETTINGS.dictionaryAuto = oldAuto;
    status = "Could not save the dictionary setting.";
  } else {
    status.clear();
  }
}

void ParentSetupActivity::pickDictionary() {
  std::vector<DictionaryEntry> dictionaries;
  DictionaryRegistry::discover(dictionaries);
  std::vector<std::string> names = {"None"};
  std::vector<std::string> folders = {""};
  for (const auto& item : dictionaries) {
    if (item.name.size() >= sizeof(SETTINGS.dictionaryName) || folders.size() >= 128 ||
        std::find(folders.begin(), folders.end(), item.name) != folders.end()) continue;
    folders.push_back(item.name);
    names.push_back(item.name);
  }
  if (folders.size() == 1) {
    const char* choices[] = {"Done"};
    optionPopup.showMessage("Definition dictionary",
        "Add a StarDict folder with an .idx file and a .dict or .dict.dz file under /sd/dicts.",
        choices, 1, 0, [](int) {});
  } else {
    const auto at = std::find(folders.begin(), folders.end(), SETTINGS.dictionaryName);
    const int selected = at == folders.end() ? -1 : static_cast<int>(at - folders.begin());
    optionPopup.show("Definition dictionary", "Used when you choose Define in a book", names, selected,
                          [this, folders = std::move(folders)](int index) {
      if (index >= 0 && index < static_cast<int>(folders.size())) saveDictionary(folders[index].c_str());
    });
  }
  optionPopup.useBottomSheet();
  requestUpdate();
}

int ParentSetupActivity::rowCount() const {
  switch (view) {
    case View::Setup: return std::size(setupRows);
    case View::Reading: return std::size(readingRows);
    case View::Goals: return std::size(goals) + 2;
    case View::QuietHours: return 4;
    case View::Maintenance: return std::size(maintenanceRows);
    default: return 0;
  }
}

void ParentSetupActivity::pickGoalRule() {
  const auto& cfg = config::StudyGate::instance().config();
  std::array<const char*, config::goalRules.size()> labels{};
  for (size_t i = 0; i < labels.size(); ++i) labels[i] = config::goalRules[i].label;
  optionPopup.show("Goal rule", labels.data(), labels.size(), cfg.goalRuleIndex, [this](int index) {
    if (index < 0 || index >= static_cast<int>(config::goalRules.size())) return;
    status = config::saveParentSetting(goalsGroup, "goal_rule", std::string_view(config::goalRules[index].key))
                 ? "Saved." : "Could not save parent.json.";
  });
  optionPopup.useBottomSheet();
}

void ParentSetupActivity::editGoal(int index) {
  const auto& goal = goals[index];
  const auto& cfg = config::StudyGate::instance().config();
  const int minimum = index == std::size(goals) - 1 ? 0 : 1;
  startActivityForResult(std::make_unique<KeyboardEntryActivity>(
      renderer, mappedInput, goal.label, std::to_string(cfg.*goal.member), 4),
      [this, index, minimum](const ActivityResult& result) {
        const auto* input = std::get_if<KeyboardResult>(&result.data);
        if (result.isCancelled || !input) return;
        const auto& edit = goals[index];
        const char* end = input->text.data() + input->text.size();
        int number = 0;
        const auto [next, error] = std::from_chars(input->text.data(), end, number);
        if (error != std::errc{} || next != end || number < minimum || number > edit.max) {
          status = "Enter " + std::to_string(minimum) + " to " + std::to_string(edit.max) + ".";
        } else {
          status = config::saveParentSetting(goalsGroup, edit.subgroup, edit.field, number)
                       ? "Saved." : "Could not save parent.json.";
        }
      });
}

void ParentSetupActivity::editQuietTime(bool end) {
  const auto& cfg = config::StudyGate::instance().config();
  startActivityForResult(std::make_unique<KeyboardEntryActivity>(
      renderer, mappedInput, "Time (HH:MM)", hhmm(end ? cfg.quietEndMin : cfg.quietStartMin), 5),
      [this, end](const ActivityResult& result) {
        const auto* input = std::get_if<KeyboardResult>(&result.data);
        if (result.isCancelled || !input) return;
        if (!isTime(input->text)) {
          status = "Enter a time such as 21:00.";
        } else {
          status = config::saveParentSetting(quietGroup, end ? "end_24h" : "start_24h",
                                             std::string_view(input->text))
                       ? "Saved." : "Could not save parent.json.";
        }
      });
}

void ParentSetupActivity::activateRow(int index) {
  status.clear();
  const auto& cfg = config::StudyGate::instance().config();
  switch (view) {
    case View::Setup:
      switch (index) {
        case 0: show(View::Reading); break;
        case 1: show(View::Goals); break;
        case 2: show(View::QuietHours); break;
        case 3:
          startActivityForResult(std::make_unique<WifiSelectionActivity>(
              renderer, mappedInput, false, WifiSelectionPurpose::Manage), nullptr);
          break;
        case 4: startActivityForResult(std::make_unique<ClockSettingsActivity>(renderer, mappedInput), nullptr); break;
        case 5:
          if (auto settings = FlashSettingsActivity::create(renderer, mappedInput))
            startActivityForResult(std::move(settings), nullptr);
          break;
        case 6: show(View::Maintenance); break;
        case 7:
          changingPin = true;
          show(View::Create);
          break;
      }
      break;
    case View::Reading:
      if (index == 0) pickDictionary();
      if (index == 1) startActivityForResult(std::make_unique<FontManagementActivity>(renderer, mappedInput), nullptr);
      break;
    case View::Maintenance:
      if (index == 0) startActivityForResult(std::make_unique<AboutActivity>(renderer, mappedInput), nullptr);
      break;
    case View::Goals:
      if (index == 0) {
        status = config::saveParentSetting(goalsGroup, "enabled", !cfg.gateEnabled)
                     ? "Saved." : "Could not save parent.json.";
      } else if (index == 1) {
        pickGoalRule();
      } else {
        editGoal(index - 2);
      }
      break;
    case View::QuietHours:
      if (index == 0 || index == 3) {
        const bool saved = index == 0 ? config::saveParentSetting(quietGroup, "enabled", !cfg.quietHoursEnabled)
                                      : config::saveParentSetting(quietGroup, "lock_games_shelf", !cfg.quietLockGames);
        status = saved ? "Saved." : "Could not save parent.json.";
      } else {
        editQuietTime(index == 2);
      }
      break;
    default: break;
  }
  requestUpdate();
}

bool ParentSetupActivity::showsBack() const {
  return confirmOnly || view == View::Confirm || view == View::Reading || view == View::Goals ||
         view == View::QuietHours || view == View::Maintenance || (view == View::Create && changingPin);
}

void ParentSetupActivity::loop() {
  if (!surfaceRevealed()) return;
  RenderLock lock(*this);
  if (optionPopup.isActive()) {
    optionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
    return;
  }
  const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
  int x = 0, y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y);
  if (tapped && paper::homeBox(width).contains(x, y)) {
    activityManager.goHome();
    return;
  }
  if (mappedInput.wasReleased(Button::Back) || (tapped && showsBack() && paper::backBox().contains(x, y))) {
    if (view == View::Confirm) {
      show(View::Create);
    } else if (view == View::Reading || view == View::Goals || view == View::QuietHours ||
               view == View::Maintenance || (view == View::Create && changingPin)) {
      changingPin = false;
      show(View::Setup);
    } else {
      finish();
    }
    return;
  }
  const int count = keypad() ? 12 : rowCount();
  if (!count) return;
  const bool up = mappedInput.wasReleased(Button::Up), down = mappedInput.wasReleased(Button::Down);
  if (up || down) {
    buttonFocus = true;
    selected = (selected + count + (down ? 1 : -1)) % count;
    requestUpdate();
    return;
  }
  if (tapped) {
    for (int i = 0; i < count; ++i) {
      if (!(keypad() ? keyBox(width, height, i) : row(width, height, i, count)).contains(x, y)) continue;
      buttonFocus = false;
      if (keypad()) pressKey(i);
      else activateRow(i);
      return;
    }
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    if (keypad()) pressKey(selected);
    else activateRow(selected);
  }
}

void ParentSetupActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
  const char* title = "Parent Setup";
  if (view == View::Reading) title = "Reading";
  if (view == View::Goals) title = "Study-to-Play";
  if (view == View::QuietHours) title = "Quiet Hours";
  if (view == View::Maintenance) title = "Maintenance";
  paper::header(renderer, title, showsBack() ? "‹ Back" : nullptr);

  if (keypad()) {
    const char* prompt = view == View::Create ? "Choose a six-digit PIN"
                       : view == View::Confirm ? "Enter the new PIN again"
                                               : "Enter your parent PIN";
    renderer.drawCenteredText(paper::labelFont, paper::headerBottom + 10, prompt, true, EpdFontFamily::BOLD);
    for (int i = 0; i < pin::length; ++i) {
      const int x = width / 2 - 82 + i * 30;
      if (i < digitCount) renderer.fillRoundedRect(x, paper::headerBottom + 55, 14, 14, 7, Color::Black);
      else renderer.drawRoundedRect(x, paper::headerBottom + 55, 14, 14, 2, 7, true);
    }
    constexpr const char* labels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "Delete", "0", "OK"};
    for (int i = 0; i < 12; ++i) paper::button(renderer, keyBox(width, height, i), labels[i], buttonFocus && i == selected);
  } else if (view == View::Unavailable) {
    renderer.drawCenteredText(paper::labelFont, paper::headerBottom + 40, "PIN storage is unavailable.");
  } else {
    const auto& cfg = config::StudyGate::instance().config();
    const int count = rowCount();
    std::array<std::string, 8> labels;
    const auto toggle = [](const char* label, bool on) { return std::string(label) + (on ? "  ·  On" : "  ·  Off"); };
    if (view == View::Setup) std::copy_n(setupRows, count, labels.begin());
    if (view == View::Reading) {
      std::copy_n(readingRows, count, labels.begin());
      labels[0] += SETTINGS.dictionaryName[0] ? std::string("  ·  ") + SETTINGS.dictionaryName : "  ·  None";
    }
    if (view == View::Maintenance) std::copy_n(maintenanceRows, count, labels.begin());
    if (view == View::Goals) {
      labels[0] = toggle("Study-to-Play", cfg.gateEnabled);
      labels[1] = std::string("Goal rule  ·  ") + cfg.goalRule().label;
      for (size_t i = 0; i < std::size(goals); ++i)
        labels[i + 2] = std::string(goals[i].label) + "  ·  " + std::to_string(cfg.*goals[i].member);
    }
    if (view == View::QuietHours) {
      labels[0] = toggle("Quiet hours", cfg.quietHoursEnabled);
      labels[1] = "Starts  ·  " + hhmm(cfg.quietStartMin);
      labels[2] = "Ends  ·  " + hhmm(cfg.quietEndMin);
      labels[3] = toggle("Lock games", cfg.quietLockGames);
    }
    for (int i = 0; i < count; ++i)
      paper::button(renderer, row(width, height, i, count), labels[i].c_str(), buttonFocus && i == selected);
  }
  if (!status.empty()) {
    const auto label = renderer.truncatedText(paper::labelFont, status.c_str(), width - 2 * paper::contentInset);
    renderer.drawCenteredText(paper::labelFont, height - 53, label.c_str());
  }
  if (!optionPopup.processRender(renderer, mappedInput)) renderer.displayBuffer();
}
