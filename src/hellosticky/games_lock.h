#pragma once

#include <GfxRenderer.h>
#include <HalDisplay.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "activities/Activity.h"
#include "hellosticky/stationery_shell.h"
#include "hellosticky/study_gate.h"

namespace hellosticky {

class QuestStatusActivity final : public Activity {
 public:
  QuestStatusActivity(GfxRenderer& renderer, MappedInputManager& input, bool fromGames = false,
                      bool hasPrevious = false)
      : Activity("QuestStatus", renderer, input), fromGames(fromGames), hasPrevious(hasPrevious) {}

  bool drawsOwnStationeryFrame() const override { return true; }

  void onEnter() override {
    Activity::onEnter();
    StudyGate::instance().syncLocalDay();
    requestUpdate();
  }

  void loop() override {
    if (!surfaceRevealed()) return;
    int x = 0, y = 0;
    const bool tap = mappedInput.wasScreenTapped(x, y);
    if (tap && stationery::homeBox(renderer.getScreenWidth()).contains(x, y)) {
      activityManager.goHome();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
               (hasPrevious && tap && stationery::backBox().contains(x, y))) {
      finish();
    }
  }

  void render(RenderLock&&) override {
    renderer.clearScreen();
    const int width = renderer.getScreenWidth();
    stationery::header(renderer, fromGames ? "Games Shelf" : "Today's Goal", hasPrevious ? "‹ Back" : nullptr);

    const auto& gate = StudyGate::instance();
    const auto& cfg = gate.config();
    const auto& progress = gate.progress();
    const auto& rule = cfg.goalRule();
    const bool tutorPassed = progress.tutorLessonsPassed > 0 || progress.spiralReviewsPassed > 0;
    char count[48], reading[48], cards[48], tutor[64], spiral[64];
    std::snprintf(count, sizeof(count), "%d goals done · %d needed", gate.completedQuestCount(), rule.required);
    std::snprintf(reading, sizeof(reading), "Read  ·  %d of %d minutes", progress.readingMinutes, cfg.reqReadingMinutes);
    std::snprintf(cards, sizeof(cards), "Study  ·  %d of %d cards", progress.flashcardsReviewed, cfg.reqFlashcards);
    std::snprintf(tutor, sizeof(tutor), "Tutor  ·  Pass a lesson with %d%%", cfg.reqTutorAccuracyPct);
    std::snprintf(spiral, sizeof(spiral), "OR Spiral Review  ·  %d of 3 correct", cfg.reqSpiralPassScore);
    const char* rows[] = {
        gate.gamesLockMessage(),
        cfg.gateEnabled ? count : "Study-to-Play is off",
        (rule.categories & GoalReading) ? reading : nullptr,
        (rule.categories & GoalFlashcards) ? cards : nullptr,
        (rule.categories & GoalTutor) ? (tutorPassed ? "Tutor or Spiral Review  ·  Complete" : tutor) : nullptr,
        (rule.categories & GoalTutor) && !tutorPassed ? spiral : nullptr,
    };
    const int gap = std::min(68, (renderer.getScreenHeight() - stationery::headerBottom - 56) / 6);
    int y = stationery::headerBottom + 22;
    for (const char* row : rows) {
      if (!row) continue;
      const auto label = renderer.truncatedText(stationery::labelFont, row,
                                               width - 2 * stationery::contentInset);
      renderer.drawCenteredText(stationery::labelFont, y, label.c_str());
      y += gap;
    }
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  const bool fromGames;
  const bool hasPrevious;
};

}  // namespace hellosticky
