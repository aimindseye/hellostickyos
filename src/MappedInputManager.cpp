#include "MappedInputManager.h"

#include <BoardConfig.h>
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <HalBuzzer.h>
#include <HalFrontlight.h>
#include <HalHaptics.h>
#include <Logging.h>

#include <algorithm>
#include <cstdlib>

#include "CrossPointSettings.h"
#if FREEINK_CAP_BLE_HID_HOST
#endif
#include "HapticFeedback.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

void MappedInputManager::update(const bool deferHomeButtonAction) const {
  remoteInput.reset();
  gpio.update();
  const bool pagePressed =
      SETTINGS.vibration == CrossPointSettings::VIBRATION_TOUCH_PAGE && gpio.wasCapacitivePagePressed();
  HalHaptics::feedback(SETTINGS.vibration != CrossPointSettings::VIBRATION_OFF, pagePressed, SETTINGS.hapticIntensity);
  if (SETTINGS.keySound) {
    const bool anyBtnPressed = gpio.wasAnyPressed();
    const bool pagePressedEdge = gpio.wasCapacitivePagePressed();
    if (anyBtnPressed || pagePressedEdge) {
      HalBuzzer::click(SETTINGS.buzzerVolume);
    }
  }
  homeAction = HomeButtonAction::Ignore;
  if (gpio.hasHomeKey()) {
    const bool readerHome =
        readerTextContext && readertext::menuTrigger(SETTINGS.readerTextTrigger) == readertext::MenuTrigger::HomeHold;
    if (!readerHome) readerHomeOwned = false;
    if (gpio.wasHomeKeyPressed()) readerHomeOwned = readerHome;
    homeButtonInput.setWindow(SETTINGS.homeButtonDoubleTapTiming);
    homeAction = homeButtonInput.update(
        millis(), gpio.wasHomeKeyTapped(), gpio.wasHomeKeyLongPressed(), wasSwipe() != SwipeDir::None,
        gpio.wasHomeKeyPressed(), static_cast<HomeButtonAction>(SETTINGS.homeButtonTapAction),
        static_cast<HomeButtonAction>(SETTINGS.homeButtonDoubleTapAction),
        readerHomeOwned ? HomeButtonAction::ReaderMenu
                        : static_cast<HomeButtonAction>(SETTINGS.homeButtonLongPressAction),
        isTouchscreenLocked());
    if (gpio.wasHomeKeyTapped() || gpio.wasHomeKeyLongPressed()) readerHomeOwned = false;
    if (gpio.wasHomeKeyLongPressed() && homeAction != HomeButtonAction::Ignore) {
      HalHaptics::longPress(SETTINGS.vibration != CrossPointSettings::VIBRATION_OFF, SETTINGS.hapticIntensity);
      if (SETTINGS.keySound) {
        HalBuzzer::beep(2500, 30, SETTINGS.buzzerVolume);
      }
    } else if (homeAction != HomeButtonAction::Ignore) {
      HalHaptics::feedback(SETTINGS.vibration != CrossPointSettings::VIBRATION_OFF, true, SETTINGS.hapticIntensity);
      if (SETTINGS.keySound) {
        HalBuzzer::click(SETTINGS.buzzerVolume);
      }
    }
  }
  // Settle physical release ownership before deriving an action from it.
  // Repeating this for the same frame's edges is idempotent.
  settleReleaseGate();
  updateEdgeSwipeTracking();
  sideEvent = {};
  const uint8_t readerHeld =
      (gpio.isPressed(HalGPIO::BTN_UP) && !releaseGate.swallowsRelease(HalGPIO::BTN_UP) ? 1u : 0u) |
      (gpio.isPressed(HalGPIO::BTN_DOWN) && !releaseGate.swallowsRelease(HalGPIO::BTN_DOWN) ? 2u : 0u);
  const auto readerSides =
      readerMenuButtons.update(readerTextContext && !isTouchscreenLocked() && homeAction == HomeButtonAction::Ignore,
                               readertext::menuTrigger(SETTINGS.readerTextTrigger), readerHeld, millis());
  if (readerSides) {
    if (readerSides & 1u) suppressedNavigationReleases |= uint8_t(1u << HalGPIO::BTN_UP);
    if (readerSides & 2u) suppressedNavigationReleases |= uint8_t(1u << HalGPIO::BTN_DOWN);
    homeAction = HomeButtonAction::ReaderMenu;
  }
  if (gpio.hasTouch() && homeAction == HomeButtonAction::Ignore) {
    sideEvent =
        sideReleasedEvent(SETTINGS.sideLeftAction, SETTINGS.sideRightAction,
                          !(suppressedNavigationReleases & (1u << HalGPIO::BTN_UP)) &&
                              !releaseGate.swallowsRelease(HalGPIO::BTN_UP) && gpio.wasReleased(HalGPIO::BTN_UP),
                          !(suppressedNavigationReleases & (1u << HalGPIO::BTN_DOWN)) &&
                              !releaseGate.swallowsRelease(HalGPIO::BTN_DOWN) && gpio.wasReleased(HalGPIO::BTN_DOWN));
    homeAction = sideHomeAction(sideEvent.action);
  }
  if (deferHomeButtonAction) {
    // Keep the first global action, including which side key owns a shortcut.
    const bool empty =
        !sideStandaloneAction(deferredSideEvent.action) && deferredHomeAction == HomeButtonAction::Ignore;
    if (empty && sideStandaloneAction(sideEvent.action))
      deferredSideEvent = sideEvent;
    else if (empty && homeAction != HomeButtonAction::Ignore)
      deferredHomeAction = homeAction;
  } else if (sideStandaloneAction(deferredSideEvent.action)) {
    sideEvent = deferredSideEvent;
    deferredSideEvent = {};
    homeAction = HomeButtonAction::Ignore;
  } else if (deferredHomeAction != HomeButtonAction::Ignore) {
    homeAction = deferredHomeAction;
    deferredHomeAction = HomeButtonAction::Ignore;
    sideEvent = {};
  }
  for (uint8_t value = 0; value <= static_cast<uint8_t>(Button::ScreenDown); ++value) {
    if (!isPressed(static_cast<Button>(value))) longPressFiredButtons &= ~(1u << value);
  }
}

