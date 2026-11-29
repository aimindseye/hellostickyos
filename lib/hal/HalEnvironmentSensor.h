#pragma once

#include <BoardConfig.h>

#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
#include <EnvironmentSensor.h>
#endif

class HalEnvironmentSensor {
 public:
  struct Reading {
    float tempC = 0.0f;
    float humidityPct = 0.0f;
  };

  bool begin() {
#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
    if (!BoardConfig::hasTempHumidity()) return false;
    if (sensor_.present()) return true;
    return sensor_.begin();
#else
    return false;
#endif
  }

  bool available() const {
#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
    return sensor_.present();
#else
    return false;
#endif
  }

  bool read(Reading& out) {
#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
    if (!begin()) return false;
    return sensor_.read(out.tempC, out.humidityPct);
#else
    (void)out;
    return false;
#endif
  }

 private:
#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
  EnvironmentSensor sensor_;
#endif
};

inline HalEnvironmentSensor halEnvironmentSensor;
