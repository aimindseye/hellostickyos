// Ported from Sticky Lotus (https://github.com/inkOne/sticky-lotus)
// Copyright (c) 2026 ink — MIT License
#include "StickyLotusActivity.h"

#include <Arduino.h>
#include <BatteryMonitor.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/ToyboxFonts.h"
#include "sticky_lotus/app/Application.h"
#include "sticky_lotus/input/InputProvider.h"
#include "sticky_lotus/ui/Canvas.h"

namespace {

constexpr char kTag[] = "StickyLotus";
constexpr char kProfilePath[] = "/.crosspoint/stickylotus-profiles.bin";
constexpr char kSnapshotPath[] = "/.crosspoint/stickylotus-state.bin";

using sticky_lotus::input::GestureEvent;
using sticky_lotus::input::InputFrame;
using sticky_lotus::input::InputProvider;
using sticky_lotus::input::TouchGesture;
using sticky_lotus::ui::Ink;
using sticky_lotus::ui::Point;
using sticky_lotus::ui::Rect;
using sticky_lotus::ui::TextAlignment;

Color toGfxColor(Ink ink) {
  switch (ink) {
    case Ink::White:
      return Color::White;
    case Ink::LightGray:
      return Color::LightGray;
    case Ink::DarkGray:
      return Color::DarkGray;
    case Ink::Black:
      return Color::Black;
  }
  return Color::Black;
}

class CrossNextLotusCanvas final : public sticky_lotus::ui::Canvas {
 public:
  explicit CrossNextLotusCanvas(GfxRenderer& renderer) : renderer_(renderer) {}

  void beginFrame() override { begun_ = true; }
  void endFrame() override { begun_ = false; }

  void clear(Ink ink) override {
    if (ink == Ink::White) {
      renderer_.clearScreen(0xFF);
    } else if (ink == Ink::Black) {
      renderer_.clearScreen(0x00);
    } else {
      renderer_.fillRectDither(0, 0, renderer_.getScreenWidth(), renderer_.getScreenHeight(), toGfxColor(ink));
    }
    dirty_ = true;
  }

  void fillRect(const Rect& area, Ink ink) override {
    const int x = static_cast<int>(std::lround(area.x));
    const int y = static_cast<int>(std::lround(area.y));
    const int w = static_cast<int>(std::lround(area.width));
    const int h = static_cast<int>(std::lround(area.height));
    if (w <= 0 || h <= 0) return;
    if (ink == Ink::LightGray || ink == Ink::DarkGray) {
      renderer_.fillRectDither(x, y, w, h, toGfxColor(ink));
    } else {
      renderer_.fillRect(x, y, w, h, ink == Ink::Black);
    }
    dirty_ = true;
  }

  void drawRect(const Rect& area, float thickness, Ink ink) override {
    const int x = static_cast<int>(std::lround(area.x));
    const int y = static_cast<int>(std::lround(area.y));
    const int w = static_cast<int>(std::lround(area.width));
    const int h = static_cast<int>(std::lround(area.height));
    const int lw = std::max(1, static_cast<int>(std::lround(thickness)));
    if (w <= 0 || h <= 0) return;
    renderer_.drawRect(x, y, w, h, lw, ink != Ink::White);
    dirty_ = true;
  }

  void fillRoundedRect(const Rect& rect, float radius, Ink ink) override {
    const int x = static_cast<int>(std::lround(rect.x));
    const int y = static_cast<int>(std::lround(rect.y));
    const int w = static_cast<int>(std::lround(rect.width));
    const int h = static_cast<int>(std::lround(rect.height));
    const int r = std::max(0, static_cast<int>(std::lround(radius)));
    if (w <= 0 || h <= 0) return;
    renderer_.fillRoundedRect(x, y, w, h, r, toGfxColor(ink));
    dirty_ = true;
  }

  void drawRoundedRect(const Rect& rect, float radius, float thickness, Ink ink) override {
    const int x = static_cast<int>(std::lround(rect.x));
    const int y = static_cast<int>(std::lround(rect.y));
    const int w = static_cast<int>(std::lround(rect.width));
    const int h = static_cast<int>(std::lround(rect.height));
    const int r = std::max(0, static_cast<int>(std::lround(radius)));
    const int lw = std::max(1, static_cast<int>(std::lround(thickness)));
    if (w <= 0 || h <= 0) return;
    renderer_.drawRoundedRect(x, y, w, h, lw, r, ink != Ink::White);
    dirty_ = true;
  }