uint32_t MappedInputManager::nextActionDelayMs(const uint32_t now, const uint32_t maximum) const {
  if (sideStandaloneAction(deferredSideEvent.action) || deferredHomeAction != HomeButtonAction::Ignore) return 0;
  return gpio.hasHomeKey() ? homeButtonInput.nextActionDelayMs(now, maximum) : maximum;
}

void MappedInputManager::navigationRepeatFeedback() const { haptic_feedback::touchAction(); }

bool MappedInputManager::isNavDirectionSwapped() const {
  // Touch boards always follow the rendered orientation; button-only boards keep the user toggle.
  // Home and settings render in portrait, so neither path swaps them.
  const auto orientation = renderer.getOrientation();
  return (gpio.hasTouch() || SETTINGS.frontButtonFollowOrientation) &&
         (orientation == GfxRenderer::PortraitInverted || orientation == GfxRenderer::LandscapeCounterClockwise);
}

MappedInputManager::Button MappedInputManager::mapScreenDirection(const Button button) const {
  // Rows follow GfxRenderer::Orientation's declared order.
  static constexpr Button directions[][4] = {
      {Button::Left, Button::Right, Button::Up, Button::Down},
      {Button::Down, Button::Up, Button::Left, Button::Right},
      {Button::Right, Button::Left, Button::Down, Button::Up},
      {Button::Up, Button::Down, Button::Right, Button::Left},
  };

  uint8_t direction = 0;
  switch (button) {
    case Button::ScreenLeft:
      direction = 0;
      break;
    case Button::ScreenRight:
      direction = 1;
      break;
    case Button::ScreenUp:
      direction = 2;
      break;
    case Button::ScreenDown:
      direction = 3;
      break;
    default:
      return button;
  }

  const uint8_t orientation =
      SETTINGS.frontButtonFollowOrientation ? static_cast<uint8_t>(renderer.getOrientation()) : 0;
  return directions[orientation][direction];
}

bool MappedInputManager::readButton(const uint8_t buttonIndex, bool (HalGPIO::*fn)(uint8_t) const) const {
  const bool remoteSide = (remoteInput.button == RemoteButton::SideLeft && buttonIndex == HalGPIO::BTN_UP) ||
                          (remoteInput.button == RemoteButton::SideRight && buttonIndex == HalGPIO::BTN_DOWN);
  if (remoteSide && (fn == &HalGPIO::wasPressed || fn == &HalGPIO::wasReleased)) return true;
  // Reassigned side keys have one owner: no page turn, menu step or held repeat.
  if (gpio.hasTouch() && ((buttonIndex == HalGPIO::BTN_UP && !sideNavigates(SETTINGS.sideLeftAction)) ||
                          (buttonIndex == HalGPIO::BTN_DOWN && !sideNavigates(SETTINGS.sideRightAction))))
    return false;
  const bool readerHold =
      readerTextContext && (buttonIndex == HalGPIO::BTN_UP || buttonIndex == HalGPIO::BTN_DOWN) &&
      readertext::holdsSide(readertext::menuTrigger(SETTINGS.readerTextTrigger), buttonIndex == HalGPIO::BTN_DOWN);
  if (readerHold) {
    // Defer a short page press until release so a menu hold cannot first turn a page.
    if (fn == &HalGPIO::isPressed) return false;
    if (fn == &HalGPIO::wasPressed)
      return gpio.wasReleased(buttonIndex) && !releaseGate.swallowsRelease(buttonIndex) &&
             !(suppressedNavigationReleases & (1u << buttonIndex));
  }
  // The release half of a press some earlier activity already acted on is not
  // this activity's input. Comparing the member pointer keeps the gate on the
  // ONE edge it is about: presses and levels are read raw, so a held button
  // still reads as held and a fresh press still arrives.
  if (fn == &HalGPIO::wasReleased && releaseGate.swallowsRelease(buttonIndex)) return false;
  return (gpio.*fn)(buttonIndex);
}

