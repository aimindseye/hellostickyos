// Ported from Sticky SD Card Debugger (MIT License)
#include "SdDebuggerActivity.h"

#include <Arduino.h>
#include <BatteryMonitor.h>
#include <HalStorage.h>

#include <cstdio>
#include <cstring>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"

namespace {
constexpr char kTag[] = "SdDebugger";
constexpr char kBenchPath[] = "/.crosspoint/.sd_bench.tmp";
constexpr int kW = 480;
constexpr int kH = 800;

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}
}  // namespace

SdDebuggerActivity::SdDebuggerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("SdDebugger", renderer, mappedInput) {}

SdDebuggerActivity::~SdDebuggerActivity() = default;

std::unique_ptr<Activity> SdDebuggerActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) SdDebuggerActivity(renderer, mappedInput));
}

void SdDebuggerActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);
  runProbe();
  requestUpdate();
}

void SdDebuggerActivity::onExit() {
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void SdDebuggerActivity::runProbe() {
  sdReady_ = Storage.ready();
  freeBytes_ = 0;
  rootCount_ = 0;
  bookCount_ = 0;
  recipeCount_ = 0;
  rwOk_ = false;
  writeMs_ = 0;
  readMs_ = 0;

  if (sdReady_) {
    Storage.freeBytes(freeBytes_);
    rootCount_ = static_cast<int>(Storage.listFiles("/", 200).size());
    bookCount_ = static_cast<int>(Storage.listFiles("/books", 200).size());
    recipeCount_ = static_cast<int>(Storage.listFiles("/recipes", 200).size());

    // 16 KB write + read-back verification test
    static uint8_t buf[4096];
    for (size_t i = 0; i < sizeof(buf); ++i) buf[i] = static_cast<uint8_t>((i * 31u + 7u) & 0xFFu);

    Storage.ensureDirectoryExists("/.crosspoint");
    const uint32_t t0 = millis();
    HalFile fw;
    bool wOk = false;
    if (Storage.openFileForWrite(kTag, kBenchPath, fw)) {
      wOk = true;
      for (int c = 0; c < 4; ++c) {
        if (fw.write(buf, sizeof(buf)) != sizeof(buf)) wOk = false;
      }
      fw.close();
    }
    writeMs_ = millis() - t0;

    bool rOk = false;
    const uint32_t t1 = millis();
    HalFile fr;
    if (wOk && Storage.openFileForRead(kTag, kBenchPath, fr)) {
      rOk = true;
      static uint8_t rbuf[4096];
      for (int c = 0; c < 4; ++c) {
        if (fr.read(rbuf, sizeof(rbuf)) != sizeof(rbuf) || std::memcmp(rbuf, buf, sizeof(buf)) != 0) {
          rOk = false;
        }
      }
      fr.close();
    }
    readMs_ = millis() - t1;
    Storage.remove(kBenchPath);
    rwOk_ = wOk && rOk;
  }

  static const BatteryMonitor bat;
  const auto bst = bat.readStatus();
  batPct_ = bst.percentageKnown ? bst.percentage : 0;
  batMv_ = bst.millivoltsKnown ? bst.millivolts : 0;
  batCharging_ = bst.charging;
}

void SdDebuggerActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    haptic_feedback::touchAction();
    runProbe();
    fullRefresh_ = true;
    requestUpdate();
    return;
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (inRect(tx, ty, 24, 690, kW - 48, 76)) {
    haptic_feedback::touchAction();
    runProbe();
    fullRefresh_ = true;
    requestUpdate();
  }
}

void SdDebuggerActivity::render(RenderLock&&) {
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "SD & HW DEBUGGER", false);

  auto card = [&](int y, int h, const char* title, const char* l1, const char* l2) {
    renderer.drawRoundedRect(20, y, kW - 40, h, 2, 10, true);
    renderer.drawText(toybox::kButtonFontId, 36, y + 14, title, true);
    renderer.drawText(toybox::kUiFontId, 36, y + 46, l1, true);
    if (l2 && l2[0]) renderer.drawText(toybox::kTileFontId, 36, y + 84, l2, true);
  };

  char a[64], b[64];
  std::snprintf(a, sizeof(a), "SD Status: %s", sdReady_ ? "MOUNTED & READY" : "NOT PRESENT");
  if (sdReady_) {
    const unsigned long freeMb = static_cast<unsigned long>(freeBytes_ / (1024ULL * 1024ULL));
    std::snprintf(b, sizeof(b), "Free: %lu MB   |   Root entries: %d", freeMb, rootCount_);
  } else {
    std::snprintf(b, sizeof(b), "Insert FAT32 microSD card");
  }
  card(86, 122, "STORAGE VOLUME", a, b);

  std::snprintf(a, sizeof(a), "/books: %d   |   /recipes: %d", bookCount_, recipeCount_);
  std::snprintf(b, sizeof(b), rwOk_ ? "16KB R/W Verify: PASS (%lu ms W / %lu ms R)" : "16KB R/W Verify: N/A",
                static_cast<unsigned long>(writeMs_), static_cast<unsigned long>(readMs_));
  card(226, 122, "FILESYSTEM & I/O BENCH", a, b);

  std::snprintf(a, sizeof(a), "Heap Free: %lu KB   MaxBlk: %lu KB",
                static_cast<unsigned long>(ESP.getFreeHeap() / 1024U),
                static_cast<unsigned long>(ESP.getMaxAllocHeap() / 1024U));
  std::snprintf(b, sizeof(b), "PSRAM Free: %lu KB / %lu KB",
                static_cast<unsigned long>(ESP.getFreePsram() / 1024U),
                static_cast<unsigned long>(ESP.getPsramSize() / 1024U));
  card(366, 122, "MEMORY TELEMETRY", a, b);

  std::snprintf(a, sizeof(a), "Battery: %u%%  (%u mV) %s", static_cast<unsigned>(batPct_),
                static_cast<unsigned>(batMv_), batCharging_ ? "[CHG]" : "");
  std::snprintf(b, sizeof(b), "Flash: %lu MB   CPU: %lu MHz",
                static_cast<unsigned long>(ESP.getFlashChipSize() / (1024U * 1024U)),
                static_cast<unsigned long>(ESP.getCpuFreqMHz()));
  card(506, 122, "POWER & CHIP", a, b);

  renderer.fillRoundedRect(24, 690, kW - 48, 76, 12, Black);
  const char* lbl = "RUN 16KB BENCHMARK & REFRESH";
  toybox::drawCapsCentered(renderer, toybox::kButtonFontId,
                           24 + (kW - 48 - renderer.getTextWidth(toybox::kButtonFontId, lbl)) / 2, 690, 76, lbl, false);

  if (fullRefresh_) {
    fullRefresh_ = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
