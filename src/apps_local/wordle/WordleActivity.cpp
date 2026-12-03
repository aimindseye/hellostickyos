#include "WordleActivity.h"

#include "hellosticky/hk_game_ui.h"

#include <I18n.h>
#include <HalStorage.h>
#include <algorithm>
#include <Memory.h>
#include <esp_random.h>

#include <cstdio>
#include <cstring>

#include "hellosticky/sd_paths.h"
#include "hellosticky/study_gate.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "components/SideButtonNavigation.h"
std::unique_ptr<Activity> WordleActivity::create(GfxRenderer& renderer, MappedInputManager& input) {
  // One bounded activity workspace owns the board, two-slot save buffer and controls.
  auto activity = makeUniqueNoThrow<WordleActivity>(renderer, input);
  if (!activity) LOG_ERR("WORDLE", "OOM: activity");
  return activity;
}
void WordleActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  saveFailed = !store.load(state);
  HalFile file;
  if (Storage.openFileForRead("WORDLE", hellosticky::sd::vocabulary(), file) && file.size() <= 32768) {
    std::string line;
    bool overlong = false;
    auto addWord = [&] {
      if (!overlong && line.size() == 5 &&
          std::all_of(line.begin(), line.end(), [](char c) { return c >= 'A' && c <= 'Z'; })) {
        vocabulary.push_back(line);
      }
      line.clear();
      overlong = false;
    };
    char block[256];
    for (int n = file.read(block, sizeof(block)); n > 0; n = file.read(block, sizeof(block))) {
      for (int i = 0; i < n; ++i) {
        char c = block[i];
        if (c == '\r') continue;
        if (c == '\n') {
          addWord();
          continue;
        }
        if (line.size() == 5) overlong = true;
        else line.push_back((c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c);
      }
    }
    addWord();
    std::sort(vocabulary.begin(), vocabulary.end());
    vocabulary.erase(std::unique(vocabulary.begin(), vocabulary.end()), vocabulary.end());
  }
  // A saved game from the fork may contain a built-in answer. Only resume
  // games whose answers still occur in the active SD vocabulary.
  if (state.active && (state.game.letters() != 5 ||
                       !std::binary_search(vocabulary.begin(), vocabulary.end(), state.game.answer()))) {
    state.active = false;
  }
  state.letters = 5;
  state.language = state.gameLanguage = 0;
  if (state.seed == 1 && !state.active && !state.record.played) state.seed = esp_random();
  lastSave = millis();
  requestUpdate();
}
void WordleActivity::save() {
  if (!dirty) return;
  saveFailed = !store.save(state);
  if (!saveFailed) dirty = false;
  lastSave = millis();
}
void WordleActivity::prepareForSleep() { save(); }
void WordleActivity::onExit() {
  save();
  Activity::onExit();
}
void WordleActivity::play() {
  if (vocabulary.empty()) {
    message = "Add five-letter words to /sd/dicts/grade6_vocab.txt";
    requestUpdate();
    return;
  }
  if (!state.active || state.game.over()) {
    const auto index = esp_random() % vocabulary.size();
    state.game.start(0, vocabulary[index].c_str());
    state.active = true;
    state.recorded = false;
    dirty = true;
    save();
  }
  view = View::Game;
  message = nullptr;
  ready = false;
  requestUpdate();
}
void WordleActivity::submit() {
  const auto result = state.game.submit(
      [](void* context, const char* word) {
        auto& activity = *static_cast<WordleActivity*>(context);
        const auto& game = activity.state.game;
        return std::binary_search(activity.vocabulary.begin(), activity.vocabulary.end(), word) ||
               localwordle::contains(game.letters(), word, activity.state.gameLanguage) ||
               !std::memcmp(word, game.answer(), game.letters());
      },
      this);
  message = nullptr;
  switch (result) {
    case wordle::Game::Submit::Short:
      message = tr(STR_WORDLE_SHORT);
      return;
    case wordle::Game::Submit::NotAWord:
      message = tr(STR_WORDLE_UNKNOWN);
      return;
    case wordle::Game::Submit::Over:
      return;
    case wordle::Game::Submit::Won:
      hellosticky::StudyGate::instance().awardGameWinCoins();
      [[fallthrough]];
    case wordle::Game::Submit::Lost:
      localwordle::record(state);
      break;
    case wordle::Game::Submit::Scored:
      break;
  }
  dirty = true;
  save();
}
bool WordleActivity::drawsOwnStationeryFrame() const { return BoardConfig::isSticky(); }

void WordleActivity::loop() {
  RenderLock lock(*this);
  if (surfaceRevealed() && hellosticky::gameui::homeTapped(renderer, mappedInput)) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    save();
    if (view == View::Menu) {
      shelf::leave(renderer, mappedInput);
      return;
    }
    view = View::Menu;
      ready = false;
    requestUpdate();
    return;
  }
  int x = 0, y = 0;
  if (ready && sidebuttons::poll(interactions, mappedInput, x, y,
                                 view != View::Game && view != View::HowTo)) {
    freeink::ui::InputSnapshot tap;
    tap.touchReleased = true;
    tap.touchX = x;
    tap.touchY = y;
    const auto event = sidebuttons::route(interactions, tap, mappedInput, *this,
                                          view != View::Game && view != View::HowTo);
    if (event.action == wordleui::ActionKeyboard && view == View::Game) {
      const auto key = wordleui::keyAt(keys, x, y);
      if (key != wordleui::kEnter) message = nullptr;
      if (key == wordleui::kEnter)
        submit();
      else if (key == wordleui::kErase)
        dirty |= state.game.erase();
      else if (key >= 'A' && key <= '[')
        dirty |= state.game.type(key);
    } else if (event.action == wordleui::ActionMenu) {
      if (event.value == 0) {
        play();
        return;
      }
      if (event.value == 1) view = View::HowTo;
      if (event.value == 2) {
        message = "Grade 6 vocabulary uses five-letter words.";
      }
      ready = false;
    } else if (event.action == wordleui::ActionNext) {
      play();
      return;
    } else if (event.action == wordleui::ActionArchive) {
      view = View::Menu;
      ready = false;
    }
    if (event.action) requestUpdate();
  }
  if (dirty && millis() - lastSave >= 2000) save();
}
void WordleActivity::render(RenderLock&&) {
  renderer.clearScreen();
  auto target = toybox::makeTarget(renderer);
  pixelui::bindFonts(target, renderer, false);
  const freeink::ui::InputSnapshot noInput{};
  toybox::Frame frame(target, target.deviceContext(), noInput, interactions, nullptr, toybox::headerStatus(renderer));
  toybox::Screen screen(frame);
  switch (view) {
    case View::Menu: {
      wordleui::MenuModel model;
      model.record = &state.record;
      model.letters = state.letters;
      model.language = state.language;
      model.resume = state.gameLanguage == state.language && state.active && !state.game.over() &&
                     state.game.letters() == state.letters;
      model.state = message ? message : saveFailed ? tr(STR_WORDLE_SAVE_FAILED) : "";
      wordleui::buildMenu(screen, model, work);
      break;
    }
    case View::Game: {
      char label[20];
      std::snprintf(label, sizeof(label), tr(STR_WORDLE_LETTERS), state.game.letters());
      keys = wordleui::buildGame(screen, {&state.game, label, message, true, state.gameLanguage}, work);
      break;
    }
    case View::HowTo:
      wordleui::buildHowTo(screen, false);
      break;
  }
  toybox::reportOverflow(interactions, "Wordle", &renderer);
  if (BoardConfig::isSticky()) hellosticky::gameui::drawCompactGameHeader(renderer, "Wordle");
  ready = true;
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
