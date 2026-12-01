// Ported from StickyOS Tutor7 (https://github.com/Sticky-OS/sticky-os)
// Copyright (c) 2026 The Sticky OS contributors — MIT License
#include "GeometryTutorActivity.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <esp_heap_caps.h>
#include <esp_random.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"
#include "i18n.h"
#include "tutor7_core.h"
#include "tutor7_lessons.h"
#include "tutor7_text.h"

namespace {

constexpr char kTag[] = "GeometryTutor";
constexpr char kSavePath[] = "/.crosspoint/tutor7.bin";
constexpr int kW = 480;
constexpr int kH = 800;
constexpr int kListRows = 7;

enum class Screen : uint8_t { List = 0, LessonSummary, LessonExample, Exercise };

struct SavedScores {
  uint32_t magic = 0x54375343u;
  uint8_t best[32] = {};
};

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

}  // namespace

struct GeometryTutorActivity::Impl {
  SavedScores scores = {};
  std::unique_ptr<t7::Exercise> ex;
  Screen screen = Screen::List;
  int scroll = 0;
  int lessonIdx = 0;
  int pageIdx = 0;
  int stepIdx = 0;
  int rightCount = 0;
  int hintLevel = 0;
  int pickedOpt = -1;
  bool answered = false;
  bool showSolution = false;
  bool dirty = false;
  bool fullRefresh = true;
  t7::Rng rng{0x12345678u};

  void load() {
    ex.reset(new t7::Exercise());
    rng = t7::Rng(esp_random() | 1u);
    HalFile f;
    if (Storage.openFileForRead(kTag, kSavePath, f) &&
        f.read(reinterpret_cast<uint8_t*>(&scores), sizeof(scores)) == sizeof(scores) &&
        scores.magic == 0x54375343u) {
      f.close();
    } else {
      scores = {};
    }
  }

  void save() {
    if (!dirty || !Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    HalFile f;
    if (Storage.openFileForWrite(kTag, kSavePath, f)) {
      f.write(reinterpret_cast<const uint8_t*>(&scores), sizeof(scores));
      f.close();
    }
    dirty = false;
  }

  void openLesson(int idx) {
    lessonIdx = std::clamp(idx, 0, t7::LESSON_COUNT - 1);
    pageIdx = 0;
    screen = Screen::LessonSummary;
    fullRefresh = true;
  }

  void startPractice() {
    stepIdx = 0;
    rightCount = 0;
    makeExercise();
    screen = Screen::Exercise;
    fullRefresh = true;
  }

  void makeExercise() {
    const auto& les = t7::lesson(lessonIdx);
    const auto& st = les.steps[std::clamp(stepIdx, 0, les.nSteps - 1)];
    for (int tries = 0; tries < 24; ++tries) {
      std::memset(ex.get(), 0, sizeof(t7::Exercise));
      if (t7::generate(st.kind, st.level, rng, *ex, L_EN)) break;
    }
    hintLevel = 0;
    pickedOpt = -1;
    answered = false;
    showSolution = false;
  }
};

GeometryTutorActivity::GeometryTutorActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("GeometryTutor", renderer, mappedInput) {}

GeometryTutorActivity::~GeometryTutorActivity() = default;

std::unique_ptr<Activity> GeometryTutorActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) GeometryTutorActivity(renderer, mappedInput));
}

void GeometryTutorActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  impl_.reset(new Impl());
  impl_->load();
  requestUpdate();
}

void GeometryTutorActivity::prepareForSleep() {
  if (impl_) impl_->save();
}

void GeometryTutorActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void GeometryTutorActivity::loop() {
  if (!impl_) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (impl_->screen == Screen::List) {
      shelf::leave(renderer, mappedInput);
    } else {
      impl_->screen = Screen::List;
      impl_->fullRefresh = true;
      requestUpdate();
    }
    return;
  }

  if (impl_->screen == Screen::List) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
      impl_->scroll = std::max(0, impl_->scroll - kListRows);
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
      if (impl_->scroll + kListRows < t7::LESSON_COUNT) impl_->scroll += kListRows;
      haptic_feedback::touchAction();
      requestUpdate();
      return;
    }
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    if (impl_->screen == Screen::List) {
      shelf::leave(renderer, mappedInput);
    } else {
      impl_->screen = Screen::List;
      impl_->fullRefresh = true;
      requestUpdate();
    }
    return;
  }

  const auto& les = t7::lesson(impl_->lessonIdx);

  if (impl_->screen == Screen::List) {
    for (int i = 0; i < kListRows && impl_->scroll + i < t7::LESSON_COUNT; ++i) {
      if (inRect(tx, ty, 16, 80 + i * 90, kW - 32, 80)) {
        haptic_feedback::touchAction();
        impl_->openLesson(impl_->scroll + i);
        requestUpdate();
        return;
      }
    }
    if (inRect(tx, ty, 16, 720, 140, 60) && impl_->scroll > 0) {
      impl_->scroll = std::max(0, impl_->scroll - kListRows);
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, kW - 156, 720, 140, 60) && impl_->scroll + kListRows < t7::LESSON_COUNT) {
      impl_->scroll += kListRows;
      haptic_feedback::touchAction();
      requestUpdate();
    }
    return;
  }

  if (impl_->screen == Screen::LessonSummary) {
    if (inRect(tx, ty, 20, 718, 130, 62)) {
      haptic_feedback::touchAction();
      if (impl_->pageIdx > 0) {
        impl_->pageIdx--;
      } else {
        impl_->screen = Screen::List;
      }
      requestUpdate();
    } else if (inRect(tx, ty, 164, 718, 152, 62)) {
      haptic_feedback::touchAction();
      impl_->pageIdx = 0;
      impl_->screen = (les.nExample > 0) ? Screen::LessonExample : Screen::Exercise;
      if (impl_->screen == Screen::Exercise) impl_->startPractice();
      requestUpdate();
    } else if (inRect(tx, ty, 330, 718, 130, 62)) {
      haptic_feedback::touchAction();
      if (impl_->pageIdx + 1 < les.nSummary) {
        impl_->pageIdx++;
      } else {
        impl_->startPractice();
      }
      requestUpdate();
    }
    return;
  }

  if (impl_->screen == Screen::LessonExample) {
    if (inRect(tx, ty, 20, 718, 130, 62)) {
      haptic_feedback::touchAction();
      if (impl_->pageIdx > 0) {
        impl_->pageIdx--;
      } else {
        impl_->pageIdx = 0;
        impl_->screen = Screen::LessonSummary;
      }
      requestUpdate();
    } else if (inRect(tx, ty, 164, 718, 296, 62)) {
      haptic_feedback::touchAction();
      if (impl_->pageIdx + 1 < les.nExample) {
        impl_->pageIdx++;
      } else {
        impl_->startPractice();
      }
      requestUpdate();
    }
    return;
  }

  // Exercise screen
  if (!impl_->answered) {
    for (int i = 0; i < impl_->ex->nopt; ++i) {
      const int bx = (i % 2 == 0) ? 20 : 246;
      const int by = 430 + (i / 2) * 86;
      if (inRect(tx, ty, bx, by, 214, 74)) {
        impl_->pickedOpt = i;
        impl_->answered = true;
        if (i == impl_->ex->correct) {
          impl_->rightCount++;
          const int pct = (impl_->rightCount * 100) / std::max(1, les.nSteps);
          if (les.slot < 32 && pct > impl_->scores.best[les.slot]) {
            impl_->scores.best[les.slot] = static_cast<uint8_t>(pct);
            impl_->dirty = true;
          }
        }
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
    }
    if (inRect(tx, ty, 20, 718, 210, 62) && impl_->hintLevel < 2) {
      impl_->hintLevel++;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 250, 718, 210, 62)) {
      impl_->answered = true;
      impl_->showSolution = true;
      haptic_feedback::touchAction();
      requestUpdate();
    }
  } else {
    if (inRect(tx, ty, 20, 718, 210, 62)) {
      impl_->showSolution = !impl_->showSolution;
      haptic_feedback::touchAction();
      requestUpdate();
    } else if (inRect(tx, ty, 250, 718, 210, 62)) {
      haptic_feedback::touchAction();
      if (impl_->stepIdx + 1 < les.nSteps) {
        impl_->stepIdx++;
        impl_->makeExercise();
      } else {
        impl_->save();
        impl_->screen = Screen::List;
        impl_->fullRefresh = true;
      }
      requestUpdate();
    }
  }
}

void GeometryTutorActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "GEOMETRY TUTOR", false);

  auto drawWrapped = [&](int x, int y, int maxW, int maxY, const char* txt, int fontId) -> int {
    if (!txt || !txt[0]) return y;
    const int lh = renderer.getLineHeight(fontId) + 4;
    char line[112] = {};
    const char* p = txt;
    while (*p && y < maxY) {
      while (*p == ' ') ++p;
      if (!*p) break;
      const char* e = p;
      while (*e && *e != ' ' && *e != '\n') ++e;
      char w[64];
      const size_t wl = std::min<size_t>(sizeof(w) - 1, static_cast<size_t>(e - p));
      std::memcpy(w, p, wl);
      w[wl] = 0;
      char cand[112];
      if (line[0]) std::snprintf(cand, sizeof(cand), "%s %s", line, w);
      else std::snprintf(cand, sizeof(cand), "%s", w);
      if (renderer.getTextWidth(fontId, cand) <= maxW) {
        std::snprintf(line, sizeof(line), "%s", cand);
      } else {
        if (line[0]) {
          renderer.drawText(fontId, x, y, line, true);
          y += lh;
        }
        std::snprintf(line, sizeof(line), "%s", w);
      }
      if (*e == '\n') {
        if (line[0]) renderer.drawText(fontId, x, y, line, true);
        y += lh + 4;
        line[0] = 0;
        p = e + 1;
      } else {
        p = e;
      }
    }
    if (line[0] && y < maxY) {
      renderer.drawText(fontId, x, y, line, true);
      y += lh;
    }
    return y;
  };

  if (impl_->screen == Screen::List) {
    char pg[32];
    std::snprintf(pg, sizeof(pg), "Unit 4-7 Geometry (%d lessons)", t7::LESSON_COUNT);
    renderer.drawText(toybox::kButtonFontId, 18, 66, pg, true);
    for (int i = 0; i < kListRows && impl_->scroll + i < t7::LESSON_COUNT; ++i) {
      const auto& les = t7::lesson(impl_->scroll + i);
      const auto& txt = t7::lessonText(L_EN, les.slot);
      const int y = 96 + i * 86;
      renderer.drawRoundedRect(16, y, kW - 32, 76, 1, 8, true);
      char hdr[80];
      std::snprintf(hdr, sizeof(hdr), "%s  %s", t7::lessonNumber(les.slot), txt.name);
      renderer.drawText(toybox::kUiFontId, 28, y + 12, hdr, true);
      if (les.slot < 32 && impl_->scores.best[les.slot] > 0) {
        char best[24];
        std::snprintf(best, sizeof(best), "Best: %u%%", static_cast<unsigned>(impl_->scores.best[les.slot]));
        renderer.drawText(toybox::kTileFontId, 28, y + 46, best, true);
      } else {
        renderer.drawText(toybox::kTileFontId, 28, y + 46, "Summary + Practice", true);
      }
    }
    if (impl_->scroll > 0) {
      renderer.drawRoundedRect(16, 720, 140, 60, 2, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 52, 720, 60, "PREV", true);
    }
    if (impl_->scroll + kListRows < t7::LESSON_COUNT) {
      renderer.drawRoundedRect(kW - 156, 720, 140, 60, 2, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, kW - 116, 720, 60, "NEXT", true);
    }
  } else if (impl_->screen == Screen::LessonSummary || impl_->screen == Screen::LessonExample) {
    const auto& les = t7::lesson(impl_->lessonIdx);
    const auto& txt = t7::lessonText(L_EN, les.slot);
    const bool isEx = (impl_->screen == Screen::LessonExample);
    const auto& page = isEx ? txt.example[impl_->pageIdx] : txt.summary[impl_->pageIdx];

    char sub[64];
    std::snprintf(sub, sizeof(sub), "%s %s (%s %d/%d)", t7::lessonNumber(les.slot), txt.name,
                  isEx ? "Example" : "Theory", impl_->pageIdx + 1, isEx ? les.nExample : les.nSummary);
    renderer.drawText(toybox::kButtonFontId, 20, 74, sub, true);
    renderer.drawText(toybox::kDisplayFontId, 20, 108, page.title ? page.title : txt.name, true);
    renderer.drawLine(20, 152, kW - 20, 152, true);
    drawWrapped(20, 170, kW - 40, 690, page.body, toybox::kUiFontId);

    renderer.drawRoundedRect(20, 718, 130, 62, 2, 8, true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 54, 718, 62, "BACK", true);
    if (!isEx) {
      renderer.drawRoundedRect(164, 718, 152, 62, 2, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 186, 718, 62, "EXAMPLES", true);
      renderer.fillRoundedRect(330, 718, 130, 62, 8, Black);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 348, 718, 62,
                               (impl_->pageIdx + 1 < les.nSummary) ? "NEXT" : "PRACTICE", false);
    } else {
      renderer.fillRoundedRect(164, 718, 296, 62, 8, Black);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 224, 718, 62,
                               (impl_->pageIdx + 1 < les.nExample) ? "NEXT EXAMPLE" : "START PRACTICE", false);
    }
  } else {
    const auto& les = t7::lesson(impl_->lessonIdx);
    char hdr[48];
    std::snprintf(hdr, sizeof(hdr), "Question %d of %d   Score %d", impl_->stepIdx + 1, les.nSteps, impl_->rightCount);
    renderer.drawText(toybox::kButtonFontId, 20, 74, hdr, true);

    drawWrapped(20, 112, kW - 40, 320, impl_->ex->text, toybox::kUiFontId);

    if (impl_->hintLevel > 0 && !impl_->showSolution) {
      renderer.drawRoundedRect(20, 316, kW - 40, 98, 1, 8, true);
      drawWrapped(30, 326, kW - 60, 410, impl_->ex->clue[impl_->hintLevel - 1], toybox::kTileFontId);
    } else if (impl_->showSolution) {
      renderer.drawRoundedRect(20, 290, kW - 40, 126, 2, 8, true);
      drawWrapped(30, 300, kW - 60, 412, impl_->ex->solution, toybox::kTileFontId);
    }

    for (int i = 0; i < impl_->ex->nopt; ++i) {
      const int bx = (i % 2 == 0) ? 20 : 246;
      const int by = 430 + (i / 2) * 86;
      const bool isCorrect = (i == impl_->ex->correct);
      const bool isPicked = (i == impl_->pickedOpt);
      if (impl_->answered && isCorrect) {
        renderer.fillRoundedRect(bx, by, 214, 74, 10, Black);
      } else {
        renderer.drawRoundedRect(bx, by, 214, 74, isPicked ? 3 : 2, 10, true);
      }
      const int lw = renderer.getTextWidth(toybox::kUiFontId, impl_->ex->opt[i]);
      toybox::drawCapsCentered(renderer, toybox::kUiFontId, bx + (214 - lw) / 2, by, 74, impl_->ex->opt[i],
                               !(impl_->answered && isCorrect));
    }

    if (impl_->answered && impl_->pickedOpt >= 0 && impl_->pickedOpt != impl_->ex->correct &&
        impl_->ex->why[impl_->pickedOpt][0]) {
      drawWrapped(20, 616, kW - 40, 706, impl_->ex->why[impl_->pickedOpt], toybox::kTileFontId);
    }

    if (!impl_->answered) {
      renderer.drawRoundedRect(20, 718, 210, 62, 2, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 86, 718, 62, "HINT", true);
      renderer.drawRoundedRect(250, 718, 210, 62, 2, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 304, 718, 62, "GIVE UP", true);
    } else {
      renderer.drawRoundedRect(20, 718, 210, 62, 2, 8, true);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 68, 718, 62, "SOLUTION", true);
      renderer.fillRoundedRect(250, 718, 210, 62, 8, Black);
      toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 304, 718, 62,
                               (impl_->stepIdx + 1 < les.nSteps) ? "NEXT Q" : "FINISH", false);
    }
  }

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
