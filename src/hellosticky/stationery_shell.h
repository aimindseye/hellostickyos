#pragma once

#include "components/HeaderBackTapTarget.h"
#include "hellosticky/stationery_frame.h"
#include "hellosticky/stationery_layout.h"
#include "hellosticky/stationery_tokens.h"

namespace hellosticky::stationery {

inline constexpr int titleFont = UI_12_FONT_ID;
inline constexpr int labelFont = UI_10_FONT_ID;

inline int fittingTitleFont(GfxRenderer& r, const char* title, int maxWidth) {
  return r.getTextWidth(titleFont, title, EpdFontFamily::BOLD) <= maxWidth ? titleFont : labelFont;
}

// The geometry here is also used by the input handlers and reader pagination.
inline bento::Box backBox() { return {contentInset, headerButtonTop, backButtonWidth, headerButtonHeight}; }
inline bento::Box homeBox(int width) { return {width - contentInset - homeButtonWidth, headerButtonTop, homeButtonWidth, headerButtonHeight}; }
inline bento::Box previousBox(int height) { return {contentInset, height - 150, 96, 44}; }
inline bento::Box nextBox(int width, int height) { return {width - contentInset - 96, height - 150, 96, 44}; }
inline bento::Box optionsBox(int width, int height) { return {width - contentInset - 88, height - 88, 88, 44}; }

inline void button(GfxRenderer& r, bento::Box box, const char* label, bool active = false, bool outline = true) {
  const int maxWidth = box.w - 8;
  const bool compact = r.getTextWidth(labelFont, label, EpdFontFamily::BOLD) > maxWidth;
  const int font = compact ? SMALL_FONT_ID : labelFont;
  const auto style = compact ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD;
  if (active) r.fillRoundedRect(box.x, box.y, box.w, box.h, 8, Color::Black);
  if (outline) r.drawRoundedRect(box.x, box.y, box.w, box.h, 1, 8, true);
  const auto clipped = r.truncatedText(font, label, maxWidth, style);
  const int textWidth = r.getTextWidth(font, clipped.c_str(), style);
  r.drawText(font, box.x + (box.w - textWidth) / 2,
             box.y + (box.h - r.getLineHeight(font)) / 2, clipped.c_str(), !active, style);
}

inline void headerInBand(GfxRenderer& r, const char* title, const char* back, bool showHome, int buttonY, int bottom,
                         int rightReserve = 0) {
  const int width = r.getScreenWidth();
  drawSleepBentoFrame(r);
  const int left = contentInset + (back ? backButtonWidth + 8 : 0);
  const int right = width - contentInset - (showHome ? homeButtonWidth + 8 : 0) - rightReserve;
  const int maxWidth = right - left;
  const int font = fittingTitleFont(r, title, maxWidth);
  const auto label = r.truncatedText(font, title, maxWidth, EpdFontFamily::BOLD);
  const int textWidth = r.getTextWidth(font, label.c_str(), EpdFontFamily::BOLD);
  const int x = std::clamp((width - textWidth) / 2, left, std::max(left, right - textWidth));
  r.drawText(font, x, buttonY + (headerButtonHeight - r.getLineHeight(font)) / 2,
             label.c_str(), true, EpdFontFamily::BOLD);
  auto backArea = backBox();
  auto homeArea = homeBox(width);
  backArea.y = homeArea.y = buttonY;
  if (back) {
    const int available = backArea.w - 8;
    const bool fits = r.getTextWidth(labelFont, back, EpdFontFamily::BOLD) <= available ||
                      r.getTextWidth(SMALL_FONT_ID, back) <= available;
    button(r, backArea, fits ? back : "‹ Back", false, false);
  }
  if (showHome) button(r, homeArea, "Home");
  r.drawLine(contentInset, bottom - 1, width - contentInset - 1, bottom - 1, true);
  publishHeader(bottom);
}

inline void header(GfxRenderer& r, const char* title, const char* back = nullptr, bool showHome = true) {
  headerInBand(r, title, back, showHome, headerButtonTop, headerBottom);
}

inline constexpr int compactHeaderBottom = 72;
inline constexpr int compactButtonY = headerButtonTop;

inline bento::Box compactBackBox() {
  auto area = backBox();
  area.y = compactButtonY;
  return area;
}

inline bento::Box compactHomeBox(int width) {
  auto area = homeBox(width);
  area.y = compactButtonY;
  return area;
}

inline void compactHeader(GfxRenderer& r, const char* title, const char* back, int rightReserve = 0) {
  r.fillRect(0, 0, r.getScreenWidth(), compactHeaderBottom, false);
  headerInBand(r, title, back, true, compactButtonY, compactHeaderBottom, rightReserve);
}

// Reuse the existing mapped Back input for screens with legacy body controls.
inline void mappedCompactHeader(GfxRenderer& r, const char* title, const char* back = "‹ Back", bool showHome = true) {
  r.fillRect(0, 0, r.getScreenWidth(), compactHeaderBottom, false);
  headerInBand(r, title, back, showHome, compactButtonY, compactHeaderBottom);
  const auto left = compactBackBox();
  if (back) HeaderBackTapTarget::set(left.x, left.y, left.w, left.h);
  else HeaderBackTapTarget::clear();
  const auto right = compactHomeBox(r.getScreenWidth());
  if (showHome) HeaderHomeTapTarget::set(right.x, right.y, right.w, right.h);
  else HeaderHomeTapTarget::clear();
}

}  // namespace hellosticky::stationery
