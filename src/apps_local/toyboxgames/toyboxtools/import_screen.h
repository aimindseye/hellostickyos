#pragma once
#include "tools_ui.h"

namespace homenet {
inline bool canJoin(Preferences&) { return false; }
inline void wifiName(Preferences&, char* out, size_t n) {
  if (out && n > 0) out[0] = 0;
}
inline bool airplane(Preferences&) { return false; }
inline bool haveWifi(Preferences&) { return false; }
}  // namespace homenet

namespace importui {
inline constexpr TRect ALT_BTN{24, 620, 432, 56};
inline constexpr TRect DONE_BTN{24, 700, 432, 72};

struct Words {
  const char* headline;
  const char* steps[3];
};

inline void setWifiPopup(Preferences&, bool) {}
inline bool wifiPopupTap(ToolsHost&) { return false; }

inline void drawJoining(ToolsCanvas& c, const char* name) {
  c.textCentered(c.width() / 2, c.height() / 2 - 20, name ? name : "Working...", TS_MED, true, true);
}

template <typename NetT>
inline void draw(ToolsCanvas& c, NetT&, bool, const Words&, const char* note) {
  const int cx = c.width() / 2;
  c.textCentered(cx, 240, "Use SD Card / On-Device Entry", TS_LARGE, true, true);
  c.textCentered(cx, 300, note ? note : "Add items on device or drop files on SD card", TS_SMALL, true);
  c.button(DONE_BTN.x, DONE_BTN.y, DONE_BTN.w, DONE_BTN.h, "Done", true, TS_MED);
}

}  // namespace importui
