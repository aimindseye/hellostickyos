#pragma once

#include <GfxRenderer.h>

#include "apps_local/ui/PixelMenuTheme.h"
#include "fontIds.h"
#include "components/HeaderBackTapTarget.h"
#include "hellosticky/stationery_shell.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"

namespace hellosticky::gameui {

inline int contentTop(const GfxRenderer& renderer) {
  if (BoardConfig::isSticky()) return stationery::compactHeaderBottom + 38;
  int top, right, bottom, left;
  renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  return top + cds::kHeaderVisibleHeight + 32;
}

inline void drawHeader(GfxRenderer& renderer, const char* title, const char* status) {
  if (BoardConfig::isSticky()) {
    stationery::compactHeader(renderer, title, "‹ Back");
    renderer.drawCenteredText(stationery::labelFont, stationery::compactHeaderBottom + 6, status);
    return;
  }
  pixelui::Header header;
  header.title = title;
  header.back = BoardConfig::hasTouch();
  header.trailingLabel = status;
  pixelui::drawHeader(renderer, header);
  stationery::drawBodyFrame(renderer, contentTop(renderer) - 26);
}

inline void drawCentered(GfxRenderer& renderer, int font, int y, const char* text,
                         EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int width = renderer.getScreenWidth() - 72;
  if (renderer.getTextWidth(font, text, style) > width) font = UI_10_FONT_ID;
  const auto label = renderer.truncatedText(font, text, width, style);
  renderer.drawCenteredText(font, y, label.c_str(), true, style);
}

inline void drawFooter(GfxRenderer& renderer, const char* hint) {
  const int y = renderer.getScreenHeight() - 54;
  bento::hline(renderer, 48, y - 8, renderer.getScreenWidth() - 96, true);
  drawCentered(renderer, UI_10_FONT_ID, y, hint);
}

inline void drawButton(GfxRenderer& r, const bento::Box& b, const char* label, bool selected, bool filled = false) {
  if (filled) {
    bento::fillRoundRect(r, b.x, b.y, b.w, b.h, stationery::cornerRadius, true);
  } else {
    bento::drawRoundRect(r, b.x, b.y, b.w, b.h, stationery::cornerRadius, selected ? 4 : 2, true);
  }
  const auto fitted = r.truncatedText(UI_10_FONT_ID, label, b.w - 16, EpdFontFamily::BOLD);
  const int tw = r.getTextWidth(UI_10_FONT_ID, fitted.c_str(), EpdFontFamily::BOLD);
  const int lh = r.getLineHeight(UI_10_FONT_ID);
  r.drawText(UI_10_FONT_ID, b.x + (b.w - tw) / 2, b.y + (b.h - lh) / 2, fitted.c_str(), !filled, EpdFontFamily::BOLD);
}

inline void drawCompactGameHeader(GfxRenderer& r, const char* title) {
  stationery::compactHeader(r, title, "‹ Back");
  const auto back = stationery::compactBackBox();
  HeaderBackTapTarget::set(back.x, back.y, back.w, back.h);
}

inline bool homeTapped(GfxRenderer& r, MappedInputManager& input) {
  if (!BoardConfig::isSticky()) return false;
  int x = 0, y = 0;
  if (!input.wasScreenTapped(x, y) || !stationery::compactHomeBox(r.getScreenWidth()).contains(x, y)) return false;
  activityManager.goHome();
  return true;
}

inline bool handleHeaderTap(GfxRenderer& r, int x, int y) {
  if (!BoardConfig::isSticky()) return false;
  if (stationery::compactHomeBox(r.getScreenWidth()).contains(x, y)) {
    activityManager.goHome();
    return true;
  }
  return false;
}

}  // namespace hellosticky::gameui
