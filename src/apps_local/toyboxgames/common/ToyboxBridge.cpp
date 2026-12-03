// Shared CrossNext <-> Toybox ToolsCanvas/ToolsHost bridge for ported Toybox games & tools.
// Original Toybox engine: https://github.com/z4b333/sticky-toybox (MIT License)
#include "ToyboxBridge.h"

#include "hellosticky/hk_game_ui.h"

#include <Arduino.h>
#include <BatteryMonitor.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <HalTiltSensor.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../../HapticFeedback.h"
#include "../../../MappedInputManager.h"
#include "../../Shelf.h"
#include "../../ui/PixelMenuTheme.h"
#include "../../../components/icons/readerToolbarIcons.h"
#include "Preferences.h"
#include "chrome.h"
#include "tools/tools_ui.h"

namespace toyboxport {
namespace {
static_assert(TOPBAR_H == cds::kHeaderVisibleHeight);

int fontForSize(TSize sz) {
  switch (sz) {
    case TS_SMALL:
      return toybox::kTileFontId;
    case TS_MED:
      return toybox::kUiFontId;
    case TS_LARGE:
      return toybox::kDisplayFontId;
    case TS_HUGE:
      return toybox::kLargeFontId;
  }
  return toybox::kUiFontId;
}

class CrossNextCanvas : public ToolsCanvas {
 public:
  explicit CrossNextCanvas(GfxRenderer& renderer) : renderer_(renderer) {}

  int width() const override { return renderer_.getScreenWidth(); }
  int height() const override { return renderer_.getScreenHeight(); }

  void clear() override { renderer_.clearScreen(); }

  void fillRect(int x, int y, int w, int h, bool black) override {
    if (w <= 0 || h <= 0) return;
    renderer_.fillRect(x, y, w, h, black);
  }

  void drawRect(int x, int y, int w, int h, int thickness, bool black) override {
    if (w <= 0 || h <= 0 || thickness <= 0) return;
    if (thickness * 2 >= w || thickness * 2 >= h) {
      renderer_.fillRect(x, y, w, h, black);
      return;
    }
    renderer_.fillRect(x, y, w, thickness, black);
    renderer_.fillRect(x, y + h - thickness, w, thickness, black);
    renderer_.fillRect(x, y + thickness, thickness, h - 2 * thickness, black);
    renderer_.fillRect(x + w - thickness, y + thickness, thickness, h - 2 * thickness, black);
  }

  void drawLine(int x0, int y0, int x1, int y1, int thickness, bool black) override {
    renderer_.drawLine(x0, y0, x1, y1, thickness <= 1 ? 1 : thickness, black);
  }

  void fillCircle(int cx, int cy, int r, bool black) override {
    if (r <= 0) {
      if (r == 0) renderer_.drawPixel(cx, cy, black);
      return;
    }
    const int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
      const int dx = static_cast<int>(std::sqrt(static_cast<double>(r2 - dy * dy)));
      renderer_.fillRect(cx - dx, cy + dy, 2 * dx + 1, 1, black);
    }
  }

  void drawCircle(int cx, int cy, int r, int thickness, bool black) override {
    if (r <= 0 || thickness <= 0) return;
    if (thickness >= r) {
      fillCircle(cx, cy, r, black);
      return;
    }
    const int ro2 = r * r;
    const int ri = r - thickness;
    const int ri2 = ri * ri;
    for (int dy = -r; dy <= r; ++dy) {
      const int xo = static_cast<int>(std::sqrt(static_cast<double>(ro2 - dy * dy)));
      if (dy * dy >= ri2) {
        renderer_.fillRect(cx - xo, cy + dy, 2 * xo + 1, 1, black);
      } else {
        const int xi = static_cast<int>(std::sqrt(static_cast<double>(ri2 - dy * dy)));
        const int w = xo - xi;
        if (w > 0) {
          renderer_.fillRect(cx - xo, cy + dy, w, 1, black);
          renderer_.fillRect(cx + xi + 1, cy + dy, w, 1, black);
        }
      }
    }
  }

  void fade() override { renderer_.fillRectDither(0, 0, width(), height(), LightGray); }

