// Ported from Sticky MicroNotes (MIT License)
#include "MicroNotesActivity.h"

#include <Arduino.h>
#include <BleKeyboardHost.h>
#include <HalStorage.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "../../HapticFeedback.h"
#include "../../MappedInputManager.h"
#include "../Shelf.h"
#include "../ui/PixelMenuTheme.h"
#include "../ui/ToyboxFonts.h"

namespace {

constexpr char kTag[] = "MicroNotes";
constexpr int kW = 480;
constexpr int kH = 800;
constexpr int kMaxSlots = 10;

bool inRect(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

int countWords(const std::string& s) {
  int w = 0;
  bool inW = false;
  for (unsigned char ch : s) {
    const bool sp = (ch == ' ' || ch == '\n' || ch == '\t' || ch == '\r');
    if (!sp && !inW) {
      ++w;
      inW = true;
    } else if (sp) {
      inW = false;
    }
  }
  return w;
}

}  // namespace

struct MicroNotesActivity::Impl {
  int slot = 0;
  std::string text;
  bool dirty = false;
  bool showOsk = true;
  bool shift = true;
  bool bleReady = false;
  bool fullRefresh = true;
  uint32_t lastBleRenderMs = 0;

  void loadSlot(int s) {
    save();
    slot = ((s % kMaxSlots) + kMaxSlots) % kMaxSlots;
    text.clear();
    char path[64];
    std::snprintf(path, sizeof(path), "/.crosspoint/micronotes/note_%d.txt", slot);
    Storage.readFileToString(kTag, path, 32768, text);
    dirty = false;
    fullRefresh = true;
  }

  void save() {
    if (!dirty || !Storage.ready()) return;
    Storage.ensureDirectoryExists("/.crosspoint");
    Storage.ensureDirectoryExists("/.crosspoint/micronotes");
    char path[64];
    std::snprintf(path, sizeof(path), "/.crosspoint/micronotes/note_%d.txt", slot);
    HalFile f;
    if (Storage.openFileForWrite(kTag, path, f)) {
      if (!text.empty()) f.write(reinterpret_cast<const uint8_t*>(text.data()), text.size());
      f.close();
    }
    dirty = false;
  }

  void appendChar(char ch) {
    if (text.size() >= 16384) return;
    text.push_back(ch);
    dirty = true;
  }

  void backspace() {
    if (text.empty()) return;
    text.pop_back();
    dirty = true;
  }
};

MicroNotesActivity::MicroNotesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("MicroNotes", renderer, mappedInput) {}

MicroNotesActivity::~MicroNotesActivity() = default;

std::unique_ptr<Activity> MicroNotesActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) MicroNotesActivity(renderer, mappedInput));
}

void MicroNotesActivity::onEnter() {
  Activity::onEnter();
  savedOrientation_ = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  toybox::ensureFonts(renderer);

  impl_.reset(new Impl());
  impl_->loadSlot(0);
  auto& ble = freeink::BleKeyboardHost::getInstance();
  impl_->bleReady = ble.begin("StickyMicroNotes");
  requestUpdate();
}

void MicroNotesActivity::prepareForSleep() {
  if (impl_) impl_->save();
}

void MicroNotesActivity::onExit() {
  prepareForSleep();
  impl_.reset();
  renderer.setOrientation(savedOrientation_);
  Activity::onExit();
}

