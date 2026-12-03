#pragma once

#include <cstdint>
#include <string_view>

namespace hellosticky::parentpin {

enum class State { Unset, Set, Unavailable };
enum class Check { Accepted, Incorrect, TryLater, Unavailable };
inline constexpr int length = 6;

State state();
bool save(std::string_view pin);
Check verify(std::string_view pin, uint32_t now);

}  // namespace hellosticky::parentpin