  void text(int x, int y, const char* s, TSize sz, bool black, bool bold = false, bool ital = false) override {
    (void)ital;
    if (!s || !s[0]) return;
    renderer_.drawText(fontForSize(sz), x, y, s, black, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }

  int textWidth(const char* s, TSize sz, bool bold = false, bool ital = false) const override {
    (void)ital;
    if (!s || !s[0]) return 0;
    return renderer_.getTextWidth(fontForSize(sz), s, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }

  int textHeight(TSize sz) const override { return renderer_.getLineHeight(fontForSize(sz)); }

  void textPad(const char* s, TSize sz, int& left, int& right, int& top, int& bottom) const override {
    (void)s;
    left = right = 0;
    const int fid = fontForSize(sz);
    const auto m = toybox::metricsFor(fid);
    const int lh = renderer_.getLineHeight(fid);
    if (m.capHeight > 0 && m.ascender > 0) {
      top = m.ascender - m.capTop;
      bottom = lh - m.ascender;
    } else {
      top = bottom = 0;
    }
  }

 private:
  GfxRenderer& renderer_;
};

class CrossNextHost : public ToolsHost {
 public:
  CrossNextHost(Activity& owner, GfxRenderer& renderer, MappedInputManager& mappedInput, ToyboxSdPreferences& prefs)
      : owner_(owner), renderer_(renderer), mappedInput_(mappedInput), prefs_(prefs), canvas_(renderer) {}

  ToolsCanvas& canvas() override { return canvas_; }
  ToyboxSdPreferences& prefs() override { return prefs_; }

  void refresh(bool full = false) override {
    if (full) pendingFull_ = true;
    needsRender_ = true;
    owner_.requestUpdate();
  }

  void showAsIs() override {
    renderer_.displayBuffer(HalDisplay::FAST_REFRESH);
  }

  void beep(uint8_t kind) override {
    (void)kind;
    haptic_feedback::touchAction();
  }

  uint32_t nowMs() override { return millis(); }

  void goHub() override { leaveRequested_ = true; }

  void setCanvasRotation(int r) override {
    rot_ = r & 3;
    switch (rot_) {
      case 0:
        renderer_.setOrientation(GfxRenderer::Portrait);
        break;
      case 1:
        renderer_.setOrientation(GfxRenderer::LandscapeClockwise);
        break;
      case 2:
        renderer_.setOrientation(GfxRenderer::PortraitInverted);
        break;
      case 3:
        renderer_.setOrientation(GfxRenderer::LandscapeCounterClockwise);
        break;
    }
  }
  int canvasRotation() const override { return rot_; }

  int deviceOrientation() override {
    int x = 0, y = 0, z = 0;
    if (!accel3(x, y, z)) return -1;
    if (std::abs(x) > std::abs(y) && std::abs(x) > 4000) {
      return x > 0 ? 1 : 3;
    }
    return 0;
  }

  bool accel3(int& x, int& y, int& z) override {
    float ax = 0, ay = 0, az = 0;
    if (!halTiltSensor.isAvailable()) return false;
    // HalTiltSensor doesn't expose raw accel in public header; approximate via Imu when needed
    (void)ax;
    (void)ay;
    (void)az;
    x = 0;
    y = 0;
    z = 16384;
    return false;
  }

  void topBar(const char* title, bool withHelp = false, const char* backLabel = "HUB",
              const char* corner = nullptr) override {
    (void)backLabel;
    if (owner_.drawsOwnStationeryFrame()) {
      namespace paper = hellosticky::stationery;
      const int width = renderer_.getScreenWidth();
      const int helpWidth = withHelp ? 78 : 0;
      paper::compactHeader(renderer_, title, "‹ Back", helpWidth);
      const auto back = paper::compactBackBox();
      backArea_ = freeink::ui::makeRect(back.x, back.y, back.w, back.h);
      if (withHelp) {
        const auto home = paper::compactHomeBox(width);
        const hellosticky::bento::Box help{home.x - helpWidth, home.y, helpWidth - 8, home.h};
        moreArea_ = freeink::ui::makeRect(help.x, help.y, help.w, help.h);
        paper::button(renderer_, help, "More");
      } else {
        moreArea_ = {};
      }
      HeaderBackTapTarget::clear();
      return;
    }
    pixelui::Header model;
    model.title = title;
    model.back = mappedInput_.hasTouch();
    model.trailingLabel = corner;
    if (withHelp) model.mark = freeink::ui::bitmapFromIcon(icon_reader_more_24);
    pixelui::drawHeader(renderer_, model, &moreArea_);
    const auto target = toybox::makeTarget(renderer_);
    backArea_ = model.back ? pixelui::geometry(target.deviceContext()).back : freeink::ui::Rect{};
    // KitGame routes raw taps so its Back can return from Rules/More to play.
    HeaderBackTapTarget::clear();
  }

  bool isHelpTap(int x, int y) const override { return moreArea_.contains(x, y); }
  bool isBackTap(int x, int y) const override { return backArea_.contains(x, y); }

  int batteryPercent() const override {
    static const BatteryMonitor bat;
    uint16_t pct = 0;
    if (!bat.readPercentageChecked(pct)) return -1;
    return static_cast<int>(pct);
  }

  bool clockHHMM(int& hour, int& minute) const override {
    uint8_t h = 0, m = 0;
    if (!halClock.getTime(h, m)) return false;
    hour = h;
    minute = m;
    return true;
  }

  int sdRecipes(char names[][RECIPE_NAME_LEN], int max) override {
    if (!Storage.ready()) return -1;
    auto files = Storage.listFiles("/recipes", max * 2);
    int n = 0;
    for (const auto& f : files) {
      if (n >= max) break;
      const String lower = [&]() {
        String s = f;
        s.toLowerCase();
        return s;
      }();
      if (!lower.endsWith(".json")) continue;
      std::snprintf(names[n], RECIPE_NAME_LEN, "%s", f.c_str());
      ++n;
    }
    return n;
  }

  int sdReadWhole(const char* path, void* dst, int max) override {
    if (!path || !dst || max <= 0 || !Storage.ready()) return -1;
    HalFile f;
    if (!Storage.openFileForRead("ToyboxHost", path, f)) return -1;
    const int n = static_cast<int>(f.read(reinterpret_cast<uint8_t*>(dst), static_cast<size_t>(max)));
    f.close();
    return n;
  }

  uint32_t heapFree() const override { return ESP.getFreeHeap(); }
  uint32_t heapLargest() const override { return ESP.getMaxAllocHeap(); }

  int contentTop() const override { return TOPBAR_H; }

  bool consumePendingFull() {
    const bool v = pendingFull_;
    pendingFull_ = false;
    return v;
  }
  bool consumeLeave() {
    const bool v = leaveRequested_;
    leaveRequested_ = false;
    return v;
  }
  bool consumeNeedsRender() {
    const bool v = needsRender_;
    needsRender_ = false;
    return v;
  }

 private:
  Activity& owner_;
  GfxRenderer& renderer_;
  MappedInputManager& mappedInput_;
  ToyboxSdPreferences& prefs_;
  CrossNextCanvas canvas_;
  freeink::ui::Rect backArea_{}, moreArea_{};
  int rot_ = 0;
  bool pendingFull_ = true;
  bool leaveRequested_ = false;
  bool needsRender_ = true;
};

}  // namespace

struct ToyboxAppActivity::Impl {
  ToyboxSdPreferences prefs;
  CrossNextHost host;
  uint32_t lastTickMs = 0;
  uint32_t lastFlushMs = 0;

