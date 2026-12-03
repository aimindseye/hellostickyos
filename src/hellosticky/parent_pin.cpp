#include "parent_pin.h"

#include <algorithm>
#include <array>

#ifdef ARDUINO
#include <esp_random.h>
#include <mbedtls/pkcs5.h>
#include <nvs.h>
#endif

namespace hellosticky::parentpin {
namespace {

constexpr uint8_t maxFailures = 5;
constexpr uint32_t delayMs = 60000;
constexpr uint8_t version = 1;

struct Record {
  uint8_t format = version;
  uint8_t failures = 0;
  std::array<uint8_t, 16> salt{};
  std::array<uint8_t, 32> hash{};
};

uint32_t retryStarted = 0;
bool delaying = false;

#ifdef ARDUINO
constexpr char pinNamespace[] = "stickyparent";
constexpr char pinKey[] = "pin";

State read(Record& record) {
  nvs_handle_t handle;
  const auto opened = nvs_open(pinNamespace, NVS_READONLY, &handle);
  if (opened == ESP_ERR_NVS_NOT_FOUND) return State::Unset;
  if (opened != ESP_OK) return State::Unavailable;
  size_t size = sizeof(record);
  const auto result = nvs_get_blob(handle, pinKey, &record, &size);
  nvs_close(handle);
  if (result == ESP_ERR_NVS_NOT_FOUND) return State::Unset;
  return result == ESP_OK && size == sizeof(record) && record.format == version && record.failures <= maxFailures
             ? State::Set
             : State::Unavailable;
}

bool write(const Record& record) {
  nvs_handle_t handle;
  if (nvs_open(pinNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool ok = nvs_set_blob(handle, pinKey, &record, sizeof(record)) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

bool derive(std::string_view pin, const Record& record, decltype(Record::hash)& hash) {
  return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, reinterpret_cast<const uint8_t*>(pin.data()), pin.size(),
                                       record.salt.data(), record.salt.size(), 30000, hash.size(), hash.data()) == 0;
}
#else
// The native simulator has no device PIN store.
State read(Record&) { return State::Unavailable; }
bool write(const Record&) { return false; }
bool derive(std::string_view, const Record&, decltype(Record::hash)&) { return false; }
#endif

bool valid(std::string_view pin) {
  return pin.size() == length && std::all_of(pin.begin(), pin.end(), [](char c) { return c >= '0' && c <= '9'; });
}

}  // namespace

State state() {
  Record record;
  return read(record);
}

bool save(std::string_view pin) {
  if (!valid(pin)) return false;
  Record record;
#ifdef ARDUINO
  esp_fill_random(record.salt.data(), record.salt.size());
#endif
  if (!derive(pin, record, record.hash) || !write(record)) return false;
  delaying = false;
  return true;
}

Check verify(std::string_view pin, uint32_t now) {
  Record record;
  if (read(record) != State::Set) return Check::Unavailable;
  if (record.failures == maxFailures) {
    if (!delaying) {
      retryStarted = now;
      delaying = true;
    }
    if (now - retryStarted < delayMs) return Check::TryLater;
  }
  decltype(Record::hash) hash{};
  if (!valid(pin) || !derive(pin, record, hash)) return Check::Unavailable;
  uint8_t different = 0;
  for (size_t i = 0; i < hash.size(); ++i) different |= hash[i] ^ record.hash[i];
  if (different == 0) {
    if (record.failures) {
      record.failures = 0;
      if (!write(record)) return Check::Unavailable;
    }
    delaying = false;
    return Check::Accepted;
  }
  if (record.failures < maxFailures) {
    ++record.failures;
    if (!write(record)) return Check::Unavailable;
  }
  if (record.failures == maxFailures) {
    retryStarted = now;
    delaying = true;
    return Check::TryLater;
  }
  return Check::Incorrect;
}

}  // namespace hellosticky::parentpin
