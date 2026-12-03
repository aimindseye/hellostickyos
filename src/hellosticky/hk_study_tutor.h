#pragma once

#include <ArduinoJson.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <Memory.h>
#include "hellosticky/stationery_shell.h"
#include "hellosticky/tutor_resume.h"
#include "hellosticky/tutor_content.h"
#include "hellosticky/sd_paths.h"
#include "MappedInputManager.h"
#include "activities/Activity.h"
#include "activities/ActivityManager.h"
#include "fontIds.h"
#include "hellosticky/hk_home_bento.h"
#include "hellosticky/stationery_frame.h"
#include "hellosticky/study_gate.h"

namespace hellosticky {

inline void applyStationeryChrome(GfxRenderer& r, bool withCornerBows = true) {
  const int w = r.getScreenWidth();
  const int h = r.getScreenHeight();
  const int m = 8;
  bento::drawRoundRect(r, m, m, w - 2 * m, h - 2 * m, 12, 1, true);
  if (withCornerBows) {
    bento::drawMiniBow(r, m + 16, m + 14);
    bento::drawMiniBow(r, w - m - 17, m + 14);
  }
}

class Grade6TutorActivity final : public Activity {
 public:
  Grade6TutorActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Grade6Tutor", renderer, mappedInput) {}

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
    return makeUniqueNoThrow<Grade6TutorActivity>(renderer, mappedInput);
  }

  void onEnter() override {
    Activity::onEnter();
    loadLessonsFromSd();
    std::stable_sort(lessons.begin(), lessons.end(), [](const TutorLesson& a, const TutorLesson& b) {
      return a.subject != b.subject ? a.subject < b.subject : a.title < b.title;
    });
    resume = loadTutorResume();
    resumeIndex = indexForResume();
    lessonIndex = 0;
    phase = Phase::Choose;
    selectedChoice = -1;
    scoreCount = 0;
    feedbackMsg.clear();
    requestUpdate();
  }

  bool drawsOwnStationeryFrame() const override { return true; }

