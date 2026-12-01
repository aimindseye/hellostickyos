// Ported from Sticky Bunny — Book of Answers (https://github.com/limengdu/reTerminal_Sticky_Bunny)
// Copyright (c) 2026 limengdu — MIT License
#include "book_of_answers_answers.h"
#include "book_of_answers_state.h"

#include "BookOfAnswersActivity.h"

#include <Arduino.h>
#include <HalTiltSensor.h>
#include <esp_random.h>

#include <cstdio>
#include <cstring>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"

namespace {
constexpr int kW = 480;
constexpr int kH = 800;

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}
}  // namespace

BookOfAnswersActivity::BookOfAnswersActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("BookOfAnswers", renderer, mappedInput) {}

BookOfAnswersActivity::~BookOfAnswersActivity() = default;

std::unique_ptr<Activity> BookOfAnswersActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) BookOfAnswersActivity(renderer, mappedInput));
}

void BookOfAnswersActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  state_ = {};
  fullRefresh_ = true;
  requestUpdate();
}

void BookOfAnswersActivity::onExit() {
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void BookOfAnswersActivity::reveal() {
  book_of_answers_state_handle_action(state_, BookOfAnswersAction::ShakeStarted);
  book_of_answers_state_handle_action(state_, BookOfAnswersAction::ShakeStopped);
  if (state_.mode == BookOfAnswersMode::Message) {
    msgIdx_ = book_of_answers_choose_index(esp_random(), msgIdx_, book_message_answer_count());
  } else {
    cryIdx_ = book_of_answers_choose_index(esp_random(), cryIdx_, book_crystal_answer_count());
  }
  animDeadlineMs_ = millis() + 450;
  haptic_feedback::touchAction();
  requestUpdate();
}

bool BookOfAnswersActivity::wrapLines(const char* text, int fontId, int maxW, char lines[][64], int maxLines,
                                      int& outCount) const {
  outCount = 0;
  if (!text || !text[0]) return false;
  char line[64] = {};
  const char* p = text;
  while (*p && outCount < maxLines) {
    while (*p == ' ') ++p;
    if (!*p) break;
    const char* end = p;
    while (*end && *end != ' ') ++end;
    char word[48];
    const size_t wl = std::min<size_t>(sizeof(word) - 1, static_cast<size_t>(end - p));
    std::memcpy(word, p, wl);
    word[wl] = 0;

    char cand[64];
    if (line[0]) {
      std::snprintf(cand, sizeof(cand), "%s %s", line, word);
    } else {
      std::snprintf(cand, sizeof(cand), "%s", word);
    }
    if (renderer.getTextWidth(fontId, cand) <= maxW) {
      std::snprintf(line, sizeof(line), "%s", cand);
    } else {
      if (line[0]) {
        std::snprintf(lines[outCount++], 64, "%s", line);
      }
      std::snprintf(line, sizeof(line), "%s", word);
    }
    p = end;
  }
  if (line[0] && outCount < maxLines) {
    std::snprintf(lines[outCount++], 64, "%s", line);
  }
  return outCount > 0;
}

void BookOfAnswersActivity::loop() {
  if (state_.page == BookOfAnswersPage::Thinking || state_.page == BookOfAnswersPage::Revealing) {
    if (static_cast<int32_t>(millis() - animDeadlineMs_) >= 0) {
      book_of_answers_state_advance(state_);
      if (state_.page == BookOfAnswersPage::Thinking || state_.page == BookOfAnswersPage::Revealing) {
        animDeadlineMs_ = millis() + 350;
      } else {
        haptic_feedback::touchAction();
      }
      requestUpdate();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (state_.page == BookOfAnswersPage::Home) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
        mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      book_of_answers_state_handle_action(state_, state_.mode == BookOfAnswersMode::Message
                                                      ? BookOfAnswersAction::SelectCrystal
                                                      : BookOfAnswersAction::SelectMessage);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      reveal();
      return;
    }
    if (halTiltSensor.isAvailable()) {
      halTiltSensor.update(1, 0, false);
      if (halTiltSensor.wasTiltedForward()) {
        reveal();
        return;
      }
    }
  } else if (state_.page == BookOfAnswersPage::MessageResult || state_.page == BookOfAnswersPage::CrystalResult) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      book_of_answers_state_handle_action(state_, BookOfAnswersAction::AskAgain);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (state_.page == BookOfAnswersPage::Home) {
    if (inRect(tx, ty, 36, 128, 198, 58)) {
      book_of_answers_state_handle_action(state_, BookOfAnswersAction::SelectMessage);
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 246, 128, 198, 58)) {
      book_of_answers_state_handle_action(state_, BookOfAnswersAction::SelectCrystal);
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 36, 560, 408, 92) || inRect(tx, ty, 36, 220, 408, 320)) {
      reveal();
    }
  } else {
    if (inRect(tx, ty, 36, 650, 408, 82)) {
      book_of_answers_state_handle_action(state_, BookOfAnswersAction::AskAgain);
      haptic_feedback::touchAction();
      requestUpdate();
    }
  }
}

