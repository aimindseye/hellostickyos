#pragma once

#include "MenuFontStyle.h"

namespace interfacetheme {
enum class Style : uint8_t { Framed, Carousel, Picco, Licorice, Count };
enum class Override : uint8_t { General, Framed, Carousel, Picco, Licorice, Count };
constexpr Override normalized(uint8_t value) {
  return value < uint8_t(Override::Count) ? Override(value) : Override::General;
}
constexpr Style homeStyle(uint8_t) { return Style::Picco; }
constexpr Style apply(Style, uint8_t) { return Style::Picco; }
constexpr Style resolve(uint8_t, uint8_t, menufont::Section, uint8_t) { return Style::Picco; }
constexpr bool light(Style) { return true; }
}  // namespace interfacetheme
