#pragma once
#include "../../../lib/GfxRenderer/ChromeRegion.h"
#include "PixelMenu.h"
namespace settingsui {
inline void styleRows(freeink::ui::ListProps& p, bool boxed = false) {
  pixelui::styleList(p, true);
  p.rowHeight = 60;
  p.rowPaddingY = 4;
  p.iconSize = 52;
  p.textGap = 16;
  p.sidePadding = 18;
  p.labelText.font = 0;
  p.labelText.bold = false;
  p.labelText.maxLines = 3;
  p.subtitleText.font = 3;
  p.subtitleText.maxLines = 2;
  p.valueText.font = 0;
  p.valueText.maxLines = 3;
  p.headerText.font = 0;
  p.headerText.bold = true;
  p.headerUnderline = false;
  p.headerRowHeight = 32;
  p.sectionGap = 8;
  p.rowStyles.normal.borderWidth = 1;
  p.trailingCentered = true;
  p.checkboxCheckmark = true;
  if (boxed) {
    p.toggleCheckbox = true;
    p.toggleWidth = p.toggleHeight = 38;
    p.rowStyles = toybox::rowStyles();
    p.rowStyles.normal.borderWidth = 1;
    p.rowRadius = p.rowStyles.normal.radius = hellosticky::stationery::cornerRadius;
    p.rowGap = 6;
    hellosticky::stationery::outlinedSelection(p.rowStyles);
    p.rowStyles.focused = p.rowStyles.active = p.rowStyles.selected;
    p.selectionMarker = freeink::ui::SelectionMarker::None;
    p.separatorPaint = freeink::ui::Paint::solid(freeink::ui::Color::Transparent);
  } else if (chrome::lightHeader) {
    // FORK: the Sticky's light settings rows keep their v1.4 density -- two
    // lines of label and subtitle, a one-line value and 42 px icons -- so a
    // long Vietnamese row never grows a page off the bottom of the screen.
    p.iconSize = 42;
    p.labelText.font = 0;
    p.labelText.maxLines = 2;
    p.subtitleText.font = 4;
    p.subtitleText.maxLines = 2;
    p.valueText.font = 0;
    p.valueText.maxLines = 1;
    p.rowHeight = 70;
    p.rowPaddingY = 10;
    p.headerText.bold = true;
    p.separatorPaint = freeink::ui::Paint::dither(freeink::ui::Color::DarkGray);
    p.rowStyles.normal.borderWidth = 0;
    p.rowStyles.normal.background = freeink::ui::Paint::solid(freeink::ui::Color::White);
    p.rowStyles.normal.foreground = freeink::ui::Paint::solid(freeink::ui::Color::Black);
    pixelui::styleListFocus(p);
  }
}
template <typename Screen>
void drawRows(Screen& screen, freeink::ui::ListProps& props, bool home) {
  if (chrome::lightHeader)
    screen.list(props);
  else
    pixelui::list(screen, props, false, true, pixelui::kBorder, true, !home);
}
}  // namespace settingsui
