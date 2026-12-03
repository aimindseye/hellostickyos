#pragma once

#include <BoardConfig.h>
#include <HalClock.h>

#include "../../CrossPointSettings.h"
#include "../../components/HeaderBackTapTarget.h"
#include "../../components/UIScale.h"
#include "../../components/UITheme.h"
#include "PixelMenu.h"
#include "ToyboxTheme.h"

namespace pixelui {
inline void bindFonts(freeink::ui::GfxRendererTarget& target, GfxRenderer& renderer, bool = false) {
  toybox::ensureFonts(renderer);
  target.setFont(0, toybox::kButtonFontId);
  target.setFont(1, toybox::kUiFontId);
  target.setFont(2, toybox::kDisplayFontId);
  target.setFont(3, toybox::kTileFontId);
  target.setFont(4, toybox::kLibraryFontId);
  target.setFont(fui::HEADER_CLOCK_FONT, toybox::kButtonFontId);
}

// Keep the host's shared theme derivation on its original UI font bindings.
class FontScope {
 public:
  FontScope(fui::GfxRendererTarget& target, GfxRenderer& renderer, bool unicode = false) : target(target) {
    bindFonts(target, renderer, unicode);
  }
  ~FontScope() {
    const auto fonts = uiScaleSpec();
    target.setFont(0, fonts.smallFontId);
    target.setFont(1, fonts.bodyFontId);
    target.setFont(2, fonts.titleFontId);
    target.setFont(3, SMALL_FONT_ID);
    target.setFont(fui::GfxRendererTarget::FONT_CLOCK, UI_12_FONT_ID);
  }
  FontScope(const FontScope&) = delete;
  FontScope& operator=(const FontScope&) = delete;

 private:
  fui::GfxRendererTarget& target;
};

inline void drawHeader(GfxRenderer& renderer, Header model, fui::Rect* mark = nullptr,
                       fui::Rect* secondaryMark = nullptr) {
  auto target = toybox::makeTarget(renderer);
  bindFonts(target, renderer);
  const auto status = toybox::headerStatus(renderer);
  model.clockText = status.clock[0] ? status.clock : nullptr;
  model.battery = status.percent;
  model.charging = status.charging;
  model.showPercent = status.showPercent;
  model.wifi = status.wifi;
  model.bluetooth = status.bluetooth;
  model.compactBattery = true;
  model.compactPercent = true;
  header(target, target.deviceContext(), model, mark, secondaryMark);
}

inline void drawHeader(GfxRenderer& renderer, const char* title, bool unicode = false, const char* subtitle = nullptr,
                       bool regularTitle = false, bool homeBattery = false) {
  (void)unicode;  // The shared Noto bindings provide Unicode fallback for all headers.
  Header model;
  model.title = title;
  model.regularTitle = regularTitle;
  model.homeBattery = homeBattery && !chrome::lightHeader;
  model.rightLabel = subtitle;
  model.back = BoardConfig::hasTouch();
  drawHeader(renderer, model);
}
}  // namespace pixelui