  void drawLine(Point start, Point end, float thickness, Ink ink) override {
    const int x0 = static_cast<int>(std::lround(start.x));
    const int y0 = static_cast<int>(std::lround(start.y));
    const int x1 = static_cast<int>(std::lround(end.x));
    const int y1 = static_cast<int>(std::lround(end.y));
    const int lw = std::max(1, static_cast<int>(std::lround(thickness)));
    renderer_.drawLine(x0, y0, x1, y1, lw, ink != Ink::White);
    dirty_ = true;
  }

  void fillCircle(Point center, float radius, Ink ink) override {
    const int cx = static_cast<int>(std::lround(center.x));
    const int cy = static_cast<int>(std::lround(center.y));
    const int r = std::max(1, static_cast<int>(std::lround(radius)));
    renderer_.fillRoundedRect(cx - r, cy - r, r * 2, r * 2, r, toGfxColor(ink));
    dirty_ = true;
  }

  void drawCircle(Point center, float radius, float thickness, Ink ink) override {
    const int cx = static_cast<int>(std::lround(center.x));
    const int cy = static_cast<int>(std::lround(center.y));
    const int r = std::max(1, static_cast<int>(std::lround(radius)));
    const int lw = std::max(1, static_cast<int>(std::lround(thickness)));
    renderer_.drawRoundedRect(cx - r, cy - r, r * 2, r * 2, lw, r, ink != Ink::White);
    dirty_ = true;
  }

  void drawText(std::string_view text, const Rect& area, int fontSize, Ink ink, TextAlignment alignment,
                float rotationDegrees) override {
    if (text.empty()) return;
    std::string str(text);

    int fontId = toybox::kUiFontId;
    uint16_t scale = 256;
    if (fontSize <= 18) {
      fontId = toybox::kTileFontId;
    } else if (fontSize <= 24) {
      fontId = toybox::kButtonFontId;
    } else if (fontSize <= 34) {
      fontId = toybox::kUiFontId;
    } else if (fontSize <= 50) {
      fontId = toybox::kDisplayFontId;
    } else if (fontSize <= 80) {
      fontId = toybox::kLargeFontId;
    } else if (fontSize <= 110) {
      fontId = toybox::kHugeFontId;
    } else {
      fontId = toybox::kHugeFontId;
      scale = 384;  // 1.5x of toybox_64 for giant 40-life readout
    }

    const bool black = (ink != Ink::White);
    const bool upsideDown = (rotationDegrees > 90.0F && rotationDegrees < 270.0F);
    const GfxRenderer::Orientation prev = renderer_.getOrientation();

    float ax = area.x;
    float ay = area.y;
    if (upsideDown) {
      renderer_.setOrientation(GfxRenderer::Orientation::LandscapeClockwise);
      ax = 800.0F - (area.x + area.width);
      ay = 480.0F - (area.y + area.height);
    }

    const auto bounds = renderer_.getTextBounds(fontId, str.c_str());
    const int tw = (bounds.width * static_cast<int>(scale)) / 256;
    const int th = (bounds.height * static_cast<int>(scale)) / 256;
    const int tleft = (bounds.left * static_cast<int>(scale)) / 256;
    const int ttop = (bounds.top * static_cast<int>(scale)) / 256;

    int x = static_cast<int>(std::lround(ax)) - tleft;
    if (alignment == TextAlignment::Center) {
      x = static_cast<int>(std::lround(ax + (area.width - tw) * 0.5F)) - tleft;
    } else if (alignment == TextAlignment::Right) {
      x = static_cast<int>(std::lround(ax + area.width - tw)) - tleft;
    }
    const int y = static_cast<int>(std::lround(ay + (area.height - th) * 0.5F)) - ttop;

    if (scale == 256) {
      renderer_.drawText(fontId, x, y, str.c_str(), black);
    } else {
      renderer_.drawTextScaledBw(fontId, x, y, str.c_str(), scale, black);
    }

    if (upsideDown) {
      renderer_.setOrientation(prev);
    }
    dirty_ = true;
  }

  void invalidate(const Rect&) override { dirty_ = true; }
  void flush() override {
    if (dirty_) {
      pendingRender_ = true;
      pendingFull_ = false;
    }
  }
  void flushImmediately() override {
    if (dirty_) {
      pendingRender_ = true;
      pendingFull_ = true;
    }
  }

