// HalStorage-backed drop-in replacement for ESP32 Arduino Preferences.h
// Used by ported Toybox games & utilities inside CrossNext native modules.
#pragma once
#define _PREFERENCES_H_
#define _Preferences_h_

#include <Arduino.h>
#include <HalStorage.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

class Preferences {
 public:
  bool begin(const char* name, bool readOnly = false) {
    readOnly_ = readOnly;
    std::snprintf(path_, sizeof(path_), "/.crosspoint/tb_%s.kv", name ? name : "prefs");
    data_.clear();
    dirty_ = false;
    HalFile f;
    if (!Storage.openFileForRead("ToyboxPrefs", path_, f)) return true;
    uint32_t magic = 0;
    uint32_t count = 0;
    if (f.read(reinterpret_cast<uint8_t*>(&magic), 4) != 4 || magic != 0x54424B56u ||
        f.read(reinterpret_cast<uint8_t*>(&count), 4) != 4 || count > 512) {
      f.close();
      return true;
    }
    for (uint32_t i = 0; i < count; ++i) {
      uint16_t klen = 0, vlen = 0;
      if (f.read(reinterpret_cast<uint8_t*>(&klen), 2) != 2 ||
          f.read(reinterpret_cast<uint8_t*>(&vlen), 2) != 2 || klen > 64 || vlen > 16384) {
        break;
      }
      std::string k(klen, '\0');
      std::vector<uint8_t> v(vlen);
      if (klen > 0 && f.read(reinterpret_cast<uint8_t*>(&k[0]), klen) != klen) break;
      if (vlen > 0 && f.read(v.data(), vlen) != vlen) break;
      data_[std::move(k)] = std::move(v);
    }
    f.close();
    return true;
  }

  void end() { flush(); }

  void flush() {
    if (!dirty_ || readOnly_ || path_[0] == '\0') return;
    Storage.ensureDirectoryExists("/.crosspoint");
    HalFile f;
    if (!Storage.openFileForWrite("ToyboxPrefs", path_, f)) return;
    const uint32_t magic = 0x54424B56u;
    const uint32_t count = static_cast<uint32_t>(data_.size());
    f.write(reinterpret_cast<const uint8_t*>(&magic), 4);
    f.write(reinterpret_cast<const uint8_t*>(&count), 4);
    for (const auto& kv : data_) {
      const uint16_t klen = static_cast<uint16_t>(kv.first.size());
      const uint16_t vlen = static_cast<uint16_t>(kv.second.size());
      f.write(reinterpret_cast<const uint8_t*>(&klen), 2);
      f.write(reinterpret_cast<const uint8_t*>(&vlen), 2);
      if (klen > 0) f.write(reinterpret_cast<const uint8_t*>(kv.first.data()), klen);
      if (vlen > 0) f.write(kv.second.data(), vlen);
    }
    f.close();
    dirty_ = false;
  }

  bool isKey(const char* key) const { return key && data_.find(key) != data_.end(); }

  bool remove(const char* key) {
    if (!key) return false;
    auto it = data_.find(key);
    if (it == data_.end()) return false;
    data_.erase(it);
    dirty_ = true;
    return true;
  }

  bool getBool(const char* key, bool def = false) const {
    uint8_t v = def ? 1 : 0;
    return getPod(key, v) ? (v != 0) : def;
  }
  size_t putBool(const char* key, bool val) {
    uint8_t v = val ? 1 : 0;
    return putPod(key, v);
  }

  int32_t getInt(const char* key, int32_t def = 0) const {
    int32_t v = def;
    return getPod(key, v) ? v : def;
  }
  size_t putInt(const char* key, int32_t val) { return putPod(key, val); }

  uint32_t getUInt(const char* key, uint32_t def = 0) const {
    uint32_t v = def;
    return getPod(key, v) ? v : def;
  }
  size_t putUInt(const char* key, uint32_t val) { return putPod(key, val); }

  float getFloat(const char* key, float def = 0.0f) const {
    float v = def;
    return getPod(key, v) ? v : def;
  }
  size_t putFloat(const char* key, float val) { return putPod(key, val); }

  String getString(const char* key, const char* def = "") const {
    if (!key) return String(def);
    auto it = data_.find(key);
    if (it == data_.end()) return String(def);
    return String(reinterpret_cast<const char*>(it->second.data()));
  }
  size_t getString(const char* key, char* value, size_t maxLen) const {
    if (!value || maxLen == 0) return 0;
    value[0] = '\0';
    if (!key) return 0;
    auto it = data_.find(key);
    if (it == data_.end() || it->second.empty()) return 0;
    size_t n = it->second.size();
    while (n > 0 && it->second[n - 1] == 0) --n;
    if (n >= maxLen) n = maxLen - 1;
    std::memcpy(value, it->second.data(), n);
    value[n] = '\0';
    return n;
  }
  size_t putString(const char* key, const char* value) {
    if (!key || !value) return 0;
    const size_t n = std::strlen(value);
    return putBytes(key, value, n + 1);
  }
  size_t putString(const char* key, const String& value) { return putString(key, value.c_str()); }

  size_t getBytesLength(const char* key) const {
    if (!key) return 0;
    auto it = data_.find(key);
    return it == data_.end() ? 0 : it->second.size();
  }
  size_t getBytes(const char* key, void* buf, size_t maxLen) const {
    if (!key || !buf || maxLen == 0) return 0;
    auto it = data_.find(key);
    if (it == data_.end()) return 0;
    const size_t n = it->second.size() < maxLen ? it->second.size() : maxLen;
    if (n > 0) std::memcpy(buf, it->second.data(), n);
    return n;
  }
  size_t putBytes(const char* key, const void* value, size_t len) {
    if (!key || (!value && len > 0)) return 0;
    auto& dst = data_[key];
    const auto* src = reinterpret_cast<const uint8_t*>(value);
    if (dst.size() == len && (len == 0 || std::memcmp(dst.data(), src, len) == 0)) return len;
    dst.assign(src, src + len);
    dirty_ = true;
    return len;
  }

 private:
  template <typename T>
  bool getPod(const char* key, T& out) const {
    if (!key) return false;
    auto it = data_.find(key);
    if (it == data_.end() || it->second.size() != sizeof(T)) return false;
    std::memcpy(&out, it->second.data(), sizeof(T));
    return true;
  }
  template <typename T>
  size_t putPod(const char* key, const T& val) {
    return putBytes(key, &val, sizeof(T));
  }

  char path_[80] = {};
  bool readOnly_ = false;
  bool dirty_ = false;
  std::map<std::string, std::vector<uint8_t>> data_;
};
