#pragma once

#include <cstdint>
#include <string>

namespace hellosticky::reading {

struct OpenState {
  uint32_t sequence = 0;
  uint32_t modified = 0;
  bool hasProgress = false;
};

OpenState openState(const std::string& path);
void recordOpen(const std::string& path, uint32_t sequence);

}  // namespace hellosticky::reading
