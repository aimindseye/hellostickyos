#pragma once

#include <FreeInkUI.h>

#include "../../lib/GfxRenderer/ChromeRegion.h"

namespace hellosticky::stationery {
namespace ui = freeink::ui;

inline constexpr int cornerRadius = 12;
inline constexpr auto ink = ui::Paint::solid(ui::Color::Black);
inline constexpr auto paper = ui::Paint::solid(ui::Color::White);

// App headers are painted with their final ink and paper colors. The renderer
// can still compensate for Night Mode without applying the old light-header
// conversion a second time.
inline void publishHeader(int bottom) {
  chrome::headerHeight = bottom;
  chrome::framebufferLightHeader = false;
}

// Draw the stationery divider in the bottom rows reserved by app headers.
inline void headerRule(ui::DrawTarget& target, ui::Rect band, bool light = true) {
  if (band.width < 80 || band.height < 16) return;
  const auto& foreground = light ? ink : paper;
  const auto& background = light ? paper : ink;
  const int y = band.bottom() - 5;
  const int center = band.x + band.width / 2;
  target.fill(ui::makeRect(band.x + 14, y, band.width - 28, 1), foreground);
  target.fill(ui::makeRect(center - 12, y - 5, 25, 10), background);
  target.stroke(ui::makeRect(center - 11, y - 4, 9, 8), foreground, 1, 3);
  target.stroke(ui::makeRect(center + 3, y - 4, 9, 8), foreground, 1, 3);
  target.fill(ui::makeRect(center - 2, y - 2, 5, 5), foreground, 2);
}

inline void outlinedSelection(ui::StyleSet& styles) {
  styles.selected = styles.normal;
  styles.selected.borderWidth = 3;
  styles.focused = styles.active = styles.selected;
}
}  // namespace hellosticky::stationery
