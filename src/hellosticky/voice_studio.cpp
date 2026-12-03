#include "voice_studio.h"

#include <BoardConfig.h>

#include "hellosticky/study_gate.h"
#include "activities/Activity.h"

#if FREEINK_DEVICE_STICKY && !defined(SIMULATOR)
#include <Arduino.h>
#include <HalStorage.h>
#include <Memory.h>

#include <cstdio>
#include <ctime>

#include "MappedInputManager.h"
#include "apps_local/voicenotes/VoiceRecorder.h"
#include "hellosticky/sd_paths.h"
#include "hellosticky/stationery_shell.h"

namespace {
namespace paper = hellosticky::stationery;

class VoiceStudio final : public Activity {
 public:
  VoiceStudio(GfxRenderer& renderer, MappedInputManager& input, bool pushToTalk)
      : Activity("VoiceStudio", renderer, input), pushToTalk(pushToTalk) {}

  void onEnter() override {
    Activity::onEnter();
    if (pushToTalk) startRecording();
    requestUpdate();
  }

  void loop() override {
    using Button = MappedInputManager::Button;
    if (!surfaceRevealed()) return;
    int x = 0, y = 0;
    const bool tapped = mappedInput.wasScreenTapped(x, y);
    if (tapped && paper::homeBox(renderer.getScreenWidth()).contains(x, y)) {
      leaveStudio(true);
      return;
    }
    if (mappedInput.wasReleased(Button::Back) || (tapped && pushToTalk && paper::backBox().contains(x, y))) {
      leaveStudio(false);
      return;
    }

    const auto button = recordButton();
    const bool pressed = mappedInput.wasReleased(Button::Confirm) || (tapped && button.contains(x, y));
    if (recording) {
      recorder.update();
      if (!recorder.isRecording() || recorder.durationMs() >= maxDurationMs || (pushToTalk ? !hellosticky::voiceButtonPressed() : pressed)) {
        saveRecording();
        requestUpdate();
      } else if (const int elapsed = recorder.durationMs() / 1000; elapsed != displayedSeconds) {
        displayedSeconds = elapsed;
        requestUpdate();
      }
    } else if (pressed) {
      if (pushToTalk) finish();
      else {
        startRecording();
        requestUpdate();
      }
    }
  }

  bool preventAutoSleep() override { return recording; }
  bool drawsOwnStationeryFrame() const override { return true; }
  bool handleHomeGesture() override {
    leaveStudio(true);
    return true;
  }

  void render(RenderLock&&) override {
    renderer.clearScreen();
    paper::header(renderer, "Voice Studio", pushToTalk ? "‹ Back" : nullptr);
    const int h = renderer.getScreenHeight();

    const auto button = recordButton();
    char elapsed[32];
    std::snprintf(elapsed, sizeof(elapsed), "Recording %d:%02d", displayedSeconds / 60, displayedSeconds % 60);
    renderer.drawCenteredText(paper::labelFont, h / 2 - 74, recording ? elapsed : status, true, EpdFontFamily::BOLD);
    hellosticky::bento::drawRoundRect(renderer, button.x, button.y, button.w, button.h, 14, 3, true);
    hellosticky::bento::drawMiniBow(renderer, button.x + button.w / 2, button.y);
    const int lh = renderer.getLineHeight(UI_12_FONT_ID);
    renderer.drawCenteredText(UI_12_FONT_ID, button.y + (button.h - lh) / 2,
                              recording ? (pushToTalk ? "Release OK to save" : "Stop and save")
                                        : (pushToTalk ? "Done" : "Record"),
                              true, EpdFontFamily::BOLD);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  hellosticky::bento::Box recordButton() const {
    const int width = renderer.getScreenWidth();
    return {width / 6, renderer.getScreenHeight() / 2, width * 2 / 3, 62};
  }

  void startRecording() {
    displayedSeconds = 0;
    recording = recorder.startRecording();
    status = recording ? "" : "Microphone unavailable";
  }

  void leaveStudio(bool home) {
    if (recording && !saveRecording()) {
      requestUpdate();
      return;
    }
    if (home) activityManager.goHome();
    else finish();
  }

  bool saveRecording() {
    recorder.stopRecording();
    recording = false;
    namespace sd = hellosticky::sd;
    const auto now = std::time(nullptr);
    std::tm local{};
    char stamp[24] = {};
    if (now > 1700000000 && localtime_r(&now, &local)) std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &local);
    else std::snprintf(stamp, sizeof(stamp), "recording_%lu", millis());

    char path[96];
    char temp[100];
    bool saved = false;
    if (Storage.ensureDirectoryExists(sd::voiceNotes)) {
      for (unsigned suffix = 0; suffix < 100; ++suffix) {
        if (suffix == 0) std::snprintf(path, sizeof(path), "%s/%s.wav", sd::voiceNotes, stamp);
        else std::snprintf(path, sizeof(path), "%s/%s_%u.wav", sd::voiceNotes, stamp, suffix);
        if (Storage.exists(path)) continue;
        std::snprintf(temp, sizeof(temp), "%s.part", path);
        Storage.remove(temp);
        saved = recorder.saveWav(temp) && Storage.rename(temp, path);
        if (!saved) Storage.remove(temp);
        break;
      }
    }
    status = saved ? "Saved to /sd/voice_notes" : "Could not save recording";
    return saved;
  }

  voicenotes::VoiceRecorder recorder;
  const bool pushToTalk;
  bool recording = false;
  const uint32_t maxDurationMs = hellosticky::StudyGate::instance().config().maxClipSeconds * 1000U;
  int displayedSeconds = 0;
  const char* status = "Record to your SD card";
};
}  // namespace
#endif

namespace hellosticky {
bool voiceButtonPressed() {
  // reTerminal Sticky shares its single physical button with Power.
  // Keep Power 100% dedicated to Sleep (short press) and Power Menu / Restart (long press).
  // Voice Studio remains accessible from the Utilities shelf.
  return false;
}

std::unique_ptr<Activity> createVoiceStudio(GfxRenderer& renderer, MappedInputManager& input) {
#if FREEINK_DEVICE_STICKY && !defined(SIMULATOR)
  return makeUniqueNoThrow<VoiceStudio>(renderer, input, false);
#else
  (void)renderer;
  (void)input;
  return nullptr;
#endif
}

std::unique_ptr<Activity> createVoiceOverlay(GfxRenderer& renderer, MappedInputManager& input) {
#if FREEINK_DEVICE_STICKY && !defined(SIMULATOR)
  return makeUniqueNoThrow<VoiceStudio>(renderer, input, true);
#else
  (void)renderer;
  (void)input;
  return nullptr;
#endif
}
}  // namespace hellosticky