  Impl(Activity& owner, GfxRenderer& renderer, MappedInputManager& mappedInput)
      : host(owner, renderer, mappedInput, prefs) {}
};

ToyboxAppActivity::ToyboxAppActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* activityName,
                                     const char* prefsNamespace, std::unique_ptr<ToolApp> app)
    : Activity(activityName, renderer, mappedInput),
      prefsNs_(prefsNamespace ? prefsNamespace : "toybox"),
      app_(std::move(app)) {}

ToyboxAppActivity::~ToyboxAppActivity() = default;

void ToyboxAppActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  toybox::ensureFonts(renderer);

  impl_.reset(new Impl(*this, renderer, mappedInput));
  impl_->prefs.begin(prefsNs_.c_str(), false);
  impl_->lastTickMs = millis();
  impl_->lastFlushMs = millis();

  if (app_) {
    app_->enter(impl_->host);
    impl_->host.refresh(true);
  }
}

void ToyboxAppActivity::prepareForSleep() {
  if (!impl_) return;
  if (app_) {
    app_->beforeSleep();
    app_->flush();
  }
  impl_->prefs.flush();
}

void ToyboxAppActivity::onExit() {
  prepareForSleep();
  app_.reset();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

bool ToyboxAppActivity::drawsOwnStationeryFrame() const {
  return BoardConfig::isSticky() && name == "Tower of Hanoi";
}

void ToyboxAppActivity::loop() {
  if (!impl_ || !app_) return;
  if (drawsOwnStationeryFrame() && surfaceRevealed() && hellosticky::gameui::homeTapped(renderer, mappedInput)) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (!drawsOwnStationeryFrame()) {
      shelf::leave(renderer, mappedInput);
      return;
    }
    const auto back = hellosticky::stationery::compactBackBox();
    app_->onTap(back.x + back.w / 2, back.y + back.h / 2);
    if (impl_->host.consumeLeave()) shelf::leave(renderer, mappedInput);
    else if (impl_->host.consumeNeedsRender()) requestUpdate();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    app_->onButton(SideBtn::Up);
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    app_->onButton(SideBtn::Down);
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    app_->onButton(SideBtn::Ok);
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left) {
    app_->onSwipe(-100, 0);
  } else if (swipe == MappedInputManager::SwipeDir::Right) {
    app_->onSwipe(100, 0);
  } else if (swipe == MappedInputManager::SwipeDir::Up) {
    app_->onSwipe(0, -100);
  } else if (swipe == MappedInputManager::SwipeDir::Down) {
    app_->onSwipe(0, 100);
  }

  int tx = 0, ty = 0;
  if (mappedInput.wasScreenLongPress(tx, ty)) {
    app_->onHold(tx, ty);
  } else if (mappedInput.wasScreenTapped(tx, ty)) {
    app_->onTap(tx, ty);
  }

  if (impl_->host.consumeLeave()) {
    shelf::leave(renderer, mappedInput);
    return;
  }

  const uint32_t now = millis();
  if (app_->wantsTick() && now - impl_->lastTickMs >= 20) {
    impl_->lastTickMs = now;
    app_->tick();
  }

  if (now - impl_->lastFlushMs >= 5000) {
    impl_->lastFlushMs = now;
    impl_->prefs.flush();
  }

  if (impl_->host.consumeNeedsRender()) {
    requestUpdate();
  }
}

void ToyboxAppActivity::render(RenderLock&&) {
  if (!impl_ || !app_) return;
  impl_->host.consumeNeedsRender();
  renderer.clearScreen();
  app_->render(impl_->host.canvas());
  if (impl_->host.consumePendingFull()) {
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}

}  // namespace toyboxport
