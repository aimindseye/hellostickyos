#pragma once

#include <GfxRenderer.h>
#include <HalClock.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "fontIds.h"
#include "hellosticky/hk_home_bento.h"

namespace hellosticky::stationery {

// Keep the shared decoration in the outer gutter so app content and touch
// geometry stay intact in both orientations.
inline constexpr int frameGutter = 6;

inline void drawFrame(const GfxRenderer& renderer) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  if (width < 48 || height < 48) return;
  renderer.drawRoundedRect(2, 2, width - 4, height - 4, 2, 11, true);
  renderer.drawRoundedRect(frameGutter - 1, frameGutter - 1, width - 2 * (frameGutter - 1),
                           height - 2 * (frameGutter - 1), 1, 8, true);
}

// The minimum book margin is 5 px. Use smaller corners so the frame stays
// outside both the text and the reader's pagination geometry.
inline void drawReadingFrame(const GfxRenderer& renderer) {
  const int w = renderer.getScreenWidth();
  const int h = renderer.getScreenHeight();
  renderer.drawRoundedRect(1, 1, w - 2, h - 2, 1, 4, true);
  renderer.drawRoundedRect(3, 3, w - 6, h - 6, 1, 2, true);
}

// Inset body frame for screens that explicitly reserve room for the bows.
inline void drawBodyFrame(GfxRenderer& renderer, int top) {
  constexpr int x = 14, bottomInset = 14;
  const int w = renderer.getScreenWidth() - x * 2;
  const int h = renderer.getScreenHeight() - top - bottomInset;
  if (w < 80 || h < 80) return;
  bento::drawRoundRect(renderer, x, top, w, h, 14, 2, true);
  bento::drawRoundRect(renderer, x + 5, top + 5, w - 10, h - 10, 11, 1, true);
  for (const int cx : {x + 14, x + w - 15}) {
    bento::drawMiniBow(renderer, cx, top + 12);
    bento::drawMiniBow(renderer, cx, top + h - 12);
  }
}

// Full Home-style double-line Stationery Bento frame with 4 corner bows
inline void drawSleepBentoFrame(GfxRenderer& renderer) {
  const int w = renderer.getScreenWidth();
  const int h = renderer.getScreenHeight();
  if (w < 80 || h < 80) return;
  const int fx = 12;
  const int fy = 14;
  const int fw = w - fx * 2;
  const int fh = h - fy * 2;
  bento::drawRoundRect(renderer, fx, fy, fw, fh, 14, 2, true);
  bento::drawRoundRect(renderer, fx + 5, fy + 5, fw - 10, fh - 10, 11, 1, true);
  bento::drawMiniBow(renderer, fx + 14, fy + 12);
  bento::drawMiniBow(renderer, fx + fw - 15, fy + 12);
  bento::drawMiniBow(renderer, fx + 14, fy + fh - 14);
  bento::drawMiniBow(renderer, fx + fw - 15, fy + fh - 14);
}

inline void drawStandbyClock(GfxRenderer& renderer) {
  char time[16];
  if (!halClock.formatTime(time, sizeof(time), SETTINGS.clockFormat == 1)) return;
  const int width = renderer.getScreenWidth();
  const int boxW = 164;
  const int boxH = 52;
  const int boxX = (width - boxW) / 2;
  const int boxY = renderer.getScreenHeight() - 88;
  renderer.fillRect(boxX, boxY, boxW, boxH, false);
  renderer.drawRoundedRect(boxX, boxY, boxW, boxH, 2, 12, true);
  const int lh = renderer.getLineHeight(UI_12_FONT_ID);
  const int textY = boxY + (boxH - lh) / 2;
  renderer.drawCenteredText(UI_12_FONT_ID, textY, time, true, EpdFontFamily::BOLD);
}
}  // namespace hellosticky::stationery