bool MappedInputManager::mapButton(const Button button, bool (HalGPIO::*fn)(uint8_t) const) const {
  const auto sideLayout = SETTINGS.sideButtonLayout;

  switch (button) {
    case Button::Back:
      // Logical Back maps to user-configured front button.
      return readButton(SETTINGS.frontButtonBack, fn);
    case Button::Confirm:
      // Logical Confirm maps to user-configured front button.
      return readButton(SETTINGS.frontButtonConfirm, fn);
    case Button::Left:
      // Logical Left maps to user-configured front button.
      return readButton(SETTINGS.frontButtonLeft, fn);
    case Button::Right:
      // Logical Right maps to user-configured front button.
      return readButton(SETTINGS.frontButtonRight, fn);
    case Button::Up:
      // Side buttons remain fixed for Up/Down.
      return readButton(HalGPIO::BTN_UP, fn);
    case Button::Down:
      // Side buttons remain fixed for Up/Down.
      return readButton(HalGPIO::BTN_DOWN, fn);
    case Button::Power:
      // Power button bypasses remapping. Never gated: the gate never arms
      // BTN_POWER, so this reads raw either way.
      return readButton(HalGPIO::BTN_POWER, fn);
    case Button::PageBack:
      // Reader page navigation uses side buttons and can be swapped via settings.
      switch (sideLayout) {
        case CrossPointSettings::PREV_NEXT:
          return readButton(isNavDirectionSwapped() ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP, fn);
        case CrossPointSettings::NEXT_PREV:
          return readButton(isNavDirectionSwapped() ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN, fn);
        case CrossPointSettings::PREV_PREV:
          return readButton(HalGPIO::BTN_UP, fn) || readButton(HalGPIO::BTN_DOWN, fn);
        case CrossPointSettings::NEXT_NEXT:
        case CrossPointSettings::SIDE_BUTTONS_DISABLED:
        default:
          return false;
      }
    case Button::PageForward:
      // Reader page navigation uses side buttons and can be swapped via settings.
      switch (sideLayout) {
        case CrossPointSettings::PREV_NEXT:
          return readButton(isNavDirectionSwapped() ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN, fn);
        case CrossPointSettings::NEXT_PREV:
          return readButton(isNavDirectionSwapped() ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP, fn);
        case CrossPointSettings::NEXT_NEXT:
          return readButton(HalGPIO::BTN_UP, fn) || readButton(HalGPIO::BTN_DOWN, fn);
        case CrossPointSettings::PREV_PREV:
        case CrossPointSettings::SIDE_BUTTONS_DISABLED:
        default:
          return false;
      }
    case Button::NavNext:
      // Logical "next item" navigation: side Down + front Right, with the control axis flipped in
      // INVERTED / LANDSCAPE_CCW under the live orientation policy, matching the rotated hint labels.
      return isNavDirectionSwapped() ? (mapButton(Button::Up, fn) || mapButton(Button::Left, fn))
                                     : (mapButton(Button::Down, fn) || mapButton(Button::Right, fn));
    case Button::NavPrevious:
      // Logical "previous item" navigation: side Up + front Left, axis-flipped in the same orientations.
      return isNavDirectionSwapped() ? (mapButton(Button::Down, fn) || mapButton(Button::Right, fn))
                                     : (mapButton(Button::Up, fn) || mapButton(Button::Left, fn));
    case Button::ScreenLeft:
    case Button::ScreenRight:
    case Button::ScreenUp:
    case Button::ScreenDown:
      return mapButton(mapScreenDirection(button), fn);
  }

  return false;
}

namespace {
constexpr unsigned long TOUCH_DOWN_SELECT_DELAY_MS = 90;
constexpr unsigned long TOUCH_HELD_OVERRIDE_WINDOW_MS = 250;
}  // namespace

bool MappedInputManager::hasTouch() const { return gpio.hasTouch(); }

bool MappedInputManager::isTouchscreenLocked() const { return gpio.hasHomeKey() && SETTINGS.touchScreenLocked; }

void MappedInputManager::rememberTouchHeldTime() const {
  touchHeldOverrideValid = true;
  touchHeldOverrideMs = gpio.lastTouchHeldMs();
  touchHeldOverrideAt = millis();
}

bool MappedInputManager::wasScreenTapped(int& x, int& y) const {
  if (isTouchscreenLocked()) return false;
  float nx = 0.0f;
  float ny = 0.0f;
  if (!gpio.wasTouchTap(nx, ny)) return false;
  int tapX = 0;
  int tapY = 0;
  renderer.tapToLogical(nx, ny, tapX, tapY);
  // A tap on the header back button is Button::Back (wasBackGesture), not a
  // screen tap: screens that route every tap (the keyboard's key router)
  // would otherwise swallow it before their Back check.
  if (HeaderBackTapTarget::contains(tapX, tapY)) return false;
  x = tapX;
  y = tapY;
  rememberTouchHeldTime();
  return true;
}

bool MappedInputManager::wasScreenTouchPressed(int& x, int& y) const {
  if (isTouchscreenLocked()) return false;
  float nx = 0.0f;
  float ny = 0.0f;
  if (!gpio.wasTouchDown(nx, ny)) return false;
  renderer.tapToLogical(nx, ny, x, y);
  return true;
}

bool MappedInputManager::wasScreenTouchDown(int& x, int& y) const {
  if (isTouchscreenLocked()) return false;
  float nx = 0.0f;
  float ny = 0.0f;
  unsigned long heldMs = 0;
  if (!gpio.isTouchTapCandidate(nx, ny, heldMs)) return false;
  if (heldMs < TOUCH_DOWN_SELECT_DELAY_MS) return false;
  renderer.tapToLogical(nx, ny, x, y);
  return true;
}

void MappedInputManager::swallowCurrentTouch() const { gpio.suppressTouchContact(); }

bool MappedInputManager::tapWasHeldLong() const {
  return touchHeldOverrideValid && touchHeldOverrideMs >= SCREEN_HOLD_MS;
}