void BookOfAnswersActivity::render(RenderLock&&) {
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "BOOK OF ANSWERS", false);

  if (state_.page == BookOfAnswersPage::Home) {
    const bool msgMode = (state_.mode == BookOfAnswersMode::Message);
    renderer.drawRoundedRect(36, 128, 198, 58, msgMode ? 3 : 1, 10, true);
    renderer.drawRoundedRect(246, 128, 198, 58, !msgMode ? 3 : 1, 10, true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 36 + (198 - renderer.getTextWidth(toybox::kButtonFontId, "MESSAGE")) / 2,
                             128, 58, "MESSAGE", true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 246 + (198 - renderer.getTextWidth(toybox::kButtonFontId, "CRYSTAL")) / 2,
                             128, 58, "CRYSTAL", true);

    // Ornate card frame
    renderer.drawRoundedRect(36, 220, 408, 310, 2, 16, true);
    renderer.drawRoundedRect(46, 230, 388, 290, 1, 12, true);
    const char* l1 = "Hold a question in mind.";
    const char* l2 = msgMode ? "Open the Book for an answer." : "Ask the Crystal: Yes or No.";
    renderer.drawText(toybox::kSerifTitleFontId, (kW - renderer.getTextWidth(toybox::kSerifTitleFontId, l1)) / 2, 325, l1, true);
    renderer.drawText(toybox::kUiFontId, (kW - renderer.getTextWidth(toybox::kUiFontId, l2)) / 2, 378, l2, true);
    const char* hint = "Tap button below or tilt Sticky";
    renderer.drawText(toybox::kTileFontId, (kW - renderer.getTextWidth(toybox::kTileFontId, hint)) / 2, 430, hint, true);

    renderer.fillRoundedRect(36, 560, 408, 86, 12, Black);
    const char* cta = "REVEAL ANSWER";
    toybox::drawCapsCentered(renderer, toybox::kDisplayFontId, (kW - renderer.getTextWidth(toybox::kDisplayFontId, cta)) / 2,
                             560, 86, cta, false);
  } else if (state_.page == BookOfAnswersPage::Thinking || state_.page == BookOfAnswersPage::Revealing) {
    renderer.drawRoundedRect(36, 220, 408, 310, 2, 16, true);
    const char* txt = (state_.page == BookOfAnswersPage::Thinking) ? "Listening..." : "Turning page...";
    renderer.drawText(toybox::kSerifTitleFontId, (kW - renderer.getTextWidth(toybox::kSerifTitleFontId, txt)) / 2, 355, txt, true);
  } else {
    renderer.drawRoundedRect(28, 120, kW - 56, 480, 3, 18, true);
    renderer.drawRoundedRect(38, 130, kW - 76, 460, 1, 14, true);

    if (state_.page == BookOfAnswersPage::CrystalResult && cryIdx_ < book_crystal_answer_count()) {
      const char* ans = book_crystal_answer(cryIdx_);
      toybox::drawCapsCentered(renderer, toybox::kHugeFontId, (kW - renderer.getTextWidth(toybox::kHugeFontId, ans)) / 2,
                               130, 460, ans, true);
    } else if (msgIdx_ < book_message_answer_count()) {
      const char* ans = book_message_answer(msgIdx_).text;
      char lines[8][64];
      int n = 0;
      wrapLines(ans, toybox::kSerifTitleFontId, 340, lines, 8, n);
      const int lh = renderer.getLineHeight(toybox::kSerifTitleFontId) + 8;
      int y = 360 - (n * lh) / 2;
      for (int i = 0; i < n; ++i) {
        const int lw = renderer.getTextWidth(toybox::kSerifTitleFontId, lines[i]);
        renderer.drawText(toybox::kSerifTitleFontId, (kW - lw) / 2, y, lines[i], true);
        y += lh;
      }
    }

    renderer.drawRoundedRect(36, 650, 408, 82, 2, 12, true);
    const char* again = "ASK ANOTHER QUESTION";
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, (kW - renderer.getTextWidth(toybox::kButtonFontId, again)) / 2,
                             650, 82, again, true);
  }

  if (fullRefresh_) {
    fullRefresh_ = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