  void drawMonochromeBitmap(const std::uint8_t* bitmap, int bitmapWidth, int bitmapHeight, int bytesPerRow,
                            const Rect& targetArea, float rotationDegrees) override {
    if (!bitmap || bitmapWidth <= 0 || bitmapHeight <= 0) return;
    const bool upsideDown = (rotationDegrees > 90.0F && rotationDegrees < 270.0F);
    const int tx = static_cast<int>(std::lround(targetArea.x));
    const int ty = static_cast<int>(std::lround(targetArea.y));
    const int tw = std::max(1, static_cast<int>(std::lround(targetArea.width)));
    const int th = std::max(1, static_cast<int>(std::lround(targetArea.height)));

    for (int dy = 0; dy < th; ++dy) {
      const int sy = (dy * bitmapHeight) / th;
      const int srcY = upsideDown ? (bitmapHeight - 1 - sy) : sy;
      for (int dx = 0; dx < tw; ++dx) {
        const int sx = (dx * bitmapWidth) / tw;
        const int srcX = upsideDown ? (bitmapWidth - 1 - sx) : sx;
        const uint8_t byte = bitmap[srcY * bytesPerRow + (srcX >> 3)];
        const bool isWhite = (byte & (0x80u >> (srcX & 7))) != 0;
        if (!isWhite) {
          renderer_.drawPixel(tx + dx, ty + dy, true);
        }
      }
    }
    dirty_ = true;
  }

  bool consumePendingRender(bool& full) {
    if (!pendingRender_) return false;
    pendingRender_ = false;
    full = pendingFull_;
    pendingFull_ = false;
    dirty_ = false;
    return true;
  }

  void forceFullNext() {
    pendingRender_ = true;
    pendingFull_ = true;
    dirty_ = true;
  }

 private:
  GfxRenderer& renderer_;
  bool begun_ = false;
  bool dirty_ = false;
  bool pendingRender_ = false;
  bool pendingFull_ = false;
};

class CrossNextLotusInput final : public InputProvider {
 public:
  InputFrame nextFrame{};

  InputFrame poll() override {
    InputFrame out = nextFrame;
    nextFrame = InputFrame{};
    return out;
  }

  void setSoundEnabled(bool enabled) override { soundEnabled_ = enabled; }
  bool soundEnabled() const { return soundEnabled_; }

 private:
  bool soundEnabled_ = true;
};

}  // namespace

struct StickyLotusActivity::Impl {
  CrossNextLotusCanvas canvas;
  CrossNextLotusInput input;
  sticky_lotus::app::Application app;
  uint32_t lastBatteryMs = 0;
  bool firstDraw = true;
  bool pendingFull = true;

  explicit Impl(GfxRenderer& renderer) : canvas(renderer), app(canvas, input) {}
};

StickyLotusActivity::StickyLotusActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("StickyLotus", renderer, mappedInput) {}

StickyLotusActivity::~StickyLotusActivity() {
  renderer.setOrientation(savedOrientation_);
}

std::unique_ptr<Activity> StickyLotusActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<StickyLotusActivity>(renderer, mappedInput);
}

void StickyLotusActivity::onEnter() {
  Activity::onEnter();
  mappedInput.setEdgeBackEnabled(true);
  toybox::ensureFonts(renderer);
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::LandscapeCounterClockwise);

  impl_ = makeUniqueNoThrow<Impl>(renderer);
  if (!impl_) {
    LOG_ERR(kTag, "OOM creating StickyLotus Impl");
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (Storage.exists(kProfilePath)) {
    sticky_lotus::ProfileSnapshot prof{};
    HalFile f;
    if (Storage.openFileForRead(kTag, kProfilePath, f) &&
        f.read(reinterpret_cast<uint8_t*>(&prof), sizeof(prof)) == sizeof(prof)) {
      impl_->app.restoreProfiles(prof);
    }
  }
  if (Storage.exists(kSnapshotPath)) {
    sticky_lotus::GameSnapshot snap{};
    HalFile f;
    if (Storage.openFileForRead(kTag, kSnapshotPath, f) &&
        f.read(reinterpret_cast<uint8_t*>(&snap), sizeof(snap)) == sizeof(snap)) {
      impl_->app.restoreGameSnapshot(snap);
    }
  }

  static const BatteryMonitor battery;
  const auto bst = battery.readStatus();
  impl_->app.setBatteryStatus(bst.percentageKnown ? static_cast<int>(bst.percentage) : -1, bst.charging);
  impl_->lastBatteryMs = millis();
  impl_->firstDraw = true;
  impl_->pendingFull = true;
  requestUpdate();
}

