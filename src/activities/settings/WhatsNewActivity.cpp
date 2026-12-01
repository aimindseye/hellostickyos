#include "WhatsNewActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "apps_local/ui/PixelMenuTheme.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
// What's New opens on the first boot after an update, before the App Store has
// fetched the Vietnamese pack (English is the only built-in language), so it
// also follows the saved language. Its strings are literals, not pack text.
bool isViText() {
  return I18N.getLanguage() == Language::VI ||
         (!I18N.hasLanguagePack() && SETTINGS.language == static_cast<uint8_t>(Language::VI));
}
}  // namespace

WhatsNewActivity::WhatsNewActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("WhatsNew", renderer, mappedInput, false, true) {}

const char* WhatsNewActivity::headerTitle() const {
  return isViText() ? "Có gì mới (v" CROSSPOINT_VERSION ")" : "What's New (v" CROSSPOINT_VERSION ")";
}

void WhatsNewActivity::onEnter() {
  UiListActivity::onEnter();
  const bool isVi = isViText();

  if (isVi) {
    rowLabels_[0] = "1. +22 Game & App mới trên App Store (MIT)";
    rowSubtitles_[0] = "Port từ Sticky Playground & PocketPlay: Castle Duel, Sticky Lotus, Blackjack...";

    rowLabels_[1] = "2. Bộ tiện ích E-Ink, Học tập & Cảm biến";
    rowSubtitles_[1] = "Handwriting Pad, Gia sư Hình học 21 bài, Sticky Lab, EDC Tools, SD Debugger";

    rowLabels_[2] = "3. Công cụ đời sống & kết nối";
    rowSubtitles_[2] = "RxNudge, Nhật ký Thai kỳ, InkSalah, Weather, Bus ETA, MicroNotes, Stream Deck";

    rowLabels_[3] = "4. Nút Adjust & Nhiệt độ/Độ ẩm SHT40 (v2.0.10)";
    rowSubtitles_[3] = "Nút tùy biến nhanh trong Quick Settings & SHT40 trên Clock/Sleep";

    rowLabels_[4] = "5. Ghi nhận bản quyền & mở App Store để tải";
    rowSubtitles_[4] = "Đầy đủ credit trong THIRD-PARTY-NOTICES; cập nhật module qua Wi-Fi";

    rowLabels_[5] = "Đóng & tiếp tục sử dụng";
    rowSubtitles_[5] = "Chạm hoặc bấm Confirm để vào trang chủ";
  } else {
    rowLabels_[0] = "1. 22 New App Store Games & Apps (MIT)";
    rowSubtitles_[0] = "Castle Duel, Sticky Lotus, Blackjack, Hanoi, Memory, Codebreaker, Hi-Lo, PocketBGG";

    rowLabels_[1] = "2. Creative, Study & Workbench Tools";
    rowSubtitles_[1] = "Handwriting Pad, Geometry Tutor (21 lessons), Sticky Lab, EDC Tools, SD Debugger";

    rowLabels_[2] = "3. Daily & Connected Utilities";
    rowSubtitles_[2] = "RxNudge, Pregnancy Journal, InkSalah, Book of Answers, Weather, Bus ETA, MicroNotes";

    rowLabels_[3] = "4. Quick Settings Adjust & SHT40 Display (v2.0.10)";
    rowSubtitles_[3] = "Direct Customize button in Quick Settings & live °C/% on Clock/Sleep screens";

    rowLabels_[4] = "5. Full Open-Source Attribution";
    rowSubtitles_[4] = "All upstream MIT projects credited; update modules via Home/App Store over Wi-Fi";

    rowLabels_[5] = "Done & continue";
    rowSubtitles_[5] = "Tap or press Confirm to enter Home screen";
  }

  for (int i = 0; i < ITEM_COUNT; i++) {
    rowItems_[i].label = rowLabels_[i].c_str();
    rowItems_[i].subtitle = rowSubtitles_[i].c_str();
    rowItems_[i].actionValue = static_cast<int16_t>(i);
    rowItems_[i].labelBold = (i == ITEM_COUNT - 1);
  }
}

void WhatsNewActivity::buildScreen(UiScreen& screen) {
  pixelui::FontScope fonts(uiTarget, renderer, isViText() || I18N.getLanguage() != Language::EN);
  useCompactSettingsRows();
  const auto& metrics = UITheme::getInstance().getMetrics();
  pixelui::begin(screen, mappedInput.hasTouch() ? 0 : metrics.buttonHintsHeight);

  fui::ListProps props;
  props.items = rowItems_;
  props.count = ITEM_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 1;
  syncListViewport(screen, props);
  pixelui::list(screen, props);
}

void WhatsNewActivity::activateIndex(int) {
  dismiss();
}

void WhatsNewActivity::onBackButton() {
  dismiss();
}

void WhatsNewActivity::dismiss() {
  APP_STATE.lastSeenVersion = CROSSPOINT_VERSION;
  APP_STATE.saveToFile();
  finish();
}
