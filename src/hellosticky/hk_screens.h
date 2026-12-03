#pragma once

#include <GfxRenderer.h>
#include <HalDisplay.h>

#include <algorithm>
#include <cstdint>

#include "hellosticky/hk_screen_splash.h"
#include "hellosticky/hk_screen_sleep.h"
#include "hellosticky/hk_screen_quest.h"

namespace hellosticky {
namespace screens {

inline void blitScaled1Bit(GfxRenderer& r, const uint8_t* bmp, int srcW, int srcH) {
  const int dstW = r.getScreenWidth();
  const int dstH = r.getScreenHeight();
  if (dstW <= 0 || dstH <= 0 || srcW <= 0 || srcH <= 0) return;

  // Fill margins with white first
  for (int y = 0; y < dstH; ++y) {
    for (int x = 0; x < dstW; ++x) {
      r.drawPixel(x, y, false);
    }
  }

  // Fit inside screen while preserving aspect ratio (with slight margin)
  const float availW = static_cast<float>(dstW - 12);
  const float availH = static_cast<float>(dstH - 12);
  const float scale = std::min(availW / static_cast<float>(srcW), availH / static_cast<float>(srcH));
  const int drawW = std::max(1, static_cast<int>(srcW * scale));
  const int drawH = std::max(1, static_cast<int>(srcH * scale));
  const int offX = (dstW - drawW) / 2;
  const int offY = (dstH - drawH) / 2;

  const int bpr = (srcW + 7) / 8;
  for (int dy = 0; dy < drawH; ++dy) {
    const int sy = std::min(srcH - 1, static_cast<int>(dy / scale));
    const uint8_t* srcRow = bmp + sy * bpr;
    for (int dx = 0; dx < drawW; ++dx) {
      const int sx = std::min(srcW - 1, static_cast<int>(dx / scale));
      if ((srcRow[sx >> 3] & (0x80 >> (sx & 7))) != 0) {
        r.drawPixel(offX + dx, offY + dy, true);
      }
    }
  }
}

inline void renderSplash(GfxRenderer& r) {
  blitScaled1Bit(r, kSplashArt, kSplashArt_W, kSplashArt_H);
}

inline void renderSleep(GfxRenderer& r) {
  blitScaled1Bit(r, kSleepArt, kSleepArt_W, kSleepArt_H);
}

inline void renderQuestComplete(GfxRenderer& r) {
  blitScaled1Bit(r, kQuestCompleteArt, kQuestCompleteArt_W, kQuestCompleteArt_H);
  r.displayBuffer(HalDisplay::HALF_REFRESH);
}

}  // namespace screens
}  // namespace hellosticky
