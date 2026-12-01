#pragma once

namespace lock {
struct Cfg {
  int pinRotation = 1;
};
inline Cfg config() { return {}; }
}  // namespace lock
