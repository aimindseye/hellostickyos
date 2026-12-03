#pragma once

#include <ArduinoJson.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string_view>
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
#include "hellosticky/learning_subjects.h"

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
    groups.clear();
    for (auto& group : groupLessons) group.clear();
    for (int i = 0; i < static_cast<int>(lessons.size()); ++i) groupLessons[groupFor(lessons[i])].push_back(i);
    for (int i = 0; i < static_cast<int>(groupLessons.size()); ++i) {
      if (!groupLessons[i].empty()) groups.push_back(i);
    }
    resume = loadTutorResume();
    resumeIndex = indexForResume();
    groupIndex = -1;
    chooserIndex = 0;
    lessonIndex = 0;
    resetPage();
    storageError = false;
    phase = Phase::Choose;
    selectedChoice = -1;
    scoreCount = 0;
    feedbackMsg.clear();
    requestUpdate();
  }

  bool drawsOwnStationeryFrame() const override { return true; }

  uint32_t surfaceMeaning() const override {
    const auto view = paintclock::mixMeaning(paintclock::kMeaningSeed, static_cast<uint32_t>(phase));
    if (phase == Phase::Choose) {
      const auto group = paintclock::mixMeaning(view, groupIndex + 1);
      return paintclock::mixMeaning(group, chooserIndex / chooserRows());
    }
    const auto lesson = paintclock::mixMeaning(view, lessonIndex);
    const auto question = paintclock::mixMeaning(lesson, questionIndex);
    const auto page = paintclock::mixMeaning(question, contentPage);
    return paintclock::mixMeaning(page, selectedChoice + 1);
  }

  void loop() override {
    if (!surfaceRevealed()) return;
    RenderLock lock(*this);
    int tapX = 0, tapY = 0;
    const bool tapped = mappedInput.wasScreenTapped(tapX, tapY);
    const bool confirm = mappedInput.wasReleased(MappedInputManager::Button::Confirm);
    const bool right = mappedInput.wasReleased(MappedInputManager::Button::Right);
    const bool left = mappedInput.wasReleased(MappedInputManager::Button::Left);
    const bool upPress = mappedInput.wasReleased(MappedInputManager::Button::Up);
    const bool downPress = mappedInput.wasReleased(MappedInputManager::Button::Down);
    const bool backPress = mappedInput.wasReleased(MappedInputManager::Button::Back) ||
                           (hasBack() && tapped && stationery::backBox().contains(tapX, tapY));
    const bool next = confirm || right || (tapped && actionBox().contains(tapX, tapY));

    if (tapped && stationery::homeBox(renderer.getScreenWidth()).contains(tapX, tapY)) {
      activityManager.goHome();
      return;
    }

    if (backPress) {
      if (phase == Phase::LessonScreen2) {
        phase = Phase::LessonScreen1;
        resetPage();
        persist();
      } else if (phase == Phase::Complete) {
        done();
      } else if (phase != Phase::Choose) {
        persist();
        phase = Phase::Choose;
        requestUpdate();
      } else if (groupIndex >= 0) {
        chooserIndex = static_cast<int>(std::find(groups.begin(), groups.end(), groupIndex) - groups.begin()) +
                       (resumeIndex >= 0 ? 1 : 0);
        groupIndex = -1;
        requestUpdate();
      } else {
        activityManager.goHome();
      }
      return;
    }

    if (lessons.empty()) return;

    const int tappedPage = tapped ? pageTap(tapX, tapY) : 0;
    if (phase == Phase::Choose) {
      handleChooser(tapped, tapX, tapY, confirm || right, upPress || left, downPress, tappedPage);
      return;
    }

    if (tappedPage || (contentPages > 1 && (left || right))) {
      changePage(tappedPage ? tappedPage : right ? 1 : -1);
      return;
    }
    if (next && phase != Phase::Quiz && contentPage + 1 < contentPages) {
      changePage(1);
      return;
    }

    const TutorLesson& cur = lessons[lessonIndex];

    if (phase == Phase::LessonScreen1) {
      if (next) {
        phase = Phase::LessonScreen2;
        resetPage();
        persist();
      }
      return;
    }

    if (phase == Phase::LessonScreen2) {
      if (next) {
        phase = Phase::Quiz;
        resetPage();
        persist();
      }
      return;
    }

    if (phase == Phase::Quiz) {
      const TutorQuestion& q = cur.questions[questionIndex];
      const int numChoices = std::clamp<int>(q.choices.size(), 1, choiceBoxes.size());

      if (upPress || downPress || left) {
        const int firstChoice = downPress ? 0 : numChoices - 1;
        const int step = downPress ? 1 : -1;
        selectedChoice = selectedChoice < 0 ? firstChoice : (selectedChoice + step + numChoices) % numChoices;
        if (choiceBoxes[selectedChoice].h == 0) contentPage = choicePages[selectedChoice];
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
        resetPage();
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
      resetPage();
      persist();
      return;
    }

    if (phase == Phase::Complete && next) done();
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    renderer.clearScreen();

    stationery::header(renderer, phase == Phase::Choose && groupIndex >= 0 ? kGroupLabels[groupIndex] : "Tutor",
                       hasBack() ? "‹ Back" : nullptr);

    if (lessons.empty()) {
      renderer.drawCenteredText(UI_12_FONT_ID, h / 2 - 12, "No lessons found", true, EpdFontFamily::BOLD);
      const std::string hint = std::string("Add lessons to ") + sd::tutor();
      renderer.drawCenteredText(UI_10_FONT_ID, h / 2 + 24, hint.c_str(), true, EpdFontFamily::REGULAR);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      return;
    }

    if (phase == Phase::Choose) {
      renderChooser();
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      return;
    }

    const TutorLesson& cur = lessons[lessonIndex];
    int y = contentTop();
    const int maxW = w - 2 * kInset;
    const int footerY = actionBox().y;

    const auto title = renderer.wrappedText(stationery::labelFont, cur.title.c_str(), maxW, 2, EpdFontFamily::BOLD);
    y = drawLines(title, kInset, y, stationery::labelFont, EpdFontFamily::BOLD) + 6;
    bento::hline(renderer, kInset, y, maxW, true);
    y += 10;

    if (phase == Phase::LessonScreen1 || phase == Phase::LessonScreen2) {
      const bool firstPart = phase == Phase::LessonScreen1;
      y = drawStep(firstPart ? "Part 1 of 2" : "Part 2 of 2", y);
      renderContent(firstPart ? cur.screen1 : cur.screen2, y);
      drawReadingAction(firstPart ? "Next part" : "Start questions");
    } else if (phase == Phase::Quiz) {
      const TutorQuestion& q = cur.questions[questionIndex];
      char qHdr[48];
      std::snprintf(qHdr, sizeof(qHdr), "Question %d of %d", questionIndex + 1, static_cast<int>(cur.questions.size()));
      y = drawStep(qHdr, y);
      renderContent(q.prompt, y, &q);
      if (selectedChoice >= 0) stationery::button(renderer, actionBox(), "Check answer");
      else renderer.drawCenteredText(stationery::labelFont, footerY + 8, "Choose an answer");
    } else if (phase == Phase::Feedback) {
      renderContent(feedbackMsg, y);
      drawReadingAction("Continue");
    } else {
      const int totalQ = std::max(1, static_cast<int>(cur.questions.size()));
      const int pct = (scoreCount * 100) / totalQ;
      renderer.drawCenteredText(UI_12_FONT_ID, y + 12, "Lesson Check Complete!", true, EpdFontFamily::BOLD);

      char scoreLine[64];
      std::snprintf(scoreLine, sizeof(scoreLine), "Score: %d / %d (%d%%)", scoreCount, totalQ, pct);
      renderer.drawCenteredText(UI_12_FONT_ID, y + 12 + renderer.getLineHeight(UI_12_FONT_ID) + 8, scoreLine, true, EpdFontFamily::BOLD);

      stationery::button(renderer, actionBox(), "Done");
    }

    drawPager(contentPage, contentPages);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  enum class Phase : uint8_t { Choose, LessonScreen1, LessonScreen2, Quiz, Feedback, Complete };

  static constexpr int kInset = stationery::contentInset;
  static constexpr int kGap = 6;
  static constexpr int kChoicePadding = 10;
  static constexpr int kContentFont = UI_12_FONT_ID;
  static constexpr const auto& kGroupLabels = learning::subjectLabels;

  static int groupFor(const TutorLesson& lesson) {
    if (lesson.kind == TutorKind::Spiral) return 3;
    if (lesson.kind == TutorKind::Practice) return 2;
    const auto subject = std::string_view(lesson.subject);
    if (subject == "ELA" || subject == "English Language Arts") return 0;
    if (subject == "Math" || subject == "Mathematics") return 1;
    if (subject == "NJSLA" || subject == "NJSLA Practice") return 2;
    if (subject == "Spiral Review") return 3;
    return 4;
  }

  bool hasBack() const { return phase != Phase::Choose || groupIndex >= 0; }
  int contentTop() const { return stationery::headerBottom + 14; }
  int contentWidth() const { return renderer.getScreenWidth() - 2 * kInset; }

  bento::Box actionBox() const {
    return {kInset, renderer.getScreenHeight() - 126, contentWidth(), 48};
  }

  int chooserCount() const {
    if (groupIndex >= 0) return static_cast<int>(groupLessons[groupIndex].size());
    return static_cast<int>(groups.size()) + (resumeIndex >= 0 ? 1 : 0);
  }

  int chooserRowHeight() const { return std::max(60, 2 * renderer.getLineHeight(stationery::labelFont) + 12); }

  int chooserRows() const {
    return std::max(1, (pageButton(false).y - kGap - contentTop()) / (chooserRowHeight() + kGap));
  }

  bento::Box chooserBox(int row) const {
    return {kInset, contentTop() + row * (chooserRowHeight() + kGap), contentWidth(), chooserRowHeight()};
  }

  bento::Box pageButton(bool next) const {
    const int x = next ? renderer.getScreenWidth() - kInset - 52 : kInset;
    return {x, renderer.getScreenHeight() - 72, 52, 44};
  }

  int pageTap(int x, int y) const {
    if (pageButton(false).contains(x, y)) return -1;
    if (pageButton(true).contains(x, y)) return 1;
    return 0;
  }

  void drawPager(int page, int pages) {
    if (page > 0) stationery::button(renderer, pageButton(false), "<");
    if (page + 1 < pages) stationery::button(renderer, pageButton(true), ">");
    if (!storageError && pages <= 1) return;
    char label[24];
    std::snprintf(label, sizeof(label), "%d / %d", page + 1, pages);
    const int y = pageButton(false).y + (44 - renderer.getLineHeight(stationery::labelFont)) / 2;
    renderer.drawCenteredText(stationery::labelFont, y, storageError ? "Progress could not be saved." : label);
  }

  void handleChooser(bool tapped, int x, int y, bool advance, bool up, bool down, int pageStep) {
    const int count = chooserCount();
    const int rows = chooserRows();
    const int first = (chooserIndex / rows) * rows;
    if (pageStep) {
      const int index = first + pageStep * rows;
      if (index >= 0 && index < count) {
        chooserIndex = index;
        requestUpdate();
      }
      return;
    }
    if (up || down) {
      chooserIndex = (chooserIndex + count + (down ? 1 : -1)) % count;
      requestUpdate();
    }
    if (tapped) {
      const int row = y >= contentTop() ? (y - contentTop()) / (chooserRowHeight() + kGap) : -1;
      if (row < 0 || row >= rows || first + row >= count || !chooserBox(row).contains(x, y)) return;
      chooserIndex = first + row;
    }
    if (!tapped && !advance) return;

    if (groupIndex < 0) {
      if (resumeIndex >= 0 && chooserIndex == 0) {
        lessonIndex = resumeIndex;
        groupIndex = groupFor(lessons[lessonIndex]);
        const auto& entries = groupLessons[groupIndex];
        chooserIndex = static_cast<int>(std::find(entries.begin(), entries.end(), lessonIndex) - entries.begin());
        restore();
      } else {
        groupIndex = groups[chooserIndex - (resumeIndex >= 0 ? 1 : 0)];
        chooserIndex = 0;
        requestUpdate();
      }
      return;
    }

    lessonIndex = groupLessons[groupIndex][chooserIndex];
    if (lessonIndex == resumeIndex) {
      restore();
      return;
    }
    phase = lessons[lessonIndex].kind == TutorKind::Lesson ? Phase::LessonScreen1 : Phase::Quiz;
    questionIndex = scoreCount = 0;
    selectedChoice = -1;
    attempt = newTutorAttempt();
    feedbackMsg.clear();
    resetPage();
    persist();
  }

  void renderChooser() {
    const int count = chooserCount();
    const int rows = chooserRows();
    const int first = chooserIndex / rows * rows;
    for (int row = 0; row < rows && first + row < count; ++row) {
      const int index = first + row;
      const auto box = chooserBox(row);
      const bool selected = index == chooserIndex;
      bento::drawRoundRect(renderer, box.x, box.y, box.w, box.h, stationery::cornerRadius, selected ? 3 : 1);
      const auto style = selected ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
      if (groupIndex >= 0) {
        drawRowLabel(box, lessons[groupLessons[groupIndex][index]].title.c_str(), style, 2);
      } else if (resumeIndex >= 0 && index == 0) {
        drawRowLabel(box, "Continue lesson", EpdFontFamily::BOLD, 1);
      } else {
        const int group = groups[index - (resumeIndex >= 0 ? 1 : 0)];
        drawRowLabel(box, kGroupLabels[group], EpdFontFamily::BOLD, 1);
      }
    }
    drawPager(first / rows, (count + rows - 1) / rows);
  }

  void drawRowLabel(bento::Box box, const char* label, EpdFontFamily::Style style, int maxLines) {
    const auto lines = renderer.wrappedText(stationery::labelFont, label, box.w - 24, maxLines, style);
    const int textHeight = static_cast<int>(lines.size()) * renderer.getLineHeight(stationery::labelFont);
    drawLines(lines, box.x + 12, box.y + (box.h - textHeight) / 2, stationery::labelFont, style);
  }

  int drawLines(const std::vector<std::string>& lines, int x, int y, int font, EpdFontFamily::Style style) {
    const int lineHeight = renderer.getLineHeight(font);
    for (const auto& line : lines) {
      renderer.drawText(font, x, y, line.c_str(), true, style);
      y += lineHeight;
    }
    return y;
  }

  int drawStep(const char* label, int y) {
    renderer.drawText(stationery::labelFont, kInset, y, label, true, EpdFontFamily::BOLD);
    return y + renderer.getLineHeight(stationery::labelFont) + 8;
  }

  std::vector<std::string> wrapContent(const std::string& text, int width, int font) {
    std::vector<std::string> lines;
    // The renderer handles wrapping within a paragraph, including long UTF-8 words.
    for (size_t start = 0; start < text.size();) {
      const size_t end = text.find('\n', start);
      const auto paragraph = text.substr(start, end - start);
      auto wrapped = renderer.wrappedText(font, paragraph.c_str(), width, std::numeric_limits<int>::max());
      if (wrapped.empty()) lines.emplace_back();
      for (auto& line : wrapped) lines.push_back(std::move(line));
      if (end == std::string::npos) break;
      start = end + 1;
    }
    return lines;
  }

  void renderContent(const std::string& text, int top, const TutorQuestion* question = nullptr) {
    const int bottom = actionBox().y - kGap;
    const int lineHeight = renderer.getLineHeight(kContentFont);
    int y = top;
    int page = 0;
    choiceBoxes.fill({});
    const auto newPage = [&] {
      ++page;
      y = top;
    };
    for (const auto& line : wrapContent(text, contentWidth(), kContentFont)) {
      if (y + lineHeight > bottom && y > top) newPage();
      if (page == contentPage) renderer.drawText(kContentFont, kInset, y, line.c_str());
      y += lineHeight;
    }
    if (question) {
      y += kGap;
      constexpr int font = stationery::labelFont;
      constexpr int padding = 2 * kChoicePadding;
      const int choiceLineHeight = renderer.getLineHeight(font);
      const int pageCapacity = std::max(1, (bottom - top - padding) / choiceLineHeight);
      const int labelWidth = renderer.getTextWidth(font, "D.", EpdFontFamily::BOLD) + 8;
      for (int i = 0; i < static_cast<int>(question->choices.size()); ++i) {
        const std::string label = std::string(1, static_cast<char>('A' + i)) + ".";
        const auto lines = wrapContent(question->choices[i], contentWidth() - padding - labelWidth, font);
        const int lineCount = static_cast<int>(lines.size());
        for (int first = 0; first < lineCount;) {
          int capacity = y == top ? pageCapacity : (bottom - y - padding) / choiceLineHeight;
          // Keep a choice together whenever it fits on a fresh page.
          if (capacity < std::min(lineCount - first, pageCapacity)) {
            newPage();
            capacity = pageCapacity;
          }
          if (first == 0) choicePages[i] = page;
          const int shown = std::min(capacity, lineCount - first);
          const int boxHeight = padding + shown * choiceLineHeight;
          if (page == contentPage) {
            choiceBoxes[i] = {kInset, y, contentWidth(), boxHeight};
            bento::drawRoundRect(renderer, kInset, y, contentWidth(), boxHeight, stationery::cornerRadius,
                                 i == selectedChoice ? 3 : 1);
            const int textY = y + kChoicePadding;
            renderer.drawText(font, kInset + kChoicePadding, textY, label.c_str(), true, EpdFontFamily::BOLD);
            for (int line = 0; line < shown; ++line) {
              renderer.drawText(font, kInset + kChoicePadding + labelWidth, textY + line * choiceLineHeight,
                                lines[first + line].c_str());
            }
          }
          y += boxHeight + kGap;
          first += shown;
        }
      }
    }
    contentPages = page + 1;
  }

  void drawReadingAction(const char* lastPageLabel) {
    stationery::button(renderer, actionBox(), contentPage + 1 < contentPages ? "Next page" : lastPageLabel);
  }

  void changePage(int step) {
    const int page = std::clamp(contentPage + step, 0, contentPages - 1);
    if (page == contentPage) return;
    contentPage = page;
    requestUpdate();
  }

  void resetPage() {
    contentPage = 0;
    contentPages = 1;
    choiceBoxes.fill({});
    choicePages.fill(0);
  }

  std::array<bento::Box, 4> choiceBoxes{};
  std::array<int, 4> choicePages{};
  int contentPage = 0;
  int contentPages = 1;
  std::array<std::vector<int>, kGroupLabels.size()> groupLessons;
  std::vector<int> groups;
  int groupIndex = -1;
  int chooserIndex = 0;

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
    resetPage();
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