bool MappedInputManager::wasScreenLongPress(int& x, int& y) const {
  if (isTouchscreenLocked()) return false;
  float nx = 0.0f;
  float ny = 0.0f;
  if (!gpio.wasTouchLongPress(nx, ny)) return false;
  // Consuming the long-press implies acting on it: suppress the rest of the
  // contact so the finger lift can't also tap whatever the action opened.
  gpio.suppressTouchContact();
  renderer.tapToLogical(nx, ny, x, y);
  return true;
}

bool MappedInputManager::isScreenTouchHeld(int& x, int& y) const {
  if (isTouchscreenLocked()) return false;
  // Live contact position while the finger is down (no tap-slop gate) — drag tracking.
  float nx = 0.0f;
  float ny = 0.0f;
  if (!gpio.isTouchHeldAt(nx, ny)) return false;
  renderer.tapToLogical(nx, ny, x, y);
  return true;
}

bool MappedInputManager::wasScreenTouchReleased() const { return gpio.wasTouchReleased(); }

bool MappedInputManager::wasTapInRect(const int x, const int y, const int width, const int height) const {
  int tx = 0;
  int ty = 0;
  return wasScreenTapped(tx, ty) && tx >= x && tx < x + width && ty >= y && ty < y + height;
}

MappedInputManager::RowTouch MappedInputManager::rowTouch(int& row, const int top, const int rowStep,
                                                          const int rowCount, const int xStart, const int xEnd,
                                                          const int rowHeight) const {
  if (rowStep <= 0 || rowCount <= 0) return RowTouch::None;
  const auto hit = [&](const int x, const int y) {
    if (x < xStart || x >= xEnd || y < top) return false;
    const int r = (y - top) / rowStep;
    if (r >= rowCount) return false;
    if (rowHeight > 0 && (y - top) % rowStep >= rowHeight) return false;
    row = r;
    return true;
  };
  int x = 0;
  int y = 0;
  if (wasScreenTouchDown(x, y) && hit(x, y)) return RowTouch::Down;
  if (wasScreenTapped(x, y) && hit(x, y)) return RowTouch::Tap;
  return RowTouch::None;
}

MappedInputManager::RowTouch MappedInputManager::colTouch(int& col, const int left, const int colStep,
                                                          const int colCount, const int yStart, const int yEnd,
                                                          const int colWidth) const {
  if (colStep <= 0 || colCount <= 0) return RowTouch::None;
  const auto hit = [&](const int x, const int y) {
    if (y < yStart || y >= yEnd || x < left) return false;
    const int c = (x - left) / colStep;
    if (c >= colCount) return false;
    if (colWidth > 0 && (x - left) % colStep >= colWidth) return false;
    col = c;
    return true;
  };
  int x = 0;
  int y = 0;
  if (wasScreenTouchDown(x, y) && hit(x, y)) return RowTouch::Down;
  if (wasScreenTapped(x, y) && hit(x, y)) return RowTouch::Tap;
  return RowTouch::None;
}

bool MappedInputManager::decodeSwipe(int& sx, int& sy, int& ex, int& ey) const {
  if (isTouchscreenLocked()) return false;
  float nxs = 0.0f;
  float nys = 0.0f;
  float nxe = 0.0f;
  float nye = 0.0f;
  if (!gpio.wasSwipe(nxs, nys, nxe, nye)) return false;
  renderer.tapToLogical(nxs, nys, sx, sy);
  renderer.tapToLogical(nxe, nye, ex, ey);
  return true;
}

MappedInputManager::SwipeDir MappedInputManager::wasSwipe() const {
  int sx = 0;
  int sy = 0;
  int ex = 0;
  int ey = 0;
  if (!decodeSwipe(sx, sy, ex, ey)) return SwipeDir::None;
  switch (fui::swipeDirection(sx, sy, ex, ey)) {
    case fui::SwipeDir::Left:
      return SwipeDir::Left;
    case fui::SwipeDir::Right:
      return SwipeDir::Right;
    case fui::SwipeDir::Up:
      return SwipeDir::Up;
    case fui::SwipeDir::Down:
      return SwipeDir::Down;
    default:
      return SwipeDir::None;
  }
}

namespace {
constexpr int kLiveSwipeMinPx = 60;
constexpr int kLiveSwipeCancelPx = 36;
constexpr unsigned long kLiveSwipeWindowMs = 700;

MappedInputManager::EdgeSwipe toEdgeSwipe(const fui::ScreenEdge edge) {
  switch (edge) {
    case fui::ScreenEdge::Left:
      return MappedInputManager::EdgeSwipe::Left;
    case fui::ScreenEdge::Right:
      return MappedInputManager::EdgeSwipe::Right;
    case fui::ScreenEdge::Top:
      return MappedInputManager::EdgeSwipe::Top;
    case fui::ScreenEdge::Bottom:
      return MappedInputManager::EdgeSwipe::Bottom;
  }
  return MappedInputManager::EdgeSwipe::None;
}
}  // namespace