void MicroNotesActivity::loop() {
  if (!impl_) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    impl_->loadSlot(impl_->slot - 1);
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    impl_->loadSlot(impl_->slot + 1);
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  auto& ble = freeink::BleKeyboardHost::getInstance();
  if (impl_->bleReady) {
    ble.poll();
    freeink::KeyEvent ev{};
    bool changed = false;
    while (ble.popKey(ev)) {
      if (ev.ch >= 32 && ev.ch < 127) {
        impl_->appendChar(ev.ch);
        changed = true;
      } else if (ev.special == freeink::SpecialKey::Enter) {
        impl_->appendChar('\n');
        changed = true;
      } else if (ev.special == freeink::SpecialKey::Backspace) {
        impl_->backspace();
        changed = true;
      } else if (ev.special == freeink::SpecialKey::Tab) {
        impl_->appendChar(' ');
        impl_->appendChar(' ');
        changed = true;
      }
    }
    if (changed) requestUpdate();
  }

  int tx = 0, ty = 0;
  if (!mappedInput.wasScreenTapped(tx, ty)) return;
  if (inRect(tx, ty, 0, 0, 100, 64)) {
    haptic_feedback::touchAction();
    shelf::leave(renderer, mappedInput);
    return;
  }

  // Toolbar [y=64..116]: < | Slot | > | BLE Scan | SAVE | KB
  if (inRect(tx, ty, 12, 66, 48, 46)) {
    impl_->loadSlot(impl_->slot - 1);
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (inRect(tx, ty, 134, 66, 48, 46)) {
    impl_->loadSlot(impl_->slot + 1);
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (inRect(tx, ty, 190, 66, 98, 46)) {
    if (impl_->bleReady && !ble.isConnected()) {
      ble.startScan(5000);
    }
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (inRect(tx, ty, 296, 66, 86, 46)) {
    impl_->save();
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }
  if (inRect(tx, ty, 390, 66, 78, 46)) {
    impl_->showOsk = !impl_->showOsk;
    impl_->fullRefresh = true;
    haptic_feedback::touchAction();
    requestUpdate();
    return;
  }

  // On-screen keyboard [y=520..800]
  if (impl_->showOsk && ty >= 520) {
    static constexpr const char* kRows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    for (int r = 0; r < 3; ++r) {
      const int ky = 524 + r * 66;
      const int len = static_cast<int>(std::strlen(kRows[r]));
      const int kw = (kW - 16) / 10;
      const int x0 = (kW - len * kw) / 2;
      if (ty >= ky && ty < ky + 60) {
        for (int c = 0; c < len; ++c) {
          if (tx >= x0 + c * kw && tx < x0 + (c + 1) * kw) {
            char ch = kRows[r][c];
            if (impl_->shift && ch >= 'a' && ch <= 'z') {
              ch = static_cast<char>(ch - 'a' + 'A');
              impl_->shift = false;
            }
            impl_->appendChar(ch);
            haptic_feedback::touchAction();
            requestUpdate();
            return;
          }
        }
      }
    }
    // Bottom OSK row [y=722..792]: SHIFT | SPACE | BKSP | ENTER
    if (ty >= 722) {
      if (inRect(tx, ty, 8, 722, 86, 66)) {
        impl_->shift = !impl_->shift;
      } else if (inRect(tx, ty, 100, 722, 188, 66)) {
        impl_->appendChar(' ');
      } else if (inRect(tx, ty, 294, 722, 86, 66)) {
        impl_->backspace();
      } else if (inRect(tx, ty, 386, 722, 86, 66)) {
        impl_->appendChar('\n');
        impl_->shift = true;
      }
      haptic_feedback::touchAction();
      requestUpdate();
    }
  }
}

void MicroNotesActivity::render(RenderLock&&) {
  if (!impl_) return;
  renderer.clearScreen();
  pixelui::drawHeader(renderer, "MICRONOTES", false);

  auto& ble = freeink::BleKeyboardHost::getInstance();

  // Top action strip
  renderer.drawRoundedRect(12, 66, 48, 46, 1, 6, true);
  toybox::drawCapsCentered(renderer, toybox::kUiFontId, 28, 66, 46, "<", true);
  char sbuf[16];
  std::snprintf(sbuf, sizeof(sbuf), "#%d", impl_->slot + 1);
  toybox::drawCapsCentered(renderer, toybox::kUiFontId, 66 + (62 - renderer.getTextWidth(toybox::kUiFontId, sbuf)) / 2,
                           66, 46, sbuf, true);
  renderer.drawRoundedRect(134, 66, 48, 46, 1, 6, true);
  toybox::drawCapsCentered(renderer, toybox::kUiFontId, 150, 66, 46, ">", true);

  const char* blbl = ble.isConnected() ? "BLE OK" : (ble.isScanning() ? "SCAN..." : "BLE KB");
  renderer.drawRoundedRect(190, 66, 98, 46, ble.isConnected() ? 2 : 1, 6, true);
  toybox::drawCapsCentered(renderer, toybox::kTileFontId,
                           190 + (98 - renderer.getTextWidth(toybox::kTileFontId, blbl)) / 2, 66, 46, blbl, true);

  if (impl_->dirty) {
    renderer.fillRoundedRect(296, 66, 86, 46, 6, Black);
    toybox::drawCapsCentered(renderer, toybox::kTileFontId, 314, 66, 46, "SAVE*", false);
  } else {
    renderer.drawRoundedRect(296, 66, 86, 46, 1, 6, true);
    toybox::drawCapsCentered(renderer, toybox::kTileFontId, 316, 66, 46, "SAVED", true);
  }

  renderer.drawRoundedRect(390, 66, 78, 46, 1, 6, true);
  toybox::drawCapsCentered(renderer, toybox::kTileFontId, 412, 66, 46, impl_->showOsk ? "HIDE" : "KEYS", true);

  // Writerdeck text sheet
  const int editorBottom = impl_->showOsk ? 512 : 760;
  renderer.drawRoundedRect(14, 122, kW - 28, editorBottom - 122, 1, 8, true);

  int y = 136;
  const int lh = renderer.getLineHeight(toybox::kUiFontId) + 4;
  std::string cur;
  for (size_t i = 0; i <= impl_->text.size() && y + lh < editorBottom - 26; ++i) {
    const char ch = (i < impl_->text.size()) ? impl_->text[i] : '\n';
    if (ch == '\n') {
      renderer.drawText(toybox::kUiFontId, 26, y, cur.c_str(), true);
      if (i == impl_->text.size()) {
        const int cw = renderer.getTextWidth(toybox::kUiFontId, cur.c_str());
        renderer.fillRect(28 + cw, y + 4, 2, lh - 8, true);
      }
      cur.clear();
      y += lh;
    } else {
      cur.push_back(ch);
      if (renderer.getTextWidth(toybox::kUiFontId, cur.c_str()) > kW - 56) {
        const char back = cur.back();
        cur.pop_back();
        renderer.drawText(toybox::kUiFontId, 26, y, cur.c_str(), true);
        cur.clear();
        cur.push_back(back);
        y += lh;
      }
    }
  }

  // Footer status
  char stats[48];
  std::snprintf(stats, sizeof(stats), "%d words   %u chars", countWords(impl_->text),
                static_cast<unsigned>(impl_->text.size()));
  renderer.drawText(toybox::kTileFontId, 24, editorBottom - 24, stats, true);

  if (impl_->showOsk) {
    static constexpr const char* kRows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    for (int r = 0; r < 3; ++r) {
      const int ky = 524 + r * 66;
      const int len = static_cast<int>(std::strlen(kRows[r]));
      const int kw = (kW - 16) / 10;
      const int x0 = (kW - len * kw) / 2;
      for (int c = 0; c < len; ++c) {
        const int kx = x0 + c * kw + 2;
        renderer.drawRoundedRect(kx, ky, kw - 4, 60, 1, 6, true);
        char lbl[2] = {impl_->shift ? static_cast<char>(kRows[r][c] - 'a' + 'A') : kRows[r][c], 0};
        const int lw = renderer.getTextWidth(toybox::kUiFontId, lbl);
        toybox::drawCapsCentered(renderer, toybox::kUiFontId, kx + (kw - 4 - lw) / 2, ky, 60, lbl, true);
      }
    }
    renderer.drawRoundedRect(8, 722, 86, 66, impl_->shift ? 2 : 1, 6, true);
    toybox::drawCapsCentered(renderer, toybox::kTileFontId, 24, 722, 66, "SHIFT", true);
    renderer.drawRoundedRect(100, 722, 188, 66, 1, 6, true);
    toybox::drawCapsCentered(renderer, toybox::kTileFontId, 162, 722, 66, "SPACE", true);
    renderer.drawRoundedRect(294, 722, 86, 66, 1, 6, true);
    toybox::drawCapsCentered(renderer, toybox::kTileFontId, 314, 722, 66, "BKSP", true);
    renderer.fillRoundedRect(386, 722, 86, 66, 6, Black);
    toybox::drawCapsCentered(renderer, toybox::kTileFontId, 404, 722, 66, "RET", false);
  }

  if (impl_->fullRefresh) {
    impl_->fullRefresh = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}