  void loop() override {
    if (!surfaceRevealed()) return;
    RenderLock lock(*this);
    int tapX = 0, tapY = 0;
    const bool tapped = mappedInput.wasScreenTapped(tapX, tapY);
    const bool nextPress = mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
                           mappedInput.wasReleased(MappedInputManager::Button::Right);
    const bool upPress = mappedInput.wasReleased(MappedInputManager::Button::Up) ||
                         mappedInput.wasReleased(MappedInputManager::Button::Left);
    const bool downPress = mappedInput.wasReleased(MappedInputManager::Button::Down);
    const bool backPress = mappedInput.wasReleased(MappedInputManager::Button::Back) ||
                           (phase != Phase::Choose && tapped && stationery::backBox().contains(tapX, tapY));
    const bool next = nextPress || (tapped && actionBox().contains(tapX, tapY));

    if (tapped && stationery::homeBox(renderer.getScreenWidth()).contains(tapX, tapY)) {
      activityManager.goHome();
      return;
    }

    if (backPress) {
      if (phase == Phase::LessonScreen2) {
        phase = Phase::LessonScreen1;
        persist();
      } else if (phase == Phase::Complete) {
        done();
      } else if (phase != Phase::Choose) {
        persist();
        phase = Phase::Choose;
        requestUpdate();
      } else {
        activityManager.goHome();
      }
      return;
    }

    if (lessons.empty()) return;

    if (phase == Phase::Choose) {
      const int count = static_cast<int>(lessons.size());
      if (resumeIndex >= 0 && tapped && resumeBox().contains(tapX, tapY)) {
        restore();
        return;
      }
      if (upPress || downPress) {
        lessonIndex = (lessonIndex + count + (downPress ? 1 : -1)) % count;
        requestUpdate();
      }
      if (tapped) {
        const int rows = chooserRows();
        const int first = (lessonIndex / rows) * rows;
        const int pageStep = chooserPageButton(false).contains(tapX, tapY) ? -1
                             : chooserPageButton(true).contains(tapX, tapY) ? 1 : 0;
        if (pageStep != 0) {
          const int next = first + pageStep * rows;
          if (next >= 0 && next < count) {
            lessonIndex = next;
            requestUpdate();
          }
          return;
        }
        const int row = tapY >= contentTop() ? (tapY - contentTop()) / kRowPitch : -1;
        if (row < 0 || row >= rows || first + row >= count || !chooserBox(row).contains(tapX, tapY)) return;
        lessonIndex = first + row;
      }
      if (nextPress || tapped) {
        if (lessonIndex == resumeIndex) {
          restore();
        } else {
          const auto kind = lessons[lessonIndex].kind;
          phase = kind == TutorKind::Lesson ? Phase::LessonScreen1 : Phase::Quiz;
          questionIndex = scoreCount = 0;
          selectedChoice = -1;
          attempt = newTutorAttempt();
          feedbackMsg.clear();
          persist();
        }
      }
      return;
    }

    const TutorLesson& cur = lessons[lessonIndex];

    if (phase == Phase::LessonScreen1) {
      if (next) {
        phase = Phase::LessonScreen2;
        persist();
      }
      return;
    }

    if (phase == Phase::LessonScreen2) {
      if (next) {
        phase = Phase::Quiz;
        persist();
      }
      return;
    }

    if (phase == Phase::Quiz) {
      const TutorQuestion& q = cur.questions[questionIndex];
      const int numChoices = std::clamp<int>(q.choices.size(), 1, choiceBoxes.size());

      if (upPress) {
        selectedChoice = selectedChoice < 0 ? numChoices - 1 : (selectedChoice - 1 + numChoices) % numChoices;
        persist();
        return;
      }
      if (downPress) {
        selectedChoice = (selectedChoice + 1) % numChoices;
        persist();
        return;
      }
      if (tapped && !next) {
        const auto match = std::find_if(choiceBoxes.begin(), choiceBoxes.begin() + numChoices,
                                        [&](const bento::Box& box) { return box.contains(tapX, tapY); });
        if (match != choiceBoxes.begin() + numChoices) {
          selectedChoice = static_cast<int>(match - choiceBoxes.begin());
          persist();
        }
        return;
      }
      if (next && selectedChoice >= 0) {
        const bool isCorrect = (selectedChoice == q.correctIndex);
        if (isCorrect) {
          ++scoreCount;
          feedbackMsg = "Correct! " + q.explanation;
        } else {
          feedbackMsg = "Not quite. " + q.explanation;
        }
        phase = Phase::Feedback;
        persist();
      }
      return;
    }

    if (phase == Phase::Feedback && next) {
      if (questionIndex + 1 < static_cast<int>(cur.questions.size())) {
        ++questionIndex;
        selectedChoice = -1;
        phase = Phase::Quiz;
      } else {
        auto& gate = StudyGate::instance();
        const bool credited = cur.kind == TutorKind::Spiral ? gate.recordSpiralReview(scoreCount, attempt)
            : cur.kind == TutorKind::Lesson ? gate.recordTutorLesson(scoreCount * 100 / (questionIndex + 1), attempt)
                                          : true;
        if (!credited) {
          storageError = true;
          requestUpdate();
          return;
        }
        phase = Phase::Complete;
      }
      persist();
      return;
    }

    if (phase == Phase::Complete && next) done();
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    renderer.clearScreen();

    stationery::header(renderer, "Tutor", phase == Phase::Choose ? nullptr :
                       phase == Phase::LessonScreen2 ? "‹ Part 1" : "‹ Back");

    if (lessons.empty()) {
      renderer.drawCenteredText(UI_12_FONT_ID, h / 2 - 12, "No lessons found", true, EpdFontFamily::BOLD);
      const std::string hint = std::string("Add lessons to ") + sd::tutor();
      renderer.drawCenteredText(UI_10_FONT_ID, h / 2 + 24, hint.c_str(), true, EpdFontFamily::REGULAR);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      return;
    }

    if (phase == Phase::Choose) {
      if (resumeIndex >= 0) stationery::button(renderer, resumeBox(), "Continue lesson");
      const int rows = chooserRows();
      const int first = (lessonIndex / rows) * rows;
      for (int row = 0; row < rows && first + row < static_cast<int>(lessons.size()); ++row) {
        const int index = first + row;
        const auto rowBox = chooserBox(row);
        bento::drawRoundRect(renderer, rowBox.x, rowBox.y, rowBox.w, rowBox.h, stationery::cornerRadius,
                             index == lessonIndex ? 3 : 1);
        const auto& lesson = lessons[index];
        drawLabel(rowBox, lesson.subject + " · " + lesson.title,
                  index == lessonIndex ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR, 2);
      }
      if (first > 0) drawPageButton(false);
      if (first + rows < static_cast<int>(lessons.size())) drawPageButton(true);
      char hint[32];
      std::snprintf(hint, sizeof(hint), "%d / %d", lessonIndex + 1, static_cast<int>(lessons.size()));
      renderer.drawCenteredText(UI_10_FONT_ID, h - 57, storageError ? "Progress could not be saved." : hint);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      return;
    }

    const TutorLesson& cur = lessons[lessonIndex];
    int y = contentTop();
    const int maxW = w - 2 * kInset;
    const int footerY = actionBox().y;

    std::string subjHdr = cur.subject + "  |  " + cur.title;
    std::string hdrFit = bento::truncateToWidth(renderer, UI_10_FONT_ID, subjHdr, maxW, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, kInset, y, hdrFit.c_str(), true, EpdFontFamily::BOLD);
    y += renderer.getLineHeight(UI_10_FONT_ID) + 8;
    bento::hline(renderer, kInset, y, maxW, true);
    y += 12;

    if (phase == Phase::LessonScreen1 || phase == Phase::LessonScreen2) {
      const char* stepLabel = (phase == Phase::LessonScreen1) ? "Part 1 of 2" : "Part 2 of 2";
      renderer.drawText(UI_12_FONT_ID, kInset, y, stepLabel, true, EpdFontFamily::BOLD);
      y += renderer.getLineHeight(UI_12_FONT_ID) + 6;

      const std::string& body = (phase == Phase::LessonScreen1) ? cur.screen1 : cur.screen2;
      drawWrappedParagraphs(body, kInset, y, maxW, footerY - 12, UI_12_FONT_ID);

      stationery::button(renderer, actionBox(), phase == Phase::LessonScreen1 ? "Next" : "Start questions");
    } else if (phase == Phase::Quiz) {
      const TutorQuestion& q = cur.questions[questionIndex];
      char qHdr[48];
      std::snprintf(qHdr, sizeof(qHdr), "Question %d of %d", questionIndex + 1, static_cast<int>(cur.questions.size()));
      renderer.drawText(UI_12_FONT_ID, kInset, y, qHdr, true, EpdFontFamily::BOLD);
      y += renderer.getLineHeight(UI_12_FONT_ID) + 4;

      constexpr int optionH = 64;
      constexpr int optionGap = 6;
      const int optionCount = std::min<int>(q.choices.size(), choiceBoxes.size());
      const int questionBottom = footerY - 8 - optionCount * (optionH + optionGap);
      y = drawWrappedParagraphs(q.prompt, kInset, y, maxW, questionBottom, UI_12_FONT_ID);
      y += 8;
      choiceBoxes.fill({});

      for (int i = 0; i < optionCount; ++i) {
        const bool selected = i == selectedChoice;
        choiceBoxes[i] = {kInset, y, maxW, optionH};
        bento::drawRoundRect(renderer, kInset, y, maxW, optionH, stationery::cornerRadius, selected ? 3 : 1);
        const std::string label = std::string(1, static_cast<char>('A' + i)) + ". " + q.choices[i];
        drawLabel(choiceBoxes[i], label, selected ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR, 2);
        y += optionH + optionGap;
      }

      if (selectedChoice >= 0) stationery::button(renderer, actionBox(), "Check answer");
      else renderer.drawCenteredText(stationery::labelFont, footerY + 8, "Choose an answer");
    } else if (phase == Phase::Feedback) {
      drawWrappedParagraphs(feedbackMsg, kInset, y, maxW, footerY - 12, UI_12_FONT_ID);
      stationery::button(renderer, actionBox(), "Continue");
    } else {
      const int totalQ = std::max(1, static_cast<int>(cur.questions.size()));
      const int pct = (scoreCount * 100) / totalQ;
      renderer.drawCenteredText(UI_12_FONT_ID, y + 12, "Lesson Check Complete!", true, EpdFontFamily::BOLD);

      char scoreLine[64];
      std::snprintf(scoreLine, sizeof(scoreLine), "Score: %d / %d (%d%%)", scoreCount, totalQ, pct);
      renderer.drawCenteredText(UI_12_FONT_ID, y + 12 + renderer.getLineHeight(UI_12_FONT_ID) + 8, scoreLine, true, EpdFontFamily::BOLD);

      stationery::button(renderer, actionBox(), "Done");
    }

    if (storageError) renderer.drawCenteredText(stationery::labelFont, h - 54, "Progress could not be saved.");
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  enum class Phase : uint8_t { Choose, LessonScreen1, LessonScreen2, Quiz, Feedback, Complete };

  static constexpr int kInset = 34;
  static constexpr int kRowHeight = 64;
  static constexpr int kRowPitch = kRowHeight + 6;

  int contentTop() const {
    return stationery::headerBottom + (phase == Phase::Choose && resumeIndex >= 0 ? 76 : 17);
  }

  bento::Box resumeBox() const {
    return {kInset, stationery::headerBottom + 12, renderer.getScreenWidth() - 2 * kInset, 54};
  }

  bento::Box actionBox() const {
    const int width = renderer.getScreenWidth();
    return {kInset, renderer.getScreenHeight() - 116, width - 2 * kInset, 52};
  }

  int chooserRows() const {
    return std::max(1, (renderer.getScreenHeight() - 78 - contentTop() + (kRowPitch - kRowHeight)) / kRowPitch);
  }

  bento::Box chooserBox(int row) const {
    return {kInset, contentTop() + row * kRowPitch, renderer.getScreenWidth() - 2 * kInset, kRowHeight};
  }

  bento::Box chooserPageButton(bool next) const {
    const int x = next ? renderer.getScreenWidth() - 104 : 50;
    return {x, renderer.getScreenHeight() - 72, 54, 44};
  }

  void drawPageButton(bool next) {
    const auto box = chooserPageButton(next);
    bento::drawRoundRect(renderer, box.x, box.y, box.w, box.h, stationery::cornerRadius, 2);
    drawLabel(box, next ? ">" : "<", EpdFontFamily::BOLD, 1, true);
  }

  void drawLabel(const bento::Box& box, const std::string& label, EpdFontFamily::Style style, int limit,
                 bool centered = false) {
    const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
    const auto lines = renderer.wrappedText(UI_10_FONT_ID, label.c_str(), box.w - 24, limit, style);
    int y = box.y + (box.h - static_cast<int>(lines.size()) * lineHeight) / 2;
    for (const auto& line : lines) {
      const int x = centered ? box.x + (box.w - renderer.getTextWidth(UI_10_FONT_ID, line.c_str(), style)) / 2
                             : box.x + 12;
      renderer.drawText(UI_10_FONT_ID, x, y, line.c_str(), true, style);
      y += lineHeight;
    }
  }

  std::array<bento::Box, 4> choiceBoxes{};

  Phase phase = Phase::LessonScreen1;
  std::vector<TutorLesson> lessons;
  int lessonIndex = 0;
  int questionIndex = 0;
  int selectedChoice = 0;
  int scoreCount = 0;
  std::string feedbackMsg;
  TutorResume resume;
  int resumeIndex = -1;
  uint64_t attempt = 0;
  bool storageError = false;

  static uint64_t identity(const TutorLesson& lesson) {
    uint64_t id = 14695981039346656037ull;
    const auto add = [&](std::string_view text) {
      for (const unsigned char ch : text) id = (id ^ ch) * 1099511628211ull;
      id = (id ^ 0xff) * 1099511628211ull;
    };
    add(lesson.title);
    add(lesson.subject);
    add(lesson.screen1);
    add(lesson.screen2);
    for (const auto& q : lesson.questions) {
      add(q.prompt);
      for (const auto& choice : q.choices) add(choice);
      add(q.explanation);
      id ^= q.correctIndex + 1;
    }
    return (id ^ static_cast<uint8_t>(lesson.kind)) | 1;
  }

  int indexForResume() const {
    if (!resume.attempt || !resume.lesson || resume.phase < uint8_t(Phase::LessonScreen1) ||
        resume.phase > uint8_t(Phase::Complete)) return -1;
    const auto it = std::find_if(lessons.begin(), lessons.end(), [&](const TutorLesson& lesson) {
      return identity(lesson) == resume.lesson;
    });
    if (it == lessons.end() || resume.question >= it->questions.size() || resume.score > resume.question + 1 ||
        (resume.choice != UINT8_MAX && resume.choice >= it->questions[resume.question].choices.size()) ||
        (resume.phase == uint8_t(Phase::Feedback) && resume.choice == UINT8_MAX)) return -1;
    if (resume.phase < uint8_t(Phase::Quiz) && it->kind != TutorKind::Lesson) return -1;
    return int(it - lessons.begin());
  }

  void restore() {
    lessonIndex = resumeIndex;
    attempt = resume.attempt;
    phase = static_cast<Phase>(resume.phase);
    questionIndex = resume.question;
    selectedChoice = resume.choice == UINT8_MAX ? -1 : resume.choice;
    scoreCount = resume.score;
    if (phase == Phase::Feedback) {
      const auto& q = lessons[lessonIndex].questions[questionIndex];
      feedbackMsg = (selectedChoice == q.correctIndex ? "Correct! " : "Not quite. ") + q.explanation;
    }
    requestUpdate();
  }

  void persist() {
    resume = {identity(lessons[lessonIndex]), attempt, uint8_t(phase), uint8_t(questionIndex),
              uint8_t(selectedChoice < 0 ? UINT8_MAX : selectedChoice), uint8_t(scoreCount)};
    resumeIndex = lessonIndex;
    storageError = !saveTutorResume(resume);
    requestUpdate();
  }

  void done() {
    storageError = !saveTutorResume({});
    if (!storageError) {
      resume = {};
      resumeIndex = -1;
      phase = Phase::Choose;
    }
    requestUpdate();
  }

  int drawWrappedParagraphs(const std::string& text, int x, int y, int width, int bottom, int preferredFont) {
    const auto wrap = [&](int font, int limit) {
      std::vector<std::string> lines;
      for (size_t start = 0; start < text.size() && static_cast<int>(lines.size()) < limit;) {
        const size_t end = text.find('\n', start);
        auto paragraph = text.substr(start, end == std::string::npos ? end : end - start);
        auto wrapped = renderer.wrappedText(font, paragraph.c_str(), width, limit - static_cast<int>(lines.size()));
        if (wrapped.empty()) lines.emplace_back();
        for (auto& line : wrapped) lines.push_back(std::move(line));
        if (end == std::string::npos) break;
        start = end + 1;
      }
      return lines;
    };
    int font = preferredFont;
    const int preferredLines = std::max(0, (bottom - y) / renderer.getLineHeight(font));
    auto lines = wrap(font, preferredLines + 1);
    if (static_cast<int>(lines.size()) > preferredLines) {
      font = UI_10_FONT_ID;
      lines = wrap(font, std::max(0, (bottom - y) / renderer.getLineHeight(font)));
    }
    const int lineHeight = renderer.getLineHeight(font);
    for (const auto& line : lines) {
      if (y + lineHeight > bottom) break;
      renderer.drawText(font, x, y, line.c_str());
      y += lineHeight;
    }
    return y;
  }

  void loadLessonFile(const std::string& fullPath, const char* defaultSubject) {
    if (lessons.size() >= 64) return;
    std::string raw;
    if (!Storage.readFileToString("TUTL", fullPath, 131072, raw)) return;
    JsonDocument doc;
    if (deserializeJson(doc, raw) == DeserializationError::Ok) {
      parseTutorContent(doc.as<JsonVariantConst>(), defaultSubject, lessons);
    }

  }

  void loadLessonsFromDir(const char* dirPath) {
    if (!Storage.exists(dirPath)) return;
    const std::string manifestPath = std::string(dirPath) + "/manifest.json";
    std::vector<std::string> loadedFiles;
    if (Storage.exists(manifestPath.c_str())) {
      HalFile mFile;
      if (Storage.openFileForRead("TUTM", manifestPath.c_str(), mFile)) {
        const size_t sz = mFile.size();
        if (sz > 0 && sz <= 65536) {
          std::string raw(sz, '\0');
          const size_t got = mFile.read(reinterpret_cast<uint8_t*>(&raw[0]), sz);
          raw.resize(got);
          JsonDocument mDoc;
          if (deserializeJson(mDoc, raw) == DeserializationError::Ok) {
            JsonArrayConst files = mDoc["files"].is<JsonArrayConst>() ? mDoc["files"].as<JsonArrayConst>()
                                                                  : mDoc["modules"].as<JsonArrayConst>();
            if (!files.isNull()) {
              for (JsonVariantConst entry : files) {
                std::string relName;
                std::string subj = "Grade 6";
                if (entry.is<const char*>()) {
                  relName = entry.as<const char*>();
                } else if (entry.is<JsonObjectConst>()) {
                  relName = tutorText(entry.as<JsonObjectConst>(), "file", "path");
                  subj = entry["subject"] | "Grade 6";
                }
                if (relName.empty() || relName.front() == '.' || relName.find_first_of("/\\") != std::string::npos ||
                    !relName.ends_with(".json") || relName == "manifest.json" ||
                    std::find(loadedFiles.begin(), loadedFiles.end(), relName) != loadedFiles.end()) continue;
                loadedFiles.push_back(relName);
                const std::string fullPath = std::string(dirPath) + "/" + relName;
                loadLessonFile(fullPath, subj.c_str());
                if (lessons.size() >= 64) break;
              }
            }
          }
        }
        mFile.close();
      }
    }

    if (lessons.size() < 64) {
      auto dir = Storage.open(dirPath);
      if (dir && dir.isDirectory()) {
        char nameBuf[128];
        for (auto entry = dir.openNextFile(); entry && lessons.size() < 64; entry = dir.openNextFile()) {
          if (entry.isDirectory()) continue;
          entry.getName(nameBuf, sizeof(nameBuf));
          const std::string fname(nameBuf);
          if (fname == "manifest.json" || fname.empty() || fname[0] == '.' ||
              std::find(loadedFiles.begin(), loadedFiles.end(), fname) != loadedFiles.end()) continue;
          if (fname.size() >= 5 && fname.substr(fname.size() - 5) == ".json") {
            loadLessonFile(std::string(dirPath) + "/" + fname, "Grade 6");
          }
        }
      }
    }
  }

  void loadLessonsFromSd() {
    lessons.clear();
    loadLessonsFromDir(sd::tutor());
  }
};

}  // namespace hellosticky
