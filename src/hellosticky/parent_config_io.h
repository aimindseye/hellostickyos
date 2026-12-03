#pragma once

#include <string>
#include <string_view>

namespace hellosticky {

bool readParentConfig(std::string& json);
bool saveParentSetting(const char* group, const char* subgroup, const char* field, int value);
bool saveParentSetting(const char* group, const char* field, bool value);
bool saveParentSetting(const char* group, const char* field, std::string_view value);

}  // namespace hellosticky
