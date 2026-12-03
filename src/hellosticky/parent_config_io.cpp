#include "parent_config_io.h"

#include <ArduinoJson.h>
#include <HalStorage.h>

#include "sd_paths.h"
#include "study_gate.h"

namespace hellosticky {
namespace {

constexpr size_t maxBytes = 32768;

bool readConfigFile(const std::string& path, std::string& json) {
  return Storage.readFileToString("HKCF", path, maxBytes, json);
}

template <typename Value>
bool save(const char* group, const char* subgroup, const char* field, Value value) {
  const std::string path = sd::parentConfig();
  const std::string previous = path + ".bak";
  const std::string temporary = path + ".tmp";
  std::string raw;
  JsonDocument doc;
  if (Storage.exists(path.c_str()) || Storage.exists(previous.c_str())) {
    if (!readParentConfig(raw) || deserializeJson(doc, raw) || !doc.is<JsonObject>()) return false;
  }
  const bool assigned = subgroup ? doc[group][subgroup][field].set(value) : doc[group][field].set(value);
  if (!assigned || doc.overflowed()) return false;
  std::string updated;
  serializeJsonPretty(doc, updated);
  if (updated.empty() || updated.size() > maxBytes) return false;

  const auto folder = path.substr(0, path.rfind('/'));
  if (!Storage.exists(folder.c_str()) && !Storage.mkdir(folder.c_str())) return false;
  {
    HalFile file;
    if (!Storage.openFileForWrite("HKCF", temporary, file) ||
        file.write(updated.data(), updated.size()) != updated.size()) return false;
    file.flush();
  }
  std::string staged;
  if (!readConfigFile(temporary, staged) || staged != updated) return false;
  if (Storage.exists(path.c_str())) {
    if (Storage.exists(previous.c_str()) && !Storage.remove(previous.c_str())) return false;
    if (!Storage.rename(path.c_str(), previous.c_str())) return false;
  }
  if (!Storage.rename(temporary.c_str(), path.c_str())) {
    if (Storage.exists(previous.c_str())) Storage.rename(previous.c_str(), path.c_str());
    return false;
  }
  return StudyGate::instance().loadParentConfig(updated.c_str());
}

}  // namespace

bool readParentConfig(std::string& json) {
  const std::string path = sd::parentConfig();
  return Storage.exists(path.c_str()) ? readConfigFile(path, json) : readConfigFile(path + ".bak", json);
}

bool saveParentSetting(const char* group, const char* subgroup, const char* field, int value) {
  return save(group, subgroup, field, value);
}

bool saveParentSetting(const char* group, const char* field, bool value) {
  return save(group, nullptr, field, value);
}

bool saveParentSetting(const char* group, const char* field, std::string_view value) {
  return save(group, nullptr, field, std::string(value));
}

}  // namespace hellosticky