void StickyLotusActivity::prepareForSleep() {
  if (!impl_) return;
  const auto prof = impl_->app.profileSnapshot();
  HalFile pf;
  if (Storage.openFileForWrite(kTag, kProfilePath, pf)) {
    pf.write(reinterpret_cast<const uint8_t*>(&prof), sizeof(prof));
    pf.close();
  }
  const auto snap = impl_->app.createGameSnapshot();
  HalFile sf;
  if (Storage.openFileForWrite(kTag, kSnapshotPath, sf)) {
    sf.write(reinterpret_cast<const uint8_t*>(&snap), sizeof(snap));
    sf.close();
  }
}

void StickyLotusActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void StickyLotusActivity::loop() {
  if (!impl_) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  const uint32_t now = millis();
  if (now - impl_->lastBatteryMs >= 30000) {
    impl_->lastBatteryMs = now;
    static const BatteryMonitor battery;
  const auto bst = battery.readStatus();
    impl_->app.setBatteryStatus(bst.percentageKnown ? static_cast<int>(bst.percentage) : -1, bst.charging);
  }

  InputFrame frame{};
  bool anyInput = false;

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    frame.buttons.leftPressed = true;
    anyInput = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    frame.buttons.rightPressed = true;
    anyInput = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    frame.dicePressed = true;
    anyInput = true;
  }
  if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, 500)) {
    frame.diceSelectorPressed = true;
    anyInput = true;
  }

  const auto swipe = mappedInput.wasSwipe();
  int tx = 0, ty = 0;
  if (swipe != MappedInputManager::SwipeDir::None) {
    int sx = 400, sy = 240, ex = 400, ey = 240;
    if (mappedInput.wasScreenTouchDown(tx, ty)) {
      sx = tx;
      sy = ty;
    }
    if (swipe == MappedInputManager::SwipeDir::Left) {
      frame.gesture.gesture = TouchGesture::SwipeLeft;
      ex = sx - 120;
    } else if (swipe == MappedInputManager::SwipeDir::Right) {
      frame.gesture.gesture = TouchGesture::SwipeRight;
      ex = sx + 120;
    } else if (swipe == MappedInputManager::SwipeDir::Up) {
      frame.gesture.gesture = TouchGesture::SwipeUp;
      ey = sy - 120;
    } else if (swipe == MappedInputManager::SwipeDir::Down) {
      frame.gesture.gesture = TouchGesture::SwipeDown;
      ey = sy + 120;
    }
    frame.gesture.startPosition = {static_cast<float>(sx), static_cast<float>(sy)};
    frame.gesture.endPosition = {static_cast<float>(ex), static_cast<float>(ey)};
    anyInput = true;
  } else if (mappedInput.wasScreenLongPress(tx, ty)) {
    frame.gesture.gesture = TouchGesture::LongPress;
    frame.gesture.startPosition = {static_cast<float>(tx), static_cast<float>(ty)};
    frame.gesture.endPosition = frame.gesture.startPosition;
    anyInput = true;
  } else if (mappedInput.wasScreenTapped(tx, ty)) {
    // Top-left back tap exit when on settings/menu or header? Keep Sticky Lotus touch inside!
    frame.gesture.gesture = mappedInput.tapWasHeldLong() ? TouchGesture::LongPress : TouchGesture::Tap;
    frame.gesture.startPosition = {static_cast<float>(tx), static_cast<float>(ty)};
    frame.gesture.endPosition = frame.gesture.startPosition;
    anyInput = true;
  }

  if (anyInput) {
    if (impl_->input.soundEnabled()) haptic_feedback::touchAction();
    impl_->input.nextFrame = frame;
    impl_->app.tick();
  } else {
    impl_->app.checkTimeouts();
  }

  if (impl_->app.profilesDirty()) {
    const auto prof = impl_->app.profileSnapshot();
    HalFile pf;
    if (Storage.openFileForWrite(kTag, kProfilePath, pf)) {
      pf.write(reinterpret_cast<const uint8_t*>(&prof), sizeof(prof));
      pf.close();
    }
    impl_->app.profilesSaved();
  }

  bool full = false;
  if (impl_->canvas.consumePendingRender(full)) {
    impl_->pendingFull = full;
    requestUpdate();
  }
}

void StickyLotusActivity::render(RenderLock&&) {
  if (!impl_) return;
  if (impl_->firstDraw) {
    impl_->firstDraw = false;
    impl_->app.draw();
  }
  const bool full = impl_->pendingFull;
  impl_->pendingFull = false;
  renderer.displayBuffer(full ? HalDisplay::FULL_REFRESH : HalDisplay::FAST_REFRESH);
}
