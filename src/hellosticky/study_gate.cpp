#include "study_gate.h"
#include <bit>
#include <cstdio>
#include <ctime>
#include <algorithm>
#include <limits>
#include <string_view>
#include <ArduinoJson.h>

#ifdef ARDUINO
  #include <Preferences.h>
#endif

namespace hellosticky {

StudyGate& StudyGate::instance() {
  static StudyGate inst;
  return inst;
}

void StudyGate::begin() {
  loadFromNvs();
}

static int parseHHMM(const char* s, int fallback) {
  if (!s) return fallback;
  int hh = 0, mm = 0;
  char trailing = '\0';
  if (std::sscanf(s, "%d:%d%c", &hh, &mm, &trailing) == 2 && hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59)
    return hh * 60 + mm;
  return fallback;
}

bool StudyGate::loadParentConfig(const char* jsonText) {
  if (!jsonText) return false;
  JsonDocument doc;
  if (deserializeJson(doc, jsonText) || !doc.is<JsonObject>()) return false;
  cfg_ = ParentConfig{};
  cfg_.timezone = doc["network"]["timezone"] | "";
  cfg_.wifiAutoConnect = doc["network"]["wifi_auto_connect"] | false;
  cfg_.wifiSsid = doc["network"]["wifi_ssid"] | "";
  cfg_.wifiPassword = doc["network"]["wifi_password"] | "";
  cfg_.idleStandbyMinutes = std::clamp(doc["theme"]["idle_standby_minutes"] | 5, 1, 120);
  cfg_.voiceHoldMs = std::clamp(doc["voice_studio"]["ok_long_press_ms"] | 400, 250, 1500);
  cfg_.maxClipSeconds = std::clamp(doc["voice_studio"]["max_clip_seconds"] | 180, 1, 180);

  JsonObject stp = doc["study_to_play"];
  if (!stp.isNull()) {
    cfg_.gateEnabled = stp["enabled"] | cfg_.gateEnabled;
    cfg_.resetHourLocal = std::clamp(stp["reset_hour_local"] | cfg_.resetHourLocal, 0, 23);
    // The first three rules preserve the saved "any N goals" setting.
    cfg_.goalRuleIndex = std::clamp(stp["quests_required_to_unlock_games"] | 1, 1, 3) - 1;
    const std::string_view key = stp["goal_rule"] | "";
    const auto rule = std::find_if(goalRules.begin(), goalRules.end(), [key](const GoalRule& choice) {
      return key == choice.key;
    });
    if (rule != goalRules.end()) cfg_.goalRuleIndex = rule - goalRules.begin();

    JsonObject q = stp["quest_options"];
    if (!q.isNull()) {
      cfg_.reqReadingMinutes = std::max(1, q["reading_minutes"] | cfg_.reqReadingMinutes);
      cfg_.minPageTurnSeconds = std::clamp(q["min_page_turn_sec"] | 15, 1, 300);
      cfg_.maxPageTurnSeconds = std::clamp(q["max_page_turn_sec"] | 120, cfg_.minPageTurnSeconds, 300);
      cfg_.reqFlashcards = std::clamp(q["flashcards_reviewed"] | cfg_.reqFlashcards, 1, 999);
      cfg_.reqTutorAccuracyPct = std::clamp(q["tutor_lessons_min_accuracy_pct"] | cfg_.reqTutorAccuracyPct, 1, 100);
      cfg_.reqSpiralPassScore = std::clamp(q["spiral_review_pass_score"] | cfg_.reqSpiralPassScore, 1, 3);
    }
    JsonObject r = stp["rewards"];
    if (!r.isNull()) {
      cfg_.coinsDailyQuest = std::clamp(r["daily_quest_star_coins"] | cfg_.coinsDailyQuest, 0, 10000);
      cfg_.coinsSpiralReview = std::clamp(r["spiral_review_star_coins"] | cfg_.coinsSpiralReview, 0, 10000);
      cfg_.coinsTutorLesson = std::clamp(r["tutor_lesson_star_coins"] | cfg_.coinsTutorLesson, 0, 10000);
      cfg_.coinsGameWin = std::clamp(r["game_win_star_coins"] | cfg_.coinsGameWin, 0, 10000);
    }
  }
  JsonObject qh = doc["quiet_hours"];
  if (!qh.isNull()) {
    cfg_.quietHoursEnabled = qh["enabled"] | cfg_.quietHoursEnabled;
    cfg_.quietStartMin = parseHHMM(qh["start_24h"] | "21:00", cfg_.quietStartMin);
    cfg_.quietEndMin = parseHHMM(qh["end_24h"] | "07:00", cfg_.quietEndMin);
    cfg_.quietLockGames = qh["lock_games_shelf"] | cfg_.quietLockGames;
  }
  return true;
}

void StudyGate::syncDay(uint32_t currentDayKey) {
  if (currentDayKey != 0 && currentDayKey != prog_.dayKey) {
    prog_ = DailyProgress{};
    readingSeconds_ = 0;
    dailyBonusCoins_ = 0;
    prog_.dayKey = currentDayKey;
    saveToNvs();
  }
}

void StudyGate::syncLocalDay() {
  auto now = std::time(nullptr);
  if (now <= 1700000000) return;
  std::tm local{};
  if (!localtime_r(&now, &local)) return;
  if (local.tm_hour < cfg_.resetHourLocal) {
    --local.tm_mday;
    local.tm_hour = 12;
    local.tm_isdst = -1;
    std::mktime(&local);
  }
  syncDay(static_cast<uint32_t>((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday));
}

bool StudyGate::gamesAvailable() {
  syncLocalDay();
  return gameAccess() == GameAccess::Open;
}

GameAccess StudyGate::gameAccess() const {
  std::tm local{};
  const auto now = std::time(nullptr);
  if (cfg_.quietHoursEnabled && cfg_.quietLockGames) {
    if (now <= 1700000000 || !localtime_r(&now, &local)) return GameAccess::ClockNeeded;
    if (isQuietHours(local.tm_hour, local.tm_min)) return GameAccess::QuietHours;
  }
  if (cfg_.gateEnabled && !studyGoalsMet()) return GameAccess::StudyGoal;
  return GameAccess::Open;
}

const char* StudyGate::gamesLockMessage() const {
  switch (gameAccess()) {
    case GameAccess::ClockNeeded: return "Ask a parent to set the clock.";
    case GameAccess::QuietHours: return "Games are closed during quiet hours.";
    case GameAccess::StudyGoal: return "Finish today's study goal to play.";
    case GameAccess::Open: return "Games are open.";
  }
  return "";
}

void StudyGate::addActiveReadingSeconds(uint32_t seconds) {
  syncLocalDay();
  readingSeconds_ += seconds;
  if (readingSeconds_ < 60) return;
  prog_.readingMinutes += readingSeconds_ / 60;
  readingSeconds_ %= 60;
  checkAndAwardDailyBonus();
  saveToNvs();
}

std::optional<uint32_t> StudyGate::addFlashcardReviewed() {
  syncLocalDay();
  const auto previous = prog_;
  const auto previousCoins = starCoins_;
  const auto previousBonus = dailyBonusCoins_;
  prog_.flashcardsReviewed++;
  checkAndAwardDailyBonus();
  if (saveToNvs()) return prog_.dayKey;
  prog_ = previous;
  starCoins_ = previousCoins;
  dailyBonusCoins_ = previousBonus;
  return std::nullopt;
}

void StudyGate::undoFlashcardReviewed(uint32_t dayKey) {
  syncLocalDay();
  if (dayKey != prog_.dayKey || prog_.flashcardsReviewed <= 0) return;
  const auto previous = prog_;
  const auto previousCoins = starCoins_;
  const auto previousBonus = dailyBonusCoins_;
  const bool goalsWereMet = studyGoalsMet();
  --prog_.flashcardsReviewed;
  if (prog_.dailyBonusAwarded && goalsWereMet && !studyGoalsMet()) {
    starCoins_ -= std::min(starCoins_, dailyBonusCoins_);
    dailyBonusCoins_ = 0;
    prog_.dailyBonusAwarded = false;
  }
  if (saveToNvs()) return;
  prog_ = previous;
  starCoins_ = previousCoins;
  dailyBonusCoins_ = previousBonus;
}

bool StudyGate::recordTutorPass(int DailyProgress::* counter, int reward, uint64_t attempt) {
  if (attempt != 0 && lastTutorAttempt_ == attempt) return true;
  syncLocalDay();
  const auto previous = prog_;
  const auto previousCoins = starCoins_;
  const auto previousBonus = dailyBonusCoins_;
  const auto previousAttempt = lastTutorAttempt_;
  ++(prog_.*counter);
  starCoins_ += std::min<uint32_t>(reward, std::numeric_limits<uint32_t>::max() - starCoins_);
  checkAndAwardDailyBonus();
  lastTutorAttempt_ = attempt;
  if (saveToNvs()) return true;
  prog_ = previous;
  starCoins_ = previousCoins;
  dailyBonusCoins_ = previousBonus;
  lastTutorAttempt_ = previousAttempt;
  return false;
}

bool StudyGate::recordTutorLesson(int accuracyPct, uint64_t attempt) {
  return accuracyPct < cfg_.reqTutorAccuracyPct ||
         recordTutorPass(&DailyProgress::tutorLessonsPassed, cfg_.coinsTutorLesson, attempt);
}

bool StudyGate::recordSpiralReview(int scoreOutOf3, uint64_t attempt) {
  return scoreOutOf3 < cfg_.reqSpiralPassScore ||
         recordTutorPass(&DailyProgress::spiralReviewsPassed, cfg_.coinsSpiralReview, attempt);
}

void StudyGate::awardGameWinCoins() {
  if (!gamesAvailable()) return;
  starCoins_ += std::min<uint32_t>(cfg_.coinsGameWin, std::numeric_limits<uint32_t>::max() - starCoins_);
  saveToNvs();
}

int StudyGate::completedQuestCount() const {
  unsigned completed = 0;
  if (prog_.readingMinutes >= cfg_.reqReadingMinutes) completed |= GoalReading;
  if (prog_.flashcardsReviewed >= cfg_.reqFlashcards) completed |= GoalFlashcards;
  if (prog_.tutorLessonsPassed >= 1 || prog_.spiralReviewsPassed >= 1) completed |= GoalTutor;
  return std::popcount(completed & cfg_.goalRule().categories);
}

bool StudyGate::isQuietHours(int currentHour24, int currentMinute) const {
  if (!cfg_.quietHoursEnabled) return false;
  int now = currentHour24 * 60 + currentMinute;
  if (cfg_.quietStartMin > cfg_.quietEndMin) {
    // Overnight window (e.g., 21:00 -> 07:00)
    return (now >= cfg_.quietStartMin || now < cfg_.quietEndMin);
  }
  return (now >= cfg_.quietStartMin && now < cfg_.quietEndMin);
}

bool StudyGate::isGamesShelfUnlocked(int currentHour24, int currentMinute) const {
  return !(cfg_.quietLockGames && isQuietHours(currentHour24, currentMinute)) &&
         (!cfg_.gateEnabled || studyGoalsMet());
}

bool StudyGate::purchasedPetItem(unsigned item) const {
  return item < petShopItemCount && (petItems_[item / 8] & (1u << (item % 8)));
}

PetPurchase StudyGate::buyPetMeal(uint32_t price) {
  if (starCoins_ < price) return PetPurchase::InsufficientCoins;
  if (!price || petMeals_ == std::numeric_limits<uint32_t>::max()) return PetPurchase::Unavailable;
  starCoins_ -= price;
  ++petMeals_;
  if (saveToNvs()) return PetPurchase::Purchased;
  --petMeals_;
  starCoins_ += price;
  return PetPurchase::Unavailable;
}

PetPurchase StudyGate::buyPetItem(unsigned item, uint32_t price) {
  if (item >= petShopItemCount || !price) return PetPurchase::Unavailable;
  if (purchasedPetItem(item)) return PetPurchase::AlreadyOwned;
  if (starCoins_ < price) return PetPurchase::InsufficientCoins;
  auto& bucket = petItems_[item / 8];
  const auto mask = uint8_t(1u << (item % 8));
  starCoins_ -= price;
  bucket |= mask;
  if (saveToNvs()) return PetPurchase::Purchased;
  bucket &= ~mask;
  starCoins_ += price;
  return PetPurchase::Unavailable;
}

void StudyGate::checkAndAwardDailyBonus() {
  if (!prog_.dailyBonusAwarded && studyGoalsMet()) {
    prog_.dailyBonusAwarded = true;
    dailyBonusCoins_ = std::min<uint32_t>(cfg_.coinsDailyQuest, std::numeric_limits<uint32_t>::max() - starCoins_);
    starCoins_ += dailyBonusCoins_;
  }
}

#ifdef ARDUINO
namespace {
struct SavedProgress {
  uint64_t tutorAttempt;
  uint32_t day;
  uint32_t coins;
  uint32_t bonusCoins;
  uint32_t readingSeconds;
  int32_t minutes;
  int32_t cards;
  int32_t tutor;
  int32_t spiral;
  uint32_t bonus;
};
struct SavedWallet {
  SavedProgress progress;
  uint32_t meals;
  std::array<uint8_t, petShopItemCount / 8> items;
};
}
#endif

void StudyGate::loadFromNvs() {
#ifdef ARDUINO
  Preferences prefs;
  if (!prefs.begin("hellosticky", true)) return;
  SavedProgress saved{};
  SavedWallet wallet{};
  const bool hasWallet = prefs.getBytesLength("progress3") == sizeof(wallet) &&
                         prefs.getBytes("progress3", &wallet, sizeof(wallet)) == sizeof(wallet);
  if (hasWallet) {
    saved = wallet.progress;
    petMeals_ = wallet.meals;
    petItems_ = wallet.items;
  }
  if (hasWallet || (prefs.getBytesLength("progress2") == sizeof(saved) &&
                    prefs.getBytes("progress2", &saved, sizeof(saved)) == sizeof(saved))) {
    prog_ = {saved.day, saved.minutes, saved.cards, saved.tutor, saved.spiral, saved.bonus != 0};
    starCoins_ = saved.coins;
    dailyBonusCoins_ = saved.bonusCoins;
    readingSeconds_ = saved.readingSeconds;
    lastTutorAttempt_ = saved.tutorAttempt;
  } else {
    prog_.dayKey = prefs.getUInt("dayKey", 0);
    prog_.readingMinutes = prefs.getInt("readMin", 0);
    prog_.flashcardsReviewed = prefs.getInt("cards", 0);
    prog_.tutorLessonsPassed = prefs.getInt("tutor", 0);
    prog_.spiralReviewsPassed = prefs.getInt("spiral", 0);
    prog_.dailyBonusAwarded = prefs.getBool("bonus", false);
    starCoins_ = prefs.getUInt("coins", 0);
    dailyBonusCoins_ = prog_.dailyBonusAwarded ? cfg_.coinsDailyQuest : 0;
  }
  prefs.end();
#endif
}

bool StudyGate::saveToNvs() {
#ifdef ARDUINO
  Preferences prefs;
  if (!prefs.begin("hellosticky", false)) return false;
  const SavedWallet saved{{lastTutorAttempt_, prog_.dayKey, starCoins_, dailyBonusCoins_, readingSeconds_,
                           prog_.readingMinutes, prog_.flashcardsReviewed, prog_.tutorLessonsPassed,
                           prog_.spiralReviewsPassed, prog_.dailyBonusAwarded},
                          petMeals_, petItems_};
  const bool ok = prefs.putBytes("progress3", &saved, sizeof(saved)) == sizeof(saved);
  prefs.end();
  return ok;
#else
  return true;
#endif
}

}  // namespace hellosticky
