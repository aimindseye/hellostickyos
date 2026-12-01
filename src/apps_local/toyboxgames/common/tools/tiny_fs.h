// HalStorage-backed replacement for Toybox tiny_fs.h
#pragma once
#include <Arduino.h>
#include <HalStorage.h>

#include <cstdlib>
#include <cstring>

namespace tfs {

inline void mapPath(const char* path, char* out, size_t cap) {
  if (!path) path = "";
  if (path[0] == '/') ++path;
  snprintf(out, cap, "/.crosspoint/toyboxfs/%s", path);
}

inline bool begin() {
  Storage.ensureDirectoryExists("/.crosspoint");
  Storage.ensureDirectoryExists("/.crosspoint/toyboxfs");
  Storage.ensureDirectoryExists("/.crosspoint/toyboxfs/picker");
  return true;
}

inline bool read(const char* path, String& out) {
  char p[128];
  mapPath(path, p, sizeof(p));
  HalFile f;
  if (!Storage.openFileForRead("ToyboxFS", p, f)) return false;
  const size_t sz = static_cast<size_t>(f.size());
  out = "";
  if (sz == 0) {
    f.close();
    return true;
  }
  out.reserve(sz + 1);
  char buf[256];
  size_t left = sz;
  while (left > 0) {
    const size_t chunk = left < sizeof(buf) ? left : sizeof(buf);
    const int n = f.read(reinterpret_cast<uint8_t*>(buf), chunk);
    if (n <= 0) break;
    out.concat(buf, static_cast<unsigned int>(n));
    left -= static_cast<size_t>(n);
  }
  f.close();
  return true;
}

inline char* readAlloc(const char* path, size_t& lenOut) {
  lenOut = 0;
  char p[128];
  mapPath(path, p, sizeof(p));
  HalFile f;
  if (!Storage.openFileForRead("ToyboxFS", p, f)) return nullptr;
  const size_t sz = static_cast<size_t>(f.size());
  char* buf = reinterpret_cast<char*>(malloc(sz + 1));
  if (!buf) {
    f.close();
    return nullptr;
  }
  if (sz > 0) {
    const size_t n = f.read(reinterpret_cast<uint8_t*>(buf), sz);
    lenOut = n;
    buf[n] = 0;
  } else {
    buf[0] = 0;
  }
  f.close();
  return buf;
}

inline bool write(const char* path, const char* data, size_t len) {
  begin();
  char p[128];
  mapPath(path, p, sizeof(p));
  HalFile f;
  if (!Storage.openFileForWrite("ToyboxFS", p, f)) return false;
  bool ok = true;
  if (len > 0) {
    ok = (f.write(reinterpret_cast<const uint8_t*>(data), len) == len);
  }
  f.close();
  return ok;
}

inline bool remove(const char* path) {
  char p[128];
  mapPath(path, p, sizeof(p));
  return Storage.remove(p);
}

inline bool rename(const char* from, const char* to) {
  char p1[128], p2[128];
  mapPath(from, p1, sizeof(p1));
  mapPath(to, p2, sizeof(p2));
  return Storage.rename(p1, p2);
}

inline bool ensureDir(const char* path) {
  begin();
  char p[128];
  mapPath(path, p, sizeof(p));
  return Storage.ensureDirectoryExists(p);
}

inline bool exists(const char* path) {
  char p[128];
  mapPath(path, p, sizeof(p));
  return Storage.exists(p);
}

}  // namespace tfs
