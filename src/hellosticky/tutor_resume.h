#pragma once

#include <cstdint>

namespace hellosticky {

struct TutorResume {
  uint64_t lesson = 0;
  uint64_t attempt = 0;
  uint8_t phase = 0;
  uint8_t question = 0;
  uint8_t choice = 0;
  uint8_t score = 0;
};

TutorResume loadTutorResume();
bool saveTutorResume(const TutorResume& resume);
uint64_t newTutorAttempt();

}  // namespace hellosticky
