#pragma once

#include <string>
#include <vector>

// A StarDict folder holding <stem>.idx plus <stem>.dict or <stem>.dict.dz.
struct DictionaryEntry {
  std::string name;  // subfolder name (shown to the user, stored in settings)
  std::string stem;  // index basename without .idx
};

namespace DictionaryRegistry {

// Scan the supported dictionary roots, including the Sticky SD layouts. Skip
// folders with multiple index stems and sort case-insensitively by name.
void discover(std::vector<DictionaryEntry>& out);

// Resolve a folder name to its extensionless base path.
// Returns false if the folder holds no usable dictionary in any root.
bool resolveBasePath(const char* folderName, std::string& basePathOut);

}  // namespace DictionaryRegistry
