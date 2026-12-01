// Ported from Sticky Handwriting Pad (https://github.com/limengdu/reterminal_sticky_handwriting_pad)
// Copyright (c) 2026 limengdu — MIT License
#include "HandwritingActivity.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <esp_heap_caps.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/ToyboxFonts.h"
#include "canvas.h"
#include "handwrite_brush.h"

namespace {

constexpr char kTag[] = "Handwriting";
constexpr int kW = 480;
constexpr int kH = 800;
constexpr int kTopBarH = 56;
constexpr int kDockY = 724;
constexpr int kDockH = kH - kDockY;
constexpr int kMaxPages = 20;
constexpr int kUndoDepth = 8;
constexpr size_t kPageBytes = (kW / 4) * kH;  // 96000 bytes (2bpp)

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

uint8_t* allocPageBuf() {
  void* p = heap_caps_malloc(kPageBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = std::malloc(kPageBytes);
  return reinterpret_cast<uint8_t*>(p);
}

}  // namespace

struct HandwritingActivity::Impl {
  uint8_t* pageBuf = nullptr;
  std::unique_ptr<Canvas> canvas;
  PenSettings pen;
  BrushStroke stroke;
  bool drawing = false;
  bool dirtyPage = false;
  bool clearArmed = false;
  bool fullRefresh = true;
  bool needsRender = true;
  int page = 0;

  std::vector<uint8_t*> undoStack;
  std::vector<uint8_t*> redoStack;

  ~Impl() {
    clearHistory();
    if (pageBuf) {
      std::free(pageBuf);
      pageBuf = nullptr;
    }
  }

  void clearHistory() {
    for (auto* p : undoStack) std::free(p);
    for (auto* p : redoStack) std::free(p);
    undoStack.clear();
    redoStack.clear();
  }

  void pushUndoSnapshot() {
    if (!pageBuf) return;
    for (auto* p : redoStack) std::free(p);
    redoStack.clear();
    if (static_cast<int>(undoStack.size()) >= kUndoDepth) {
      std::free(undoStack.front());
      undoStack.erase(undoStack.begin());
    }
    if (uint8_t* snap = allocPageBuf()) {
      std::memcpy(snap, pageBuf, kPageBytes);
      undoStack.push_back(snap);
    }
  }

  bool undo() {
    if (undoStack.empty() || !pageBuf) return false;
    if (uint8_t* cur = allocPageBuf()) {
      std::memcpy(cur, pageBuf, kPageBytes);
      redoStack.push_back(cur);
    }
    uint8_t* prev = undoStack.back();
    undoStack.pop_back();
    std::memcpy(pageBuf, prev, kPageBytes);
    std::free(prev);
    dirtyPage = true;
    return true;
  }

  bool redo() {
    if (redoStack.empty() || !pageBuf) return false;
    if (uint8_t* cur = allocPageBuf()) {
      std::memcpy(cur, pageBuf, kPageBytes);
      undoStack.push_back(cur);
    }
    uint8_t* next = redoStack.back();
    redoStack.pop_back();
    std::memcpy(pageBuf, next, kPageBytes);
    std::free(next);
    dirtyPage = true;
    return true;
  }

  void saveCurrentPage() {
    if (!dirtyPage || !pageBuf || !Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    Storage.ensureDirectoryExists("/.crosspoint/handwrite");
    char path[64];
    std::snprintf(path, sizeof(path), "/.crosspoint/handwrite/page_%d.raw", page);
    HalFile f;
    if (Storage.openFileForWrite(kTag, path, f)) {
      f.write(pageBuf, kPageBytes);
      f.close();
    }
    dirtyPage = false;
  }

  void loadPage(int newPage) {
    if (newPage < 0) newPage = 0;
    if (newPage >= kMaxPages) newPage = kMaxPages - 1;
    if (dirtyPage) saveCurrentPage();
    page = newPage;
    clearHistory();
    if (canvas) canvas->clear(GrayLevel::White);
    char path[64];
    std::snprintf(path, sizeof(path), "/.crosspoint/handwrite/page_%d.raw", page);
    HalFile f;
    if (pageBuf && Storage.openFileForRead(kTag, path, f)) {
      if (f.size() == kPageBytes) {
        f.read(pageBuf, kPageBytes);
      }
      f.close();
    }
    dirtyPage = false;
    clearArmed = false;
    fullRefresh = true;
    needsRender = true;
  }
};

HandwritingActivity::HandwritingActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Handwriting", renderer, mappedInput) {}

HandwritingActivity::~HandwritingActivity() = default;

std::unique_ptr<Activity> HandwritingActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) HandwritingActivity(renderer, mappedInput));
}

void HandwritingActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);

  impl_.reset(new Impl());
  impl_->pageBuf = allocPageBuf();
  if (impl_->pageBuf) {
    impl_->canvas.reset(new Canvas(kW, kH, impl_->pageBuf, kPageBytes));
    impl_->canvas->set_rotation(CanvasRotation::Deg0);
    impl_->loadPage(0);
  }
  requestUpdate();
}

void HandwritingActivity::prepareForSleep() {
  if (impl_) impl_->saveCurrentPage();
}

void HandwritingActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void HandwritingActivity::loop() {
  if (!impl_ || !impl_->canvas) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->loadPage((impl_->page + kMaxPages - 1) % kMaxPages);
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->loadPage((impl_->page + 1) % kMaxPages);
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    impl_->fullRefresh = true;
    requestUpdate();
    return;
  }

  const BrushClip clip{0, kTopBarH, kW, kDockY, 0, 0, 0, 0};
  int tx = 0, ty = 0;

  if (mappedInput.isScreenTouchHeld(tx, ty)) {
    if (!impl_->drawing && ty >= kTopBarH && ty < kDockY) {
      impl_->clearArmed = false;
      impl_->pushUndoSnapshot();
      impl_->drawing = true;
      impl_->stroke.begin(*impl_->canvas, impl_->pen, clip, tx, ty, millis());
      impl_->dirtyPage = true;
      impl_->needsRender = true;
      requestUpdate();
    } else if (impl_->drawing) {
      impl_->stroke.extend(tx, std::clamp(ty, kTopBarH, kDockY - 1), millis());
      impl_->dirtyPage = true;
      impl_->needsRender = true;
      requestUpdate();
    }
    return;
  }

  if (impl_->drawing) {
    impl_->drawing = false;
    requestUpdate();
  }

  if (mappedInput.wasScreenTapped(tx, ty)) {
    // Top bar controls
    if (inRect(tx, ty, 0, 0, 82, kTopBarH)) {
      haptic_feedback::touchAction();
      shelf::leave(renderer, mappedInput);
      return;
    }
    if (inRect(tx, ty, 84, 0, 52, kTopBarH)) {
      haptic_feedback::touchAction();
      impl_->loadPage((impl_->page + kMaxPages - 1) % kMaxPages);
      requestUpdate();
      return;
    }
    if (inRect(tx, ty, 198, 0, 52, kTopBarH)) {
      haptic_feedback::touchAction();
      impl_->loadPage((impl_->page + 1) % kMaxPages);
      requestUpdate();
      return;
    }
    if (inRect(tx, ty, 270, 0, 96, kTopBarH)) {
      if (impl_->undo()) {
        haptic_feedback::touchAction();
        requestUpdate();
      }
      return;
    }
    if (inRect(tx, ty, 372, 0, 96, kTopBarH)) {
      if (impl_->redo()) {
        haptic_feedback::touchAction();
        requestUpdate();
      }
      return;
    }

    // Bottom dock toolbar
    if (ty >= kDockY) {
      if (inRect(tx, ty, 10, kDockY + 10, 124, 54)) {
        impl_->pen.style = static_cast<PenStyle>((static_cast<int>(impl_->pen.style) + 1) % kPenStyleCount);
        impl_->clearArmed = false;
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
      if (inRect(tx, ty, 142, kDockY + 10, 114, 54)) {
        impl_->pen.size = static_cast<uint8_t>((impl_->pen.size + 1) % kPenSizeCount);
        impl_->clearArmed = false;
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
      if (inRect(tx, ty, 264, kDockY + 10, 96, 54)) {
        impl_->pen.color = (impl_->pen.color == GrayLevel::Black) ? GrayLevel::DarkGray : GrayLevel::Black;
        impl_->clearArmed = false;
        haptic_feedback::touchAction();
        requestUpdate();
        return;
      }
      if (inRect(tx, ty, 368, kDockY + 10, 102, 54)) {
        haptic_feedback::touchAction();
        if (!impl_->clearArmed) {
          impl_->clearArmed = true;
        } else {
          impl_->pushUndoSnapshot();
          impl_->canvas->clear(GrayLevel::White);
          impl_->dirtyPage = true;
          impl_->clearArmed = false;
          impl_->fullRefresh = true;
        }
        requestUpdate();
        return;
      }
    }
  }
}

void HandwritingActivity::render(RenderLock&&) {
  if (!impl_ || !impl_->canvas) return;
  renderer.clearScreen();

  // Blit canvas ink region [kTopBarH .. kDockY)
  for (int y = kTopBarH; y < kDockY; ++y) {
    for (int x = 0; x < kW; ++x) {
      const GrayLevel g = impl_->canvas->pixel_at(x, y);
      if (g == GrayLevel::Black) {
        renderer.drawPixel(x, y, true);
      } else if (g == GrayLevel::DarkGray) {
        if (((x + y) & 1) == 0) renderer.drawPixel(x, y, true);
      } else if (g == GrayLevel::LightGray) {
        if ((x & 1) == 0 && (y & 1) == 0) renderer.drawPixel(x, y, true);
      }
    }
  }

  // Subtle dot grid guides (every 32 px) so blank sheet looks great if untouched? No, keep pure paper!

  // Top bar
  renderer.fillRect(0, 0, kW, kTopBarH, false);
  renderer.drawLine(0, kTopBarH - 1, kW, kTopBarH - 1, true);
  renderer.drawRect(10, 10, 68, 36, true);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 20, 10, 36, "BACK", true);

  renderer.drawRect(86, 10, 44, 36, true);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 102, 10, 36, "<", true);

  char pg[16];
  std::snprintf(pg, sizeof(pg), "%d/%d", impl_->page + 1, kMaxPages);
  const int pw = renderer.getTextWidth(toybox::kButtonFontId, pg);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 134 + (62 - pw) / 2, 10, 36, pg, true);

  renderer.drawRect(198, 10, 44, 36, true);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 214, 10, 36, ">", true);

  const bool canUndo = !impl_->undoStack.empty();
  const bool canRedo = !impl_->redoStack.empty();
  renderer.drawRect(270, 10, 96, 36, canUndo);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 290, 10, 36, "UNDO", canUndo);
  renderer.drawRect(374, 10, 96, 36, canRedo);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 396, 10, 36, "REDO", canRedo);

  // Bottom dock toolbar
  renderer.fillRect(0, kDockY, kW, kDockH, false);
  renderer.drawLine(0, kDockY, kW, kDockY, true);

  renderer.drawRoundedRect(10, kDockY + 10, 124, 54, 2, 8, true);
  const char* slbl = pen_style_label(impl_->pen.style);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 10 + (124 - renderer.getTextWidth(toybox::kButtonFontId, slbl)) / 2,
                           kDockY + 10, 54, slbl, true);

  renderer.drawRoundedRect(142, kDockY + 10, 114, 54, 2, 8, true);
  char szBuf[16];
  std::snprintf(szBuf, sizeof(szBuf), "SZ %d", static_cast<int>(impl_->pen.size) + 1);
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 142 + (114 - renderer.getTextWidth(toybox::kButtonFontId, szBuf)) / 2,
                           kDockY + 10, 54, szBuf, true);

  const bool isGray = (impl_->pen.color != GrayLevel::Black);
  renderer.drawRoundedRect(264, kDockY + 10, 96, 54, 2, 8, true);
  const char* clbl = isGray ? "GRAY" : "INK";
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 264 + (96 - renderer.getTextWidth(toybox::kButtonFontId, clbl)) / 2,
                           kDockY + 10, 54, clbl, true);

  if (impl_->clearArmed) {
    renderer.fillRoundedRect(368, kDockY + 10, 102, 54, 8, Black);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 368 + (102 - renderer.getTextWidth(toybox::kButtonFontId, "SURE?")) / 2,
                             kDockY + 10, 54, "SURE?", false);
  } else {
    renderer.drawRoundedRect(368, kDockY + 10, 102, 54, 2, 8, true);
    toybox::drawCapsCentered(renderer, toybox::kButtonFontId, 368 + (102 - renderer.getTextWidth(toybox::kButtonFontId, "CLEAR")) / 2,
                             kDockY + 10, 54, "CLEAR", true);
  }

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
