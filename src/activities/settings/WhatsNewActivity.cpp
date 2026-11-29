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
    rowLabels_[0] = "1. Nút Adjust ngay dưới góc phải Quick Settings";
    rowSubtitles_[0] = "Nhấn icon thanh trượt cạnh nút đóng để vào thẳng trang tùy biến";

    rowLabels_[1] = "2. Đồng bộ icon Quick Settings với toàn hệ thống";
    rowSubtitles_[1] = "Khớp icon Plugin, App Store, Send file, Games, Apps, USB...";

    rowLabels_[2] = "3. Hiển thị Nhiệt độ & Độ ẩm (SHT40)";
    rowSubtitles_[2] = "Xem nhiệt độ/độ ẩm trên Clock và toàn bộ màn hình chờ (Sleep)";

    rowLabels_[3] = "4. Tùy biến Quick Settings tối đa 3 hàng / 12 mục";
    rowSubtitles_[3] = "Đưa mục Home Menu & tối đa 4 lối tắt +Game/+App lên panel";

    rowLabels_[4] = "5. Đủ 38 ngôn ngữ trên App Store & chỉ báo vuốt cạnh";
    rowSubtitles_[4] = "Tải gói ngôn ngữ trên App Store, sửa màn đen đọc sách AA";

    rowLabels_[5] = "Đóng & tiếp tục sử dụng";
    rowSubtitles_[5] = "Chạm hoặc bấm Confirm để vào trang chủ";
  } else {
    rowLabels_[0] = "1. Direct Adjust button in Quick Settings";
    rowSubtitles_[0] = "Tap the bottom-right sliders icon to customize Quick Settings";

    rowLabels_[1] = "2. Unified Quick Settings icons";
    rowSubtitles_[1] = "Synced Plugins, App Store, File Transfer, Home & USB icons";

    rowLabels_[2] = "3. SHT40 Temperature & Humidity display";
    rowSubtitles_[2] = "Live °C & % shown in Clock and across all Sleep screens";

    rowLabels_[3] = "4. 3-row / 12-tile Quick Settings customization";
    rowSubtitles_[3] = "Pin Home items & up to 4 Game/App shortcuts to Quick Settings";

    rowLabels_[4] = "5. All 38 App Store languages & edge-swipe indicator";
    rowSubtitles_[4] = "Full language packs, Boox-style swipe tab, AA EPUB black fix";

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
