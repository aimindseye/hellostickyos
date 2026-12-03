#pragma once

#include <FsHelpers.h>

#include <algorithm>
#include <string>

namespace hellosticky::reading {

inline std::string displayTitle(const std::string& path, const std::string& metadata) {
  auto fallback = FsHelpers::getFileNameWithoutExtension(path);
  if (!metadata.empty() && metadata != fallback) return metadata;
  std::replace(fallback.begin(), fallback.end(), '_', ' ');
  return fallback.empty() ? "Untitled book" : fallback;
}

}  // namespace hellosticky::reading