MappedInputManager::EdgeSwipe MappedInputManager::classifyEdgeSwipeMotion(const int sx, const int sy, const int cx,
                                                                          const int cy, const bool /*releaseCheck*/) const {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  if (width <= 0 || height <= 0) return EdgeSwipe::None;

  const int dx = cx - sx;
  const int dy = cy - sy;
  const int adx = std::abs(dx);
  const int ady = std::abs(dy);

  if (edgeContext.allowBack) {
    const int sideBand = static_cast<int>(width * fui::EDGE_SWIPE_SIDE_FRAC);
    if (sx <= sideBand && dx >= kLiveSwipeMinPx && adx > ady) return EdgeSwipe::Left;
    if (sx >= width - sideBand && (-dx) >= kLiveSwipeMinPx && adx > ady) return EdgeSwipe::Right;
  }
  if (edgeContext.allowHome || edgeContext.allowReaderSettings) {
    const int bottomBand = static_cast<int>(height * 0.08f);
    const int minBottom = std::max(kLiveSwipeMinPx, height * 12 / 100);
    if (sy >= height - bottomBand && (-dy) >= minBottom && ady > adx) return EdgeSwipe::Bottom;
  }
  if (edgeContext.allowLightPanel) {
    const int topBand = static_cast<int>(height * fui::EDGE_SWIPE_TOP_BOTTOM_FRAC);
    if (sy <= topBand && dy >= kLiveSwipeMinPx && ady > adx) return EdgeSwipe::Top;
  }
  return EdgeSwipe::None;
}

bool MappedInputManager::edgeSwipeRetained(const EdgeSwipe edge, const int sx, const int sy, const int cx,
                                           const int cy) const {
  const int height = renderer.getScreenHeight();
  const int cancelBottom = std::max(kLiveSwipeCancelPx, height * 7 / 100);
  switch (edge) {
    case EdgeSwipe::Left:
      return (cx - sx) >= kLiveSwipeCancelPx;
    case EdgeSwipe::Right:
      return (sx - cx) >= kLiveSwipeCancelPx;
    case EdgeSwipe::Bottom:
      return (sy - cy) >= cancelBottom;
    case EdgeSwipe::Top:
      return (cy - sy) >= kLiveSwipeCancelPx;
    case EdgeSwipe::None:
    default:
      return false;
  }
}

void MappedInputManager::updateEdgeSwipeTracking() const {
  edgeTrack.releasedEdge = EdgeSwipe::None;
  edgeTrack.releasedAnchorX = 0;
  edgeTrack.releasedAnchorY = 0;
  edgeTrack.releasedIndicatorShown = false;
  edgeTrack.releasedFeedbackGiven = false;

  if (!gpio.hasTouch() || isTouchscreenLocked()) {
    edgeTrack = {};
    return;
  }

  int x = 0;
  int y = 0;
  if (wasScreenTouchPressed(x, y)) {
    edgeTrack.tracking = true;
    edgeTrack.startX = x;
    edgeTrack.startY = y;
    edgeTrack.curX = x;
    edgeTrack.curY = y;
    edgeTrack.startMs = millis();
    edgeTrack.armedEdge = EdgeSwipe::None;
    edgeTrack.armedBeforeTimeout = false;
    edgeTrack.indicatorShown = false;
    edgeTrack.feedbackGiven = false;
    return;
  }

  if (edgeTrack.tracking && isScreenTouchHeld(x, y)) {
    edgeTrack.curX = x;
    edgeTrack.curY = y;
    if (edgeTrack.armedEdge == EdgeSwipe::None) {
      if (millis() - edgeTrack.startMs <= kLiveSwipeWindowMs) {
        const EdgeSwipe matched =
            classifyEdgeSwipeMotion(edgeTrack.startX, edgeTrack.startY, edgeTrack.curX, edgeTrack.curY, false);
        if (matched != EdgeSwipe::None) {
          edgeTrack.armedEdge = matched;
          edgeTrack.armedBeforeTimeout = true;
        }
      }
    } else if (!edgeSwipeRetained(edgeTrack.armedEdge, edgeTrack.startX, edgeTrack.startY, edgeTrack.curX,
                                  edgeTrack.curY)) {
      edgeTrack.armedEdge = EdgeSwipe::None;
      edgeTrack.armedBeforeTimeout = false;
    }
    return;
  }

  if (wasScreenTouchReleased()) {
    if (edgeTrack.tracking && edgeTrack.armedEdge != EdgeSwipe::None && edgeTrack.armedBeforeTimeout) {
      edgeTrack.releasedEdge = edgeTrack.armedEdge;
      edgeTrack.releasedAnchorX = edgeTrack.startX;
      edgeTrack.releasedAnchorY = edgeTrack.startY;
      edgeTrack.releasedIndicatorShown = edgeTrack.indicatorShown;
      edgeTrack.releasedFeedbackGiven = edgeTrack.feedbackGiven;
    } else {
      int sx = 0;
      int sy = 0;
      int ex = 0;
      int ey = 0;
      if (decodeSwipe(sx, sy, ex, ey)) {
        const EdgeSwipe matched = classifyEdgeSwipeMotion(sx, sy, ex, ey, true);
        if (matched != EdgeSwipe::None) {
          edgeTrack.releasedEdge = matched;
          edgeTrack.releasedAnchorX = sx;
          edgeTrack.releasedAnchorY = sy;
        }
      }
    }
    edgeTrack.tracking = false;
    edgeTrack.armedEdge = EdgeSwipe::None;
    edgeTrack.armedBeforeTimeout = false;
    edgeTrack.indicatorShown = false;
    edgeTrack.feedbackGiven = false;
  }
}

