#pragma once
#include <cstdint>
#include "hk_sprites.h"

namespace hellosticky {

// Pass a lambda wrapping CrossNext's pixel draw: [&](int x, int y, bool black) { ... }
template <typename PixelFn>
inline void drawSprite(PixelFn&& setPixel, int x, int y, const Sprite1Bit& s, int scale = 1, bool black = true) {
  const int stride = (s.width + 7) / 8;
  for (int row = 0; row < s.height; ++row) {
    for (int col = 0; col < s.width; ++col) {
      uint8_t byte = pgm_read_byte(&s.data[row * stride + (col / 8)]);
      if (byte & (0x80 >> (col % 8))) {
        for (int sy = 0; sy < scale; ++sy) {
          for (int sx = 0; sx < scale; ++sx) {
            setPixel(x + col * scale + sx, y + row * scale + sy, black);
          }
        }
      }
    }
  }
}

template <typename PixelFn>
inline void drawRoundedRect(PixelFn&& setPixel, int x, int y, int w, int h, int r, bool black = true) {
  // Horizontal & vertical edges
  for (int i = x + r; i < x + w - r; ++i) {
    setPixel(i, y, black);
    setPixel(i, y + h - 1, black);
  }
  for (int j = y + r; j < y + h - r; ++j) {
    setPixel(x, j, black);
    setPixel(x + w - 1, j, black);
  }
  // Midpoint circle corners
  int cx = r, cy = 0, err = 1 - r;
  while (cx >= cy) {
    auto plotCorners = [&](int dx, int dy) {
      setPixel(x + r - dx,         y + r - dy,         black);
      setPixel(x + w - 1 - r + dx, y + r - dy,         black);
      setPixel(x + r - dx,         y + h - 1 - r + dy, black);
      setPixel(x + w - 1 - r + dx, y + h - 1 - r + dy, black);
    };
    plotCorners(cx, cy);
    plotCorners(cy, cx);
    ++cy;
    if (err < 0) err += 2 * cy + 1;
    else { --cx; err += 2 * (cy - cx) + 1; }
  }
}

// Sanrio-style double-line stationery border with corner motifs (800x480)
template <typename PixelFn>
inline void drawStationeryFrame(PixelFn&& setPixel, int w = 800, int h = 480) {
  drawRoundedRect(setPixel, 8, 8, w - 16, h - 16, 16, true);
  drawRoundedRect(setPixel, 14, 14, w - 28, h - 28, 12, true);
  // Corner accents: Star (TL), Apple (TR), Heart (BL), Milk (BR)
  drawSprite(setPixel, 22, 22, kSpriteStar, 1, true);
  drawSprite(setPixel, w - 34, 22, kSpriteApple, 1, true);
  drawSprite(setPixel, 22, h - 34, kSpriteHeart, 1, true);
  drawSprite(setPixel, w - 34, h - 34, kSpriteMilk, 1, true);
}

// Menu divider with centered pixel bow
template <typename PixelFn>
inline void drawBowDivider(PixelFn&& setPixel, int x, int y, int width) {
  const int mid = x + width / 2;
  for (int i = x; i < mid - 14; ++i) setPixel(i, y, true);
  for (int i = mid + 14; i < x + width; ++i) setPixel(i, y, true);
  drawSprite(setPixel, mid - 8, y - 6, kSpriteBow, 1, true);
}

// Cat-ear silhouette + left-ear bow framing the Standby Desk Clock box
template <typename PixelFn>
inline void drawCatEarClockFrame(PixelFn&& setPixel, int x, int y, int w, int h) {
  drawRoundedRect(setPixel, x, y, w, h, 24, true);
  drawRoundedRect(setPixel, x + 3, y + 3, w - 6, h - 6, 21, true);
  // Left & right triangular cat ears above top edge
  auto drawEar = [&](int baseX, int dir) {
    for (int i = 0; i < 36; ++i) {
      setPixel(baseX + dir * i, y - i, true);
      setPixel(baseX + dir * i + 1, y - i, true);
      setPixel(baseX + dir * (36 + i), y - 36 + i, true);
      setPixel(baseX + dir * (36 + i) + 1, y - 36 + i, true);
    }
  };
  drawEar(x + 36, 1);
  drawEar(x + w - 36, -1);
  // 2x scaled Bow perched on the left ear
  drawSprite(setPixel, x + 30, y - 22, kSpriteBow, 2, true);
}

}  // namespace hellosticky