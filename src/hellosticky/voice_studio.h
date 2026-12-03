#pragma once

#include <memory>

class Activity;
class GfxRenderer;
class MappedInputManager;

namespace hellosticky {
bool voiceButtonPressed();
std::unique_ptr<Activity> createVoiceStudio(GfxRenderer&, MappedInputManager&);
std::unique_ptr<Activity> createVoiceOverlay(GfxRenderer&, MappedInputManager&);
}  // namespace hellosticky