// Edge classification (which swipe counts as an edge gesture) lives in the
// SDK; only the MEANING of each edge — back, menu, home, light panel, and the
// home-key remap — is decided here.
bool MappedInputManager::wasEdgeSwipe(const freeink::ui::ScreenEdge edge) const {
  if (edgeTrack.releasedEdge != EdgeSwipe::None) {
    const bool hit = edgeTrack.releasedEdge == toEdgeSwipe(edge);
    if (hit) rememberTouchHeldTime();
    return hit;
  }
  int sx = 0;
  int sy = 0;
  int ex = 0;
  int ey = 0;
  if (!decodeSwipe(sx, sy, ex, ey)) return false;
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  bool hit = false;
  if (edge == fui::ScreenEdge::Bottom) {
    // FORK CHANGE (Sticky): with no Home key the bottom-edge swipe IS Home, and
    // 2.0's lists and buttons reach the bottom of the screen, so a scroll that
    // started low kept going Home. The gesture now has to start in the bottom
    // 8% and travel at least 12% of the height, like a phone's Home swipe.
    hit = fui::edgeSwipe(edge, sx, sy, ex, ey, width, height, 0.08f) && (sy - ey) >= height * 12 / 100;
  } else {
    hit = fui::edgeSwipe(edge, sx, sy, ex, ey, width, height);
  }
  if (hit) rememberTouchHeldTime();
  return hit;
}

bool MappedInputManager::wasBackGesture() const {
  if (isTouchscreenLocked()) return false;
  // Tap on the header back button (rect recorded by BaseTheme::drawHeader;
  // empty on screens without one). Folded into Button::Back alongside the
  // swipe so every activity's existing Back handling picks it up.
  float nx = 0.0f;
  float ny = 0.0f;
  if (gpio.wasTouchTap(nx, ny)) {
    int tapX = 0;
    int tapY = 0;
    renderer.tapToLogical(nx, ny, tapX, tapY);
    if (HeaderBackTapTarget::contains(tapX, tapY)) {
      static unsigned long lastHeaderBackFeedback = 0;
      if (millis() - lastHeaderBackFeedback > 200) {
        lastHeaderBackFeedback = millis();
        haptic_feedback::touchAction();
      }
      rememberTouchHeldTime();
      return true;
    }
  }
  // Back = swipe from left edge (inwards) or right edge (inwards). Edge-anchored so that
  // mid-screen horizontal swipes stay available to activities that consume
  // SwipeDir::Left/Right (e.g. percent selection, image viewer).
  if (edgeBackEnabled && (wasEdgeSwipe(fui::ScreenEdge::Left) || wasEdgeSwipe(fui::ScreenEdge::Right))) {
    if (!edgeTrack.releasedFeedbackGiven) {
      static unsigned long lastEdgeSwipeFeedback = 0;
      if (millis() - lastEdgeSwipeFeedback > 250) {
        lastEdgeSwipeFeedback = millis();
        haptic_feedback::touchAction();
      }
      edgeTrack.releasedFeedbackGiven = true;
    }
    return true;
  }
  return false;
}

bool MappedInputManager::wasTopEdgeDownSwipe() const { return wasEdgeSwipe(fui::ScreenEdge::Top); }

bool MappedInputManager::wasBottomEdgeUpSwipe() const { return wasEdgeSwipe(fui::ScreenEdge::Bottom); }

bool MappedInputManager::wasMenuGesture() const { return wasTopEdgeDownSwipe(); }

bool MappedInputManager::wasReaderMenuSwipeUp() const { return gpio.hasHomeKey() && wasBottomEdgeUpSwipe(); }
bool MappedInputManager::wasReaderTextSettingsGesture() const {
  return homeAction == HomeButtonAction::ReaderMenu || wasBottomEdgeUpSwipe();
}

bool MappedInputManager::wasHomeGesture() const {
  if (BoardConfig::isSticky()) {
    if (homeAction == HomeButtonAction::Home || wasBottomEdgeUpSwipe()) return true;
    if (isTouchscreenLocked()) return false;
    float nx = 0.0f, ny = 0.0f;
    if (!gpio.wasTouchTap(nx, ny)) return false;
    int x = 0, y = 0;
    renderer.tapToLogical(nx, ny, x, y);
    if (!HeaderHomeTapTarget::contains(x, y)) return false;
    rememberTouchHeldTime();
    return true;
  }
  return gpio.hasHomeKey() ? homeAction == HomeButtonAction::Home : wasBottomEdgeUpSwipe();
}

bool MappedInputManager::wasLightPanelGesture() const {
  return (Frontlight.present() || gpio.hasTouch()) && wasTopEdgeDownSwipe();
}

#if FREEINK_CAP_TOUCH
bool MappedInputManager::wasPowerConfirmClick() const {
  // Touch devices reserve Power for short-sleep and the held power menu.
  if (gpio.hasTouch()) return false;
  if (!gpio.hasTouch() || SETTINGS.shortPwrBtn != CrossPointSettings::SHORT_PWRBTN::PWR_CONFIRM) return false;
  // Wait out the X4 Pro's frontlight double-click window before treating its
  // first release as Confirm. With the shortcut disabled, and on other touch
  // boards, the release counts directly.
  if (BoardConfig::isX4Pro() && SETTINGS.doubleClickPwrLight) return powerConfirmClickFrame;
  return gpio.wasReleased(HalGPIO::BTN_POWER) && gpio.getPowerButtonHeldTime() <= SETTINGS.getPowerButtonDuration();
}
#endif

