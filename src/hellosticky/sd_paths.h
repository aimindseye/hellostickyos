#pragma once

#include <string>
#include <string_view>

namespace hellosticky::sd {

// Paths are relative to the mounted card. Select each input independently so
// a previous firmware's empty directories do not hide the user's files.
void detectLayout();
const char* books();
const char* decks();
const char* tutor();
const char* vocabulary();
const char* parentConfig();
std::string petAssetPath(std::string_view filename);
bool isBookPath(std::string_view path);
inline constexpr char voiceNotes[] = "/sd/voice_notes";

}  // namespace hellosticky::sd
