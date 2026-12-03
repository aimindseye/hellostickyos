#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace hellosticky {

enum GoalCategory : uint8_t { GoalReading = 1, GoalFlashcards = 2, GoalTutor = 4 };
inline constexpr uint8_t allGoalCategories = GoalReading | GoalFlashcards | GoalTutor;

struct GoalRule {
  const char* key;
  const char* label;
  uint8_t categories;
  uint8_t required;
};

inline constexpr std::array<GoalRule, 9> goalRules{{
    {"any_one", "Any 1 goal (default)", allGoalCategories, 1},
    {"any_two", "Any 2 goals", allGoalCategories, 2},
    {"all_three", "All 3 goals", allGoalCategories, 3},
    {"reading", "Reading", GoalReading, 1},
    {"flashcards", "Flashcards", GoalFlashcards, 1},
    {"tutor", "Tutor or Spiral Review", GoalTutor, 1},
    {"reading_flashcards", "Reading + Flashcards", GoalReading | GoalFlashcards, 2},
    {"reading_tutor", "Reading + Tutor", GoalReading | GoalTutor, 2},
    {"flashcards_tutor", "Flashcards + Tutor", GoalFlashcards | GoalTutor, 2},
}};

struct ParentConfig {
  bool gateEnabled = true;
  int resetHourLocal = 4;
  uint8_t goalRuleIndex = 0;
  int reqReadingMinutes = 15;
  int minPageTurnSeconds = 15;
  int maxPageTurnSeconds = 120;
  int idleStandbyMinutes = 5;
  int voiceHoldMs = 400;
  int maxClipSeconds = 180;
  std::string timezone;
  bool wifiAutoConnect = false;
  std::string wifiSsid;
  std::string wifiPassword;
  int reqFlashcards = 20;
  int reqTutorAccuracyPct = 80;
  int reqSpiralPassScore = 2;

  int coinsDailyQuest = 25;
  int coinsSpiralReview = 15;
  int coinsTutorLesson = 20;
  int coinsGameWin = 5;

  bool quietHoursEnabled = true;
  int quietStartMin = 21 * 60;  // 21:00
  int quietEndMin = 7 * 60;     // 07:00
  bool quietLockGames = true;

  const GoalRule& goalRule() const { return goalRules[goalRuleIndex]; }
};

struct DailyProgress {
  uint32_t dayKey = 0;  // YYYYMMDD (shifted by resetHourLocal)
  int readingMinutes = 0;
  int flashcardsReviewed = 0;
  int tutorLessonsPassed = 0;
  int spiralReviewsPassed = 0;
  bool dailyBonusAwarded = false;
};

enum class GameAccess { Open, StudyGoal, QuietHours, ClockNeeded };
enum class PetPurchase { Purchased, AlreadyOwned, InsufficientCoins, Unavailable };
inline constexpr unsigned petShopItemCount = 240;

class StudyGate {
 public:
  static StudyGate& instance();

  void begin();
  bool loadParentConfig(const char* jsonText);  // Pass contents of /sd/config/parent.json
  void syncDay(uint32_t currentDayKey);
  void syncLocalDay();
  bool gamesAvailable();
  GameAccess gameAccess() const;
  const char* gamesLockMessage() const;

  // Progress hooks (call from Reader, FSRS Study, Tutor, and Games)
  void addActiveReadingSeconds(uint32_t seconds);
  std::optional<uint32_t> addFlashcardReviewed();
  void undoFlashcardReviewed(uint32_t dayKey);
  bool recordTutorLesson(int accuracyPct, uint64_t attempt);
  bool recordSpiralReview(int scoreOutOf3, uint64_t attempt);
  void awardGameWinCoins();

  // Gatekeeper & economy queries
  int completedQuestCount() const;
  bool isQuietHours(int currentHour24, int currentMinute) const;
  bool isGamesShelfUnlocked(int currentHour24, int currentMinute) const;
  uint32_t starCoins() const { return starCoins_; }
  uint32_t purchasedPetMeals() const { return petMeals_; }
  bool purchasedPetItem(unsigned item) const;
  PetPurchase buyPetMeal(uint32_t price);
  PetPurchase buyPetItem(unsigned item, uint32_t price);

  const ParentConfig& config() const { return cfg_; }
  const DailyProgress& progress() const { return prog_; }

 private:
  StudyGate() = default;
  void loadFromNvs();
  bool saveToNvs();
  bool recordTutorPass(int DailyProgress::* counter, int reward, uint64_t attempt);
  bool studyGoalsMet() const { return completedQuestCount() >= cfg_.goalRule().required; }
  void checkAndAwardDailyBonus();

  ParentConfig cfg_;
  DailyProgress prog_;
  uint32_t starCoins_ = 0;
  uint32_t readingSeconds_ = 0;
  uint32_t dailyBonusCoins_ = 0;
  uint64_t lastTutorAttempt_ = 0;
  uint32_t petMeals_ = 0;
  std::array<uint8_t, petShopItemCount / 8> petItems_{};
};

}  // namespace hellosticky