bool MappedInputManager::remoteInputAvailable() const {
  return !remoteInput.used && !gpio.wasAnyPressed() && !gpio.wasAnyReleased() && !gpio.wasTouchActivity() &&
         homeAction == HomeButtonAction::Ignore && sideEvent.action == SideButtonAction::Navigation &&
         !isPressed(Button::Confirm) && !isPressed(Button::Back);
}

bool MappedInputManager::claimRemoteCommand() {
  if (!remoteInputAvailable()) return false;
  remoteInput.used = true;
  return true;
}

bool MappedInputManager::injectRemoteClick(const RemoteButton button) {
  if (!remoteInputAvailable()) return false;
  if (!remoteInput.click(button)) return false;
  if (button == RemoteButton::SideLeft || button == RemoteButton::SideRight) {
    const bool left = button == RemoteButton::SideLeft;
    const auto action = static_cast<SideButtonAction>(left ? SETTINGS.sideLeftAction : SETTINGS.sideRightAction);
    sideEvent = {action, left ? SideButtonKey::Left : SideButtonKey::Right};
    homeAction = sideHomeAction(action);
    if (!sideNavigates(static_cast<uint8_t>(action))) remoteInput.button = RemoteButton::None;
  }
  return true;
}

bool MappedInputManager::injectRemoteAction(const SideButtonAction action) {
  if (!selectableSideAction(action) || action == SideButtonAction::Navigation ||
      !injectRemoteClick(RemoteButton::Confirm))
    return false;
  remoteInput.button = action == SideButtonAction::Confirm ? RemoteButton::Confirm : RemoteButton::None;
  sideEvent = {action == SideButtonAction::OpenShortcut ? SideButtonAction::Navigation : action, SideButtonKey::Left};
  homeAction = sideHomeAction(action);
  return true;
}

bool MappedInputManager::wasPressed(const Button button) const {
  if (button == Button::Confirm && remoteInput.button == RemoteButton::Confirm) return true;
  if (button == Button::Back && remoteInput.button == RemoteButton::Back) return true;
  if ((button == Button::NavNext || button == Button::Right) && remoteInput.button == RemoteButton::Next) return true;
  if ((button == Button::NavPrevious || button == Button::Left) && remoteInput.button == RemoteButton::Previous)
    return true;

  if (button == Button::Confirm && homeAction == HomeButtonAction::Confirm) return true;
  if (button == Button::Back && wasBackGesture()) return true;
#if FREEINK_CAP_TOUCH
  if (button == Button::Confirm && wasPowerConfirmClick()) return true;
#endif
  return mapButton(button, &HalGPIO::wasPressed);
}

bool MappedInputManager::wasReleased(const Button button) const {
  if (button == Button::Confirm && remoteInput.button == RemoteButton::Confirm) return true;
  if (button == Button::Back && remoteInput.button == RemoteButton::Back) return true;
  if ((button == Button::NavNext || button == Button::Right) && remoteInput.button == RemoteButton::Next) return true;
  if ((button == Button::NavPrevious || button == Button::Left) && remoteInput.button == RemoteButton::Previous)
    return true;

  if (button == Button::Confirm && homeAction == HomeButtonAction::Confirm) return true;
  if (button == Button::Back && wasBackGesture()) return true;
#if FREEINK_CAP_TOUCH
  if (button == Button::Confirm && wasPowerConfirmClick()) return true;
#endif
  return mapButton(button, &HalGPIO::wasReleased);
}

bool MappedInputManager::wasLongPressed(const Button button, const unsigned long thresholdMs) const {
  if (!isPressed(button)) return false;
  const uint16_t bit = 1u << static_cast<uint8_t>(button);
  if ((longPressFiredButtons & bit) != 0 || getHeldTime() < thresholdMs) return false;
  longPressFiredButtons |= bit;
  suppressNextRelease(button);
  if (mapButton(button, &HalGPIO::isCapacitivePagePressed)) {
    HalHaptics::longPress(SETTINGS.vibration == CrossPointSettings::VIBRATION_TOUCH_PAGE, SETTINGS.hapticIntensity);
  }
  return true;
}

void MappedInputManager::suppressNextRelease(const Button button) const {
  if (button == Button::NavNext || button == Button::NavPrevious) {
    const bool up = (button == Button::NavPrevious) != isNavDirectionSwapped();
    const uint8_t physical[] = {up ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN,
                                up ? SETTINGS.frontButtonLeft : SETTINGS.frontButtonRight};
    for (const auto index : physical) {
      if (index > HalGPIO::BTN_DOWN || gpio.wasReleased(index)) continue;
      if (gpio.isPressed(index) || gpio.wasPressed(index)) suppressedNavigationReleases |= uint8_t(1u << index);
    }
    return;
  }
  if (mapButton(button, &HalGPIO::wasReleased)) return;
  suppressedReleaseButtons |= 1u << static_cast<uint8_t>(button);
}

bool MappedInputManager::consumeSuppressedRelease() const {
  uint8_t navigationReleased = 0;
  for (const auto index : GATED_BUTTONS) {
    const auto bit = uint8_t(1u << index);
    if ((suppressedNavigationReleases & bit) && gpio.wasReleased(index)) navigationReleased |= bit;
  }
  suppressedNavigationReleases &= ~navigationReleased;
  uint16_t released = 0;
  for (uint8_t value = 0; value <= static_cast<uint8_t>(Button::ScreenDown); ++value) {
    const uint16_t bit = 1u << value;
    if ((suppressedReleaseButtons & bit) != 0 && mapButton(static_cast<Button>(value), &HalGPIO::wasReleased)) {
      released |= bit;
    }
  }
  suppressedReleaseButtons &= ~released;
  return released != 0 || navigationReleased != 0;
}

