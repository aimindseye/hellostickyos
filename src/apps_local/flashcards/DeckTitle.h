#pragma once

#include <algorithm>
#include <string>
#include <string_view>

namespace flashcards {
inline std::string displayDeckTitle(std::string_view name) {
  if (name.empty()) return "Untitled deck";
  const auto asciiLower = [](char c) -> char { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
  std::string slug(name);
  std::transform(slug.begin(), slug.end(), slug.begin(), asciiLower);

  bool filename = false;
  for (const std::string_view extension : {".tsv", ".csv", ".txt", ".apkg", ".colpkg", ".anki2", ".anki21"}) {
    if (!std::string_view(slug).ends_with(extension)) continue;
    slug.resize(slug.size() - extension.size());
    name.remove_suffix(extension.size());
    filename = true;
    break;
  }

  static constexpr struct {
    std::string_view stem;
    const char* title;
  } curriculum[] = {
      {"ela_1_reading_comp", "ELA 1: Reading Comprehension"},
      {"ela_2_ebsr_drills", "ELA 2: Evidence-Based Selected Response"},
      {"ela_3_language_conv", "ELA 3: Language & Conventions"},
      {"ela_4_writing_rubrics", "ELA 4: Writing Rubrics"},
      {"math_u1_decimals_fractions", "Unit 1: Decimals, Fractions & GCF/LCM"},
      {"math_u2_integers_coord", "Unit 2: Integers & Coordinate Plane"},
      {"math_u3_expressions", "Unit 3: Expressions & Exponents"},
      {"math_u4_equations_ineq", "Unit 4: Equations, Inequalities & Linear"},
      {"math_u5_ratios_rates", "Unit 5: Ratios, Rates & Conversions"},
      {"math_u6_percents", "Unit 6: Percents & Finance"},
      {"math_u7_stats", "Unit 7: Statistics & Data Displays"},
      {"math_u7_statistics", "Unit 7: Statistics & Data Displays"},
      {"math_u7_stats_data", "Unit 7: Statistics & Data Displays"},
      {"math_u8_geometry", "Unit 8: Grade 6 Geometry"},
  };
  for (const auto& deck : curriculum)
    if (slug == deck.stem) return deck.title;

  // Keep authored titles as given. For filenames, remove separators and
  // capitalize words when the source uses lowercase.
  if (!filename && name.find('_') == std::string_view::npos) return std::string(name);
  std::string title;
  title.reserve(name.size());
  bool newWord = true;
  for (char c : name) {
    if (c == '_' || c == ' ') {
      if (!newWord) title += ' ';
      newWord = true;
      continue;
    }
    title += newWord && c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
    newWord = false;
  }
  if (!title.empty() && title.back() == ' ') title.pop_back();
  return title.empty() ? "Untitled deck" : title;
}
}  // namespace flashcards
