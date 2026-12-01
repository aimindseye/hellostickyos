// CrossNext bridge for PocketPlay App network/download/clock services (PocketBGG)
// Ported from PocketPlay (https://github.com/jsrijith/pocketplay) — MIT License
#include <Arduino.h>
#include <ResumableFetch.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <ctime>

#include "HalClock.h"
#include "core/clock.h"
#include "core/download.h"
#include "core/network.h"

namespace network {

State state() { return WiFi.status() == WL_CONNECTED ? State::Connected : State::Off; }

void turnOff() {
  if (WiFi.status() == WL_CONNECTED || WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(false);
    WiFi.mode(WIFI_OFF);
  }
}

void startScan() {}
void join(const char*, const char*, uint32_t) {}
bool update() { return false; }
ScanEntry* results(int& count) {
  count = 0;
  return nullptr;
}
const char* ssid() { return ""; }
void ipText(char* out, int size) {
  if (out && size > 0) out[0] = '\0';
}
int rssi() { return 0; }
const char* failureText() { return ""; }
Internet internet() { return WiFi.status() == WL_CONNECTED ? Internet::Reached : Internet::NotReached; }

}  // namespace network

namespace wallClock {

bool isSet() { return halClock.isAvailable() || std::time(nullptr) >= 1700000000L; }
const char* posixTz() {
  const char* tz = getenv("TZ");
  return (tz && *tz) ? tz : "UTC0";
}
void begin() {}
void setZone(int) {}
void saveToChip() {}

}  // namespace wallClock

namespace download {

namespace {

constexpr uint32_t kTaskStackBytes = 16384;
constexpr UBaseType_t kTaskPriority = 1;
constexpr int kTimeoutMs = 60000;
constexpr uint32_t kStopWaitMs = 5000;
constexpr const char* kUserAgent = "CrossNext-PocketBGG";

std::atomic<State> currentState{State::Idle};
std::atomic<bool> cancelRequested{false};
std::atomic<int> lastStatus{0};

TaskHandle_t task = nullptr;
const char* currentUrl = nullptr;
Sink currentSink{};
Options currentOptions{};

class FullPowerRadio {
 public:
  FullPowerRadio() {
    if (esp_wifi_get_ps(&previous) != ESP_OK) previous = WIFI_PS_MIN_MODEM;
    esp_wifi_set_ps(WIFI_PS_NONE);
  }
  ~FullPowerRadio() { esp_wifi_set_ps(previous); }

 private:
  wifi_ps_type_t previous = WIFI_PS_MIN_MODEM;
};

bool runFetch() {
  FullPowerRadio fullPower;

  freeink::FetchSink sink;
  sink.write = [](const uint8_t* data, size_t size) { return currentSink.write(currentSink.context, data, size); };
  sink.rewind = [] {
    currentSink.restart(currentSink.context);
    return true;
  };

  const auto configure = [](freeink::SecureHttpClient& http, bool sameOrigin) {
    http.setTimeout(kTimeoutMs);
    if (currentOptions.rootCa != nullptr) {
      http.setCACert(currentOptions.rootCa);
    } else {
      http.setInsecure();
    }
    http.setUserAgent(kUserAgent);
    if (sameOrigin && currentOptions.headerName != nullptr && currentOptions.headerValue != nullptr) {
      http.addHeader(currentOptions.headerName, currentOptions.headerValue);
    }
  };

  const freeink::FetchResult result =
      freeink::fetchResumable(currentUrl, freeink::FetchOptions{}, configure, sink, [] { return cancelRequested.load(); });

  lastStatus = result.status < 0 ? 0 : result.status;
  return result.complete && !result.aborted && !result.stopped && result.status >= 200 && result.status < 300;
}

void runTask(void*) {
  const bool ok = runFetch();
  currentState = ok ? State::Done : State::Failed;
  task = nullptr;
  vTaskDelete(nullptr);
}

}  // namespace

bool start(const char* url, const Sink& sink, const Options& options) {
  if (currentState == State::Running) return false;
  if (network::state() != network::State::Connected) return false;

  currentUrl = url;
  currentSink = sink;
  currentOptions = options;
  cancelRequested = false;
  lastStatus = 0;
  currentState = State::Running;
  if (xTaskCreate(runTask, "bgg_dl", kTaskStackBytes, nullptr, kTaskPriority, &task) != pdPASS) {
    currentState = State::Failed;
    return false;
  }
  return true;
}

State state() { return currentState; }
int httpStatus() { return lastStatus; }
void requestCancel() { cancelRequested = true; }

void stopForSleep() {
  if (currentState != State::Running) return;
  cancelRequested = true;
  const uint32_t startMs = millis();
  while (currentState == State::Running && millis() - startMs < kStopWaitMs) {
    delay(10);
  }
  if (currentState == State::Running && task != nullptr) {
    vTaskDelete(task);
    task = nullptr;
    currentState = State::Failed;
  }
}

}  // namespace download
