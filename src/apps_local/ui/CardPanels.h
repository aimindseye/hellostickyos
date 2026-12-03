#include "StatusBattery.h"
#pragma once
#include "GameGuide.h"
#include "ReferenceArt.h"
#include "UnifiedDesignTokens.h"

namespace cardpanel {
namespace fui = freeink::ui;
inline fui::Rect begin(toybox::Screen& s, const char* title, int actionReserve = 0) {
  const auto safe = s.device().safeRect();
  const int h = safe.y + 56;
  hellosticky::stationery::publishHeader(h);
  const auto bgPaint = chrome::lightHeader ? dashboard::paper : dashboard::ink;
  const auto fgPaint = chrome::lightHeader ? dashboard::ink : dashboard::paper;
  const auto fgColor = chrome::lightHeader ? fui::Color::Black : fui::Color::White;

  s.target().fill(fui::makeRect(0, 0, s.device().width, h), bgPaint);
  const auto back = fui::makeRect(safe.x, safe.y, backui::kWidth, h);
  backui::paint(s.target(), back, chrome::lightHeader);
  backui::publish(s.device().hasTouch, back);
  int right = safe.right() - 20;
  const auto status = s.headerStatus();
  if (status.percent >= 0) {
    const int iconY = safe.y + (56 - cds::kBatteryHeight) / 2;
    const auto battery = fui::makeRect(right - cds::kBatteryWidth - cds::kBatteryCapWidth, iconY,
                                       cds::kBatteryWidth, cds::kBatteryHeight);
    cds::paintBattery(s.target(), battery, {status.percent, status.charging, fgColor});
    right = battery.x - cds::kBatteryPercentGap;
    if (status.showPercent) {
      char label[8];
      std::snprintf(label, sizeof(label), "%d%%", std::clamp(status.percent, 0, 100));
      dashboard::text(s, fui::makeRect(right - 54, safe.y, 54, 56), label, 0, fui::TextAlign::Right,
                      !chrome::lightHeader);
      right -= 64;
    }
  }
  if (actionReserve > 0) right = std::min(right, safe.right() - actionReserve - 12);
  const int left = back.right() + 6;
  fui::TextStyle titleStyle;
  titleStyle.font = 1;
  titleStyle.bold = true;
  char titleLabel[96];
  if (chrome::lightHeader)
    pixelui::copyNatural(titleLabel, sizeof(titleLabel), title);
  else
    pixelui::copyCaps(titleLabel, sizeof(titleLabel), title);
  const int titleEnd = left + s.target().measureText(1, titleLabel, titleStyle).width + 14;
  fui::TextStyle clockStyle;
  clockStyle.font = fui::HEADER_CLOCK_FONT;
  clockStyle.color = fgColor;
  const auto clock = fui::headerClockRect(
      s.target(), fui::makeRect(titleEnd, safe.y, std::max(0, right - titleEnd), 56), status.clock, clockStyle);
  if (!clock.empty()) {
    s.target().text(clock, status.clock, clockStyle);
    right = clock.x - 14;
  }
  // Compact boards give their fixed action buttons precedence over the title.
  if (!actionReserve || s.target().measureText(3, titleLabel, {}).width <= right - left)
    dashboard::text(s, fui::makeRect(left, safe.y, std::max(0, right - left), 56), titleLabel, 1, fui::TextAlign::Left,
                    !chrome::lightHeader);
  hellosticky::stationery::headerRule(s.target(), fui::makeRect(safe.x, safe.y, safe.width, h - safe.y),
                                     chrome::lightHeader);
  const auto body = fui::makeRect(safe.x + 12, h + 12, safe.width - 24, safe.bottom() - h - 24);
  s.setContentMarginAbsolute(
      {body.y, int16_t(s.device().width - body.right()), int16_t(s.device().height - body.bottom()), body.x});
  return body;
}
inline void title(toybox::Screen& s, fui::Rect r, const char* label) {
  dashboard::text(s, r, label, 2, fui::TextAlign::Left);
}
inline void choice(toybox::Screen& s, fui::Rect r, const char* label, fui::ActionId action, int value, bool selected) {
  dashboard::button(s, r, label, action, value, selected, nullptr, 1);
}
inline void setting(toybox::Screen& s, fui::Rect r, const char* label, const char* const* values, int count,
                    int selected, fui::ActionId action, int first) {
  dashboard::frame(s, r);
  const int split = r.x + r.width * (count == 3 ? 45 : 59) / 100;
  dashboard::text(s, fui::makeRect(r.x + 14, r.y, split - r.x - 24, r.height), label, 1, fui::TextAlign::Left);
  const int gap = 8, width = (r.right() - split - 12 - gap * (count - 1)) / count;
  for (int n = 0; n < count; ++n) {
    if (chrome::lightHeader)
      dashboard::segment(s, fui::makeRect(split, r.y + 8, r.right() - split - 12, r.height - 16), n, count, values[n],
                         action, first + n, n == selected, 1);
    else
      choice(s, fui::makeRect(split + n * (width + gap), r.y + 8, width, r.height - 16), values[n], action, first + n,
             n == selected);
  }
}
inline void stats(toybox::Screen& s, fui::Rect r, const char* const* labels, const int* values) {
  dashboard::frame(s, r);
  for (int n = 0; n < 3; ++n) {
    auto cell = fui::makeRect(r.x + n * r.width / 3, r.y, r.width / 3, r.height);
    if (n) s.target().line({cell.x, int16_t(cell.y + 10)}, {cell.x, int16_t(cell.bottom() - 10)}, 2, dashboard::ink);
    dashboard::text(s, fui::makeRect(cell.x + 4, cell.y + 6, cell.width - 8, 24), labels[n], 0);
    char value[12];
    if (values[n] < 0)
      std::snprintf(value, sizeof(value), "--");
    else
      std::snprintf(value, sizeof(value), "%d", values[n]);
    dashboard::digits(s, fui::makeRect(cell.x + 8, cell.y + 36, cell.width - 16, cell.height - 48), value);
  }
}
inline void crown(toybox::Screen& s, fui::Rect r) {
  const int x = r.x, y = r.y, w = r.width, h = r.height;
  s.target().fill(fui::makeRect(x + 2, y + h / 2, w - 4, h / 3), dashboard::ink);
  for (int n = 0; n < 3; ++n)
    s.target().triangle({int16_t(x + 2 + n * w / 3), int16_t(y + 2)}, {int16_t(x + n * w / 3), int16_t(y + h * 2 / 3)},
                        {int16_t(x + (n + 1) * w / 3), int16_t(y + h * 2 / 3)}, dashboard::ink);
}
inline void lesson(toybox::Screen& s, fui::Rect r, const char* heading, const fui::BitmapRef& art,
                   const char* caption) {
  dashboard::frame(s, r);
  const bool compact = r.height < 180;
  const int titleH = compact ? 28 : 34, captionH = compact ? 56 : 64;
  dashboard::text(s, fui::makeRect(r.x + 8, r.y + 4, r.width - 16, titleH), heading, 1);
  referenceart::draw(s, fui::makeRect(r.x + 16, r.y + titleH + 10, r.width - 32, r.height - titleH - captionH - 20),
                     art);
  guideui::text(s, fui::makeRect(r.x + 10, r.bottom() - captionH - 4, r.width - 20, captionH), caption, 2,
                fui::TextAlign::Center, 4);
}
}  // namespace cardpanel
