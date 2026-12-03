#include "tutor_resume.h"

#ifdef ARDUINO
#include <Preferences.h>
#include <esp_random.h>
#endif

namespace hellosticky {
namespace {
#ifndef ARDUINO
TutorResume nativeResume;
#endif
}

TutorResume loadTutorResume() {
#ifdef ARDUINO
  TutorResume resume{};
  Preferences prefs;
  if (prefs.begin("hellosticky", true) && prefs.getBytesLength("tutor2") == sizeof(resume)) {
    if (prefs.getBytes("tutor2", &resume, sizeof(resume)) != sizeof(resume)) return {};
  }
  return resume;
#else
  return nativeResume;
#endif
}

bool saveTutorResume(const TutorResume& resume) {
#ifdef ARDUINO
  Preferences prefs;
  return prefs.begin("hellosticky", false) && prefs.putBytes("tutor2", &resume, sizeof(resume)) == sizeof(resume);
#else
  nativeResume = resume;
  return true;
#endif
}

uint64_t newTutorAttempt() {
#ifdef ARDUINO
  return ((uint64_t(esp_random()) << 32) | esp_random()) | 1;
#else
  static uint64_t token = 0;
  return ++token;
#endif
}

}  // namespace hellosticky