bool MappedInputManager::isPressed(const Button button) const { return mapButton(button, &HalGPIO::isPressed); }

void MappedInputManager::settleReleaseGate() const {
  uint8_t pressEdges = 0;
  uint8_t releaseEdges = 0;
  uint8_t heldMask = 0;
  for (const uint8_t index : GATED_BUTTONS) {
    const uint8_t bit = static_cast<uint8_t>(1u << index);
    if (gpio.wasPressed(index)) pressEdges = static_cast<uint8_t>(pressEdges | bit);
    // Raw, never through readButton(): asking the gate what the gate should do
    // next is how a gate silently latches itself shut.
    if (gpio.wasReleased(index)) releaseEdges = static_cast<uint8_t>(releaseEdges | bit);
    if (gpio.isPressed(index)) heldMask = static_cast<uint8_t>(heldMask | bit);
  }
  releaseGate.settle(pressEdges, releaseEdges, heldMask);
}

void MappedInputManager::swallowNextReleaseOfHeldButtons() const {
  uint8_t heldMask = 0;
  for (const uint8_t index : GATED_BUTTONS) {
    // isPressed OR wasPressed: applyStateChange() sets currentState from the
    // same diff it derives pressedEvents from, so a press edge always implies
    // the level -- but reading both means a HAL that ever stops guaranteeing
    // that cannot silently reopen the seam.
    if (gpio.isPressed(index) || gpio.wasPressed(index)) heldMask = static_cast<uint8_t>(heldMask | (1u << index));
  }
  if (heldMask == 0) return;
  releaseGate.arm(heldMask);
  LOG_DBG("INPUT", "Activity changed with buttons 0x%02x down; their next release is not the new screen's",
          static_cast<unsigned>(heldMask));
}

unsigned long MappedInputManager::getHeldTime() const {
  // A mapped action has its own meaning, independent of the contact duration.
  if (homeAction != HomeButtonAction::Ignore || remoteInput.button != RemoteButton::None) return 0;
  if (!gpio.wasAnyPressed() && !gpio.wasAnyReleased() && touchHeldOverrideValid &&
      millis() - touchHeldOverrideAt <= TOUCH_HELD_OVERRIDE_WINDOW_MS) {
    return touchHeldOverrideMs;
  }
  touchHeldOverrideValid = false;
  return gpio.getHeldTime();
}

MappedInputManager::Labels MappedInputManager::mapLabels(const char* back, const char* confirm, const char* previous,
                                                         const char* next) const {
  // Swap previous/next labels to match the page turn direction swap in INVERTED and LANDSCAPE_CCW.
  const bool swapLabels = isNavDirectionSwapped();
  const char* leftLabel = swapLabels ? next : previous;
  const char* rightLabel = swapLabels ? previous : next;

  return mapFrontLabels(back, confirm, leftLabel, rightLabel);
}

MappedInputManager::Labels MappedInputManager::mapDirectionalLabels(const char* back, const char* confirm,
                                                                    const char* left, const char* right, const char* up,
                                                                    const char* down) const {
  const auto labelForButton = [&](const Button rawButton) {
    if (mapScreenDirection(Button::ScreenLeft) == rawButton) return left;
    if (mapScreenDirection(Button::ScreenRight) == rawButton) return right;
    if (mapScreenDirection(Button::ScreenUp) == rawButton) return up;
    if (mapScreenDirection(Button::ScreenDown) == rawButton) return down;
    return "";
  };
  return mapFrontLabels(back, confirm, labelForButton(Button::Left), labelForButton(Button::Right));
}

MappedInputManager::Labels MappedInputManager::mapFrontLabels(const char* back, const char* confirm, const char* left,
                                                              const char* right) const {
  // Build the label order based on the configured hardware mapping.
  auto labelForHardware = [&](uint8_t hw) -> const char* {
    // Compare against configured logical roles and return the matching label.
    if (hw == SETTINGS.frontButtonBack) {
      return back;
    }
    if (hw == SETTINGS.frontButtonConfirm) {
      return confirm;
    }
    if (hw == SETTINGS.frontButtonLeft) {
      return left;
    }
    if (hw == SETTINGS.frontButtonRight) {
      return right;
    }
    return "";
  };

  return {labelForHardware(HalGPIO::BTN_BACK), labelForHardware(HalGPIO::BTN_CONFIRM),
          labelForHardware(HalGPIO::BTN_LEFT), labelForHardware(HalGPIO::BTN_RIGHT)};
}

int MappedInputManager::getPressedFrontButton() const {
  // Scan the raw front buttons in hardware order.
  // This bypasses remapping so the remap activity can capture physical presses.
  if (gpio.wasPressed(HalGPIO::BTN_BACK)) {
    return HalGPIO::BTN_BACK;
  }
  if (gpio.wasPressed(HalGPIO::BTN_CONFIRM)) {
    return HalGPIO::BTN_CONFIRM;
  }
  if (gpio.wasPressed(HalGPIO::BTN_LEFT)) {
    return HalGPIO::BTN_LEFT;
  }
  if (gpio.wasPressed(HalGPIO::BTN_RIGHT)) {
    return HalGPIO::BTN_RIGHT;
  }
  return -1;
}
