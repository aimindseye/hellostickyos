#pragma once
#include <cstdint>

#include "canvas.h"

inline constexpr uint8_t kFontWidth = 5;
inline constexpr uint8_t kFontHeight = 7;
inline constexpr uint8_t kFontSpacing = 1;

struct FontGlyph {
  uint8_t columns[kFontWidth] = {};
};

inline const FontGlyph& font_get_glyph(char) {
  static constexpr FontGlyph kEmpty{};
  return kEmpty;
}

inline void font_draw_text(Canvas&, int, int, const char*, uint8_t, GrayLevel) {}
