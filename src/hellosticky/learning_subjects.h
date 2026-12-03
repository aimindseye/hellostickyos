#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace hellosticky::learning {
inline constexpr std::array<const char*, 5> subjectLabels{"ELA", "Math", "NJSLA", "Spiral Review", "Other"};
inline constexpr int otherSubject = subjectLabels.size() - 1;

inline bool startsSubject(std::string_view name, std::string_view prefix) {
  if (name.size() < prefix.size()) return false;
  for (std::size_t i = 0; i < prefix.size(); ++i) {
    const char c = name[i];
    if ((c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) != prefix[i]) return false;
  }
  if (name.size() == prefix.size()) return true;
  constexpr std::string_view separators = " _-.";
  return separators.find(name[prefix.size()]) != std::string_view::npos;
}

inline int subjectForDeck(std::string_view name) {
  if (startsSubject(name, "ela") || startsSubject(name, "english language arts")) return 0;
  if (startsSubject(name, "math") || startsSubject(name, "mathematics")) return 1;
  if (startsSubject(name, "njsla")) return 2;
  if (startsSubject(name, "spiral")) return 3;
  return otherSubject;
}
}  // namespace hellosticky::learning
