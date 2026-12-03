#pragma once

#include <ArduinoJson.h>

#include <string>
#include <utility>
#include <vector>

namespace hellosticky {

struct TutorQuestion {
  std::string prompt;
  std::vector<std::string> choices;
  int correctIndex = -1;
  std::string explanation;
};

enum class TutorKind { Lesson, Spiral, Practice };

struct TutorLesson {
  std::string title;
  std::string subject;
  std::string screen1;
  std::string screen2;
  std::vector<TutorQuestion> questions;
  TutorKind kind = TutorKind::Lesson;
};

inline std::string tutorText(JsonObjectConst object, const char* key, const char* alternate = nullptr) {
  const char* value = object[key].as<const char*>();
  if ((!value || !*value) && alternate) value = object[alternate].as<const char*>();
  return value ? value : "";
}

inline std::vector<TutorQuestion> tutorQuestions(JsonObjectConst object) {
  auto items = object["questions"].as<JsonArrayConst>();
  if (items.isNull()) items = object["quiz"].as<JsonArrayConst>();
  if (items.size() > 40) return {};
  std::vector<TutorQuestion> questions;
  for (JsonObjectConst item : items) {
    TutorQuestion q;
    q.prompt = tutorText(item, "q", "prompt");
    if (q.prompt.empty()) q.prompt = tutorText(item, "question");
    q.explanation = tutorText(item, "explain", "explanation");
    q.correctIndex = item["answerIndex"] | -1;
    if (q.correctIndex < 0) q.correctIndex = item["correctIndex"] | -1;
    if (q.correctIndex < 0) q.correctIndex = item["answer"] | -1;
    auto choices = item["choices"].as<JsonArrayConst>();
    if (choices.isNull()) choices = item["options"].as<JsonArrayConst>();
    if (choices.size() < 2 || choices.size() > 4) return {};
    for (JsonVariantConst value : choices) {
      auto choice = value.as<std::string>();
      if (choice.empty()) return {};
      q.choices.push_back(std::move(choice));
    }
    if (q.prompt.empty() || q.correctIndex < 0 || static_cast<size_t>(q.correctIndex) >= q.choices.size()) return {};
    questions.push_back(std::move(q));
  }
  return questions;
}

inline void addTutorEntry(JsonObjectConst item, TutorKind kind, const char* subject,
                          std::vector<TutorLesson>& entries) {
  if (entries.size() >= 64) return;
  TutorLesson lesson;
  lesson.title = tutorText(item, "title", "name");
  lesson.subject = item["subject"] | subject;
  lesson.kind = kind;
  if (lesson.title.empty()) return;
  if (kind == TutorKind::Lesson) {
    const auto screens = item["screens"].as<JsonArrayConst>();
    if (screens.size() == 2) {
      auto page = [](JsonObjectConst screen) {
        const auto title = tutorText(screen, "title");
        const auto body = tutorText(screen, "body");
        return title.empty() || body.empty() ? body : title + "\n\n" + body;
      };
      lesson.screen1 = page(screens[0].as<JsonObjectConst>());
      lesson.screen2 = page(screens[1].as<JsonObjectConst>());
    } else {
      lesson.screen1 = tutorText(item, "screen1", "lesson1");
      lesson.screen2 = tutorText(item, "screen2", "lesson2");
    }
    if (lesson.screen1.empty() || lesson.screen2.empty()) return;
  }
  lesson.questions = tutorQuestions(item);
  if (lesson.questions.empty() || (kind == TutorKind::Lesson && lesson.questions.size() != 5) ||
      (kind == TutorKind::Spiral && lesson.questions.size() != 3)) return;
  entries.push_back(std::move(lesson));
}

inline void parseTutorContent(JsonVariantConst document, const char* subject, std::vector<TutorLesson>& entries) {
  auto list = document.as<JsonArrayConst>();
  if (list.isNull()) list = document["lessons"].as<JsonArrayConst>();
  if (list.isNull()) list = document["modules"].as<JsonArrayConst>();
  if (!list.isNull()) {
    for (JsonObjectConst item : list) addTutorEntry(item, TutorKind::Lesson, subject, entries);
    return;
  }
  const auto reviews = document["reviews"].as<JsonArrayConst>();
  const auto segments = document["segments"].as<JsonArrayConst>();
  if (!reviews.isNull()) {
    for (JsonObjectConst item : reviews) addTutorEntry(item, TutorKind::Spiral, "Spiral Review", entries);
  } else if (!segments.isNull()) {
    for (JsonObjectConst item : segments) addTutorEntry(item, TutorKind::Practice, "NJSLA Practice", entries);
  } else {
    addTutorEntry(document.as<JsonObjectConst>(), TutorKind::Lesson, subject, entries);
  }
}

}  // namespace hellosticky
