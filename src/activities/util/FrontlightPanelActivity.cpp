#include "FrontlightPanelActivity.h"

#include <BlePageTurner.h>
#include <BoardConfig.h>
#include <ChromeRegion.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalBuzzer.h>
#include <HalClock.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <Memory.h>
#include <WiFi.h>
#include <esp_mac.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <iterator>

#include "../network/WifiSelectionActivity.h"
#include "../reader/ReaderUtils.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "WifiCredentialStore.h"
#include "activities/settings/BleSettingsActivity.h"
#include "apps_local/Shelf.h"
#include "apps_local/appstore/AppStoreActivity.h"
#include "apps_local/power/PowerMenuActivity.h"
#include "apps_local/reading/ReadingStatsActivity.h"
#include "apps_local/tools/QuickMenuStore.h"
#include "apps_local/tools/QuickSettingsConfigActivity.h"
#include "apps_local/ui/PixelMenuTheme.h"
#include "apps_local/ui/QuickActionSupport.h"
#include "apps_local/ui/QuickSettingsDirtyRegion.h"
#include "apps_local/ui/Rotation.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/icons/customListIcons.h"
#include "components/icons/listIcons.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_BRIGHTNESS = quickui::Brightness;
constexpr fui::ActionId ACTION_WARMTH = quickui::Warmth;
constexpr fui::ActionId ACTION_BRIGHTNESS_STEP = quickui::BrightnessStep;
constexpr fui::ActionId ACTION_WARMTH_STEP = quickui::WarmthStep;
constexpr fui::ActionId ACTION_TILE = quickui::Tile;  // value = tile index

// Buttons and physical keys use ten-point steps; zero switches the light off.
constexpr int BRIGHTNESS_STEP = 10;
constexpr uint8_t MIN_BRIGHTNESS = 0;

uint8_t percentFromPermille(const int16_t permille) {
  int value = (static_cast<int>(permille) * 100 + 500) / 1000;
  if (value < 0) value = 0;
  if (value > 100) value = 100;
  return static_cast<uint8_t>(value);
}
}  // namespace

FrontlightPanelActivity::FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("FrontlightPanel", renderer, mappedInput), UiAppHost(renderer) {
  setInterfaceFontSection(menufont::Section::Controls);
}

void FrontlightPanelActivity::onEnter() {
  Activity::onEnter();

  syncLightState(true);
  lightOnChanged = false;
  backdropPainted = false;
  lastClockPoll = millis();
  bluetoothState = bluetoothui::current(SETTINGS.ble);
  wifiConnected = WiFi.status() == WL_CONNECTED;
  wifiActive = wifiConnected || WiFi.getMode() != WIFI_MODE_NULL;

  resetUi();
  app.on(ACTION_BRIGHTNESS, &FrontlightPanelActivity::onBrightnessEvent, this);
  app.on(ACTION_WARMTH, &FrontlightPanelActivity::onWarmthEvent, this);
  app.on(ACTION_BRIGHTNESS_STEP, &FrontlightPanelActivity::onBrightnessStepEvent, this);
  app.on(ACTION_WARMTH_STEP, &FrontlightPanelActivity::onWarmthStepEvent, this);
  app.on(ACTION_TILE, &FrontlightPanelActivity::onTileEvent, this);
  app.on(
      quickui::WifiSettings,
      [](const fui::ActionEvent&, void* user) {
        auto* self = static_cast<FrontlightPanelActivity*>(user);
        self->app.clearTapFlash();
        self->openWifiSettings();
      },
      this);
  app.on(
      quickui::BluetoothSettings,
      [](const fui::ActionEvent&, void* user) {
        auto* self = static_cast<FrontlightPanelActivity*>(user);
        self->app.clearTapFlash();
        self->openBluetoothSettings();
      },
      this);
  app.on(
      quickui::Customize,
      [](const fui::ActionEvent&, void* user) {
        auto* self = static_cast<FrontlightPanelActivity*>(user);
        self->app.clearTapFlash();
        self->openQuickSettingsConfig();
      },
      this);
  app.setScreen(&FrontlightPanelActivity::panelScreen, this);
  requestUpdate();
}

void FrontlightPanelActivity::syncLightState(const bool useSavedWarmth) {
  if (useSavedWarmth) rememberedWarmth = std::clamp<int>(SETTINGS.frontlightWarmthMemory, 1, 100);
  brightness = std::max(MIN_BRIGHTNESS, Frontlight.brightness());
  warmth = Frontlight.warmth();
  if (warmth) rememberedWarmth = warmth;
  lightOn = Frontlight.isOn() && brightness > 0;
}

void FrontlightPanelActivity::persistLightSettings() {
  // Global actions and nested panels can change the light while Wi-Fi owns input.
  syncLightState(suspendedForWifi);
  // brightness/warmth are always restored unconditionally on boot (see
  // main.cpp), so they never diverge from SETTINGS at onEnter() — comparing
  // against SETTINGS here only fires on a genuine user change. lightOn has
  // no such guarantee (see lightOnChanged's declaration), so it's gated on
  // the user actually having touched it this session instead.
  const bool changed = SETTINGS.frontlightBrightness != brightness || SETTINGS.frontlightWarmth != warmth ||
                       SETTINGS.frontlightWarmthMemory != rememberedWarmth ||
                       (lightOnChanged && SETTINGS.frontlightOn != (lightOn ? 1 : 0));
  if (changed) {
    SETTINGS.frontlightBrightness = brightness;
    SETTINGS.frontlightWarmth = warmth;
    SETTINGS.frontlightWarmthMemory = rememberedWarmth;
    if (lightOnChanged) SETTINGS.frontlightOn = lightOn ? 1 : 0;
    SETTINGS.saveToFile();
  }
}

void FrontlightPanelActivity::onExit() {
  persistLightSettings();
  Activity::onExit();
}

void FrontlightPanelActivity::onBrightnessEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  self->app.clearTapFlash();
  const auto value = percentFromPermille(event.dragPermille);
  if (value) {
    self->brightness = value;
    Frontlight.setBrightness(value);
  }
  if (self->lightOn != (value > 0)) {
    self->lightOn = value > 0;
    self->lightOnChanged = true;
    Frontlight.setOn(self->lightOn);
  }
}

void FrontlightPanelActivity::onWarmthEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  self->app.clearTapFlash();
  self->warmth = percentFromPermille(event.dragPermille);
  if (self->warmth) self->rememberedWarmth = self->warmth;
  Frontlight.setWarmth(self->warmth);
  if (self->warmth && !self->lightOn) self->toggleLight();
}

void FrontlightPanelActivity::onBrightnessStepEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  self->app.clearTapFlash();
  self->adjustBrightness(event.value);
}

void FrontlightPanelActivity::onWarmthStepEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  self->app.clearTapFlash();
  self->adjustWarmth(event.value);
}

void FrontlightPanelActivity::onTileEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->runTile(event.value, event.longPress);
}

void FrontlightPanelActivity::runTile(const int idx, const bool longPress) {
  app.clearTapFlash();
  if (idx < 0) {
    close();
    return;
  }
  switch (static_cast<quickui::Shortcut>(idx)) {
    case quickui::Shortcut::Dark:  // Dark mode (inverted output polarity, applied to the whole UI)
      SETTINGS.screenInverted = SETTINGS.screenInverted ? 0 : 1;
      SETTINGS.saveToFile();
      // Inversion rewrites every pixel; take the clean waveform so the panel
      // does not keep a ghost of the old polarity.
      cleanRefreshPending = true;
      requestUpdate();
      break;
    case quickui::Shortcut::Refresh:  // Ghost-cleanup refresh of the whole frame
      // Refreshing with the panel still up would clean a frame the user is
      // about to dismiss anyway: drop the panel first and let the repaint of
      // the screen underneath carry the clean waveform instead.
      renderer.promoteNextRefresh(HalDisplay::FULL_REFRESH);
      close();
      break;
    case quickui::Shortcut::Rotate:
      SETTINGS.orientation =
          rotation::readerNext(int(renderer.getOrientation()), SETTINGS.rotationDirection != 0,
                               SETTINGS.readerFourOrientations && activityManager.isReaderActivity());
      SETTINGS.saveToFile();
      {
        RenderLock lock;
        ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
        renderer.clearScreen();
        panelBottom = 0;
        backdropPainted = false;
        resetUi();
      }
      cleanRefreshPending = true;
      requestUpdate();
      break;
    case quickui::Shortcut::Light:
      if (!Frontlight.present()) return;
      toggleLight();
      break;
    case quickui::Shortcut::Warm:
      if (!Frontlight.hasColorTemperature()) return;
      toggleWarmth();
      break;
    case quickui::Shortcut::Bluetooth:
      if (longPress) {
        openBluetoothSettings();
        return;
      }
      {
        const bool hadBanner = quickui::hasBluetoothStatus(bluetoothState);
        SETTINGS.ble.enabled = SETTINGS.ble.enabled ? 0 : 1;
        if (!SETTINGS.ble.enabled)
          bleturner::switchOff();
        else
          bleturner::requestConnect();
        SETTINGS.saveToFile();
        if (!SETTINGS.ble.enabled && hadBanner) {
          // The parent restores its page when the expanded sheet closes.
          close();
          return;
        }
      }
      {
        RenderLock lock;
        syncBluetoothState(bluetoothui::current(SETTINGS.ble));
      }
      requestUpdate();
      return;
    case quickui::Shortcut::Wifi:
      if (longPress)
        openWifiSettings();
      else
        toggleWifi();
      break;
    case quickui::Shortcut::KeySound:
      if (!quickui::isShortcutSupported(quickui::Shortcut::KeySound)) return;
      SETTINGS.keySound = SETTINGS.keySound ? 0 : 1;
      SETTINGS.saveToFile();
      if (SETTINGS.keySound) HalBuzzer::click(SETTINGS.buzzerVolume);
      requestUpdate();
      break;
    case quickui::Shortcut::Tilt:
      if (!quickui::isShortcutSupported(quickui::Shortcut::Tilt)) return;
      SETTINGS.tiltPageTurn = SETTINGS.tiltPageTurn == CrossPointSettings::TILT_OFF
                                  ? CrossPointSettings::TILT_NORMAL
                                  : CrossPointSettings::TILT_OFF;
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case quickui::Shortcut::Screenshot:
      persistLightSettings();
      activityManager.requestScreenshot();
      close();
      return;
    case quickui::Shortcut::Lock:
      if (!BoardConfig::hasHomeKey()) return;
      SETTINGS.touchScreenLocked = SETTINGS.touchScreenLocked ? 0 : 1;
      mappedInput.swallowCurrentTouch();
      mappedInput.resetHomeButtonInput();
      SETTINGS.saveToFile();
      close();
      return;
    case quickui::Shortcut::Sleep:
      persistLightSettings();
      powermenu::request(powermenu::Action::Sleep);
      close();
      return;
    case quickui::Shortcut::Off:
      persistLightSettings();
      powermenu::request(powermenu::Action::Off);
      close();
      return;
    case quickui::Shortcut::Restart:
      persistLightSettings();
      powermenu::request(powermenu::Action::Restart);
      close();
      return;
    case quickui::Shortcut::Files:
      persistLightSettings();
      activityManager.goToFileBrowser();
      return;
    case quickui::Shortcut::Library:
      persistLightSettings();
      activityManager.goToLibrary();
      return;
    case quickui::Shortcut::ReadLater:
      persistLightSettings();
      activityManager.goToReadLater();
      return;
    case quickui::Shortcut::Transfer:
      persistLightSettings();
      activityManager.goToFileTransfer();
      return;
    case quickui::Shortcut::Stats:
      persistLightSettings();
      if (auto act = makeUniqueNoThrow<ReadingStatsActivity>(renderer, mappedInput))
        activityManager.replaceActivity(std::move(act));
      return;
    case quickui::Shortcut::Games:
      persistLightSettings();
      shelf::openFolder(0, renderer, mappedInput);
      return;
    case quickui::Shortcut::Apps:
      persistLightSettings();
      shelf::openFolder(1, renderer, mappedInput);
      return;
    case quickui::Shortcut::Services:
      persistLightSettings();
      if (SETTINGS.pluginsEnabled || !OPDS_STORE.hasServers()) {
        if (!SETTINGS.pluginsEnabled) {
          SETTINGS.pluginsEnabled = 1;
          SETTINGS.saveToFile();
        }
        activityManager.goToPlugins(OPDS_STORE.hasServers());
      } else {
        activityManager.goToBrowser();
      }
      return;
    case quickui::Shortcut::Settings:
      persistLightSettings();
      activityManager.goToSettings();
      return;
    case quickui::Shortcut::UsbDrive:
      persistLightSettings();
      activityManager.goToUsbDrive();
      return;
    case quickui::Shortcut::AppStore:
      persistLightSettings();
      if (auto act = AppStoreActivity::create(renderer, mappedInput)) activityManager.replaceActivity(std::move(act));
      return;
    case quickui::Shortcut::AppShortcut0:
    case quickui::Shortcut::AppShortcut1:
    case quickui::Shortcut::AppShortcut2:
    case quickui::Shortcut::AppShortcut3: {
      const auto* entry = quickmenu::appShortcut(quickmenu::config(), static_cast<quickui::Shortcut>(idx));
      if (!entry || !entry->title[0] || entry->folder >= shelf::folderCount()) return;
      const auto& folder = shelf::folders()[entry->folder];
      for (int n = 0; n < folder.count; ++n) {
        if (!std::strcmp(folder.items[n].title, entry->title)) {
          persistLightSettings();
          shelf::openItem(entry->folder, n, renderer, mappedInput, shelf::LaunchOrigin::Home);
          return;
        }
      }
      return;
    }
    case quickui::Shortcut::Count:
      break;
  }
}

void FrontlightPanelActivity::adjustBrightness(const int delta) {
  const int current = lightOn ? brightness : 0;
  int next = current + delta;
  if (next < MIN_BRIGHTNESS) next = MIN_BRIGHTNESS;
  if (next > 100) next = 100;
  if (next == current) return;
  if (next) {
    brightness = static_cast<uint8_t>(next);
    Frontlight.setBrightness(brightness);
  }
  if (lightOn != (next > 0)) {
    lightOn = next > 0;
    lightOnChanged = true;
    Frontlight.setOn(lightOn);
  }
  requestUpdate();
}

void FrontlightPanelActivity::adjustWarmth(const int delta) {
  const int current = lightOn ? warmth : 0;
  int next = current + delta;
  if (next < 0) next = 0;
  if (next > 100) next = 100;
  if (next == current) return;
  warmth = static_cast<uint8_t>(next);
  if (warmth) rememberedWarmth = warmth;
  Frontlight.setWarmth(warmth);
  if (warmth && !lightOn) toggleLight();
  requestUpdate();
}

void FrontlightPanelActivity::toggleLight() {
  app.clearTapFlash();
  lightOn = !lightOn;
  if (lightOn && brightness == 0) {
    brightness = BRIGHTNESS_STEP;
    Frontlight.setBrightness(brightness);
  }
  lightOnChanged = true;
  Frontlight.setOn(lightOn);
  requestUpdate();
}

void FrontlightPanelActivity::toggleWarmth() {
  app.clearTapFlash();
  if (!Frontlight.hasColorTemperature()) return;
  if (lightOn && warmth) {
    rememberedWarmth = warmth;
    warmth = 0;
  } else {
    warmth = rememberedWarmth;
    if (!lightOn) toggleLight();
  }
  Frontlight.setWarmth(warmth);
  requestUpdate();
}
void FrontlightPanelActivity::close() { finish(); }

void FrontlightPanelActivity::syncBluetoothState(const bluetoothui::State state) {
  if (quickui::hasBluetoothStatus(bluetoothState) != quickui::hasBluetoothStatus(state)) resetUi();
  bluetoothState = state;
}

void FrontlightPanelActivity::openWifiSettings() {
  persistLightSettings();
  auto next = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput, false, WifiSelectionPurpose::Manage);
  if (!next) {
    LOG_ERR("QUICK", "OOM: Wi-Fi selection");
    return;
  }
  suspendedForWifi = true;
  startActivityForResult(std::move(next), [this](const ActivityResult&) {
    RenderLock lock;
    syncLightState(true);
    wifiConnected = WiFi.status() == WL_CONNECTED;
    wifiActive = wifiConnected || WiFi.getMode() != WIFI_MODE_NULL;
    suspendedForWifi = false;
    backdropPainted = false;
    requestUpdate();
  });
}

void FrontlightPanelActivity::openBluetoothSettings() {
  persistLightSettings();
  auto next = makeUniqueNoThrow<BleSettingsActivity>(renderer, mappedInput);
  if (!next) {
    LOG_ERR("QUICK", "OOM: Bluetooth settings");
    return;
  }
  startActivityForResult(std::move(next), [this](const ActivityResult&) { close(); });
}

void FrontlightPanelActivity::openQuickSettingsConfig() {
  persistLightSettings();
  auto next = makeUniqueNoThrow<QuickSettingsConfigActivity>(renderer, mappedInput);
  if (!next) {
    LOG_ERR("QUICK", "OOM: quick settings config");
    return;
  }
  startActivityForResult(std::move(next), [this](const ActivityResult&) {
    RenderLock lock;
    syncLightState(true);
    renderer.clearScreen();
    panelBottom = 0;
    backdropPainted = false;
    resetUi();
    requestUpdate();
  });
}

void FrontlightPanelActivity::toggleWifi() {
  if (WiFi.status() == WL_CONNECTED || WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    wifiActive = false;
    wifiConnected = false;
    requestUpdate();
    return;
  }

  WIFI_STORE.loadFromFile();
  std::optional<WifiCredential> cred;
  const std::string lastSsid = WIFI_STORE.getLastConnectedSsid();
  if (!lastSsid.empty()) cred = WIFI_STORE.findCredential(lastSsid);
  if (!cred.has_value() && WIFI_STORE.getCredentialCount() > 0) cred = WIFI_STORE.getCredentialAt(0);
  if (!cred.has_value()) {
    openWifiSettings();
    return;
  }

  // Turn BLE off cleanly before starting STA so the main loop does not tear down
  // Wi-Fi for an enabled BLE remote when the sheet closes.
  if (SETTINGS.ble.enabled) {
    SETTINGS.ble.enabled = 0;
    bleturner::switchOff();
    SETTINGS.saveToFile();
    RenderLock lock;
    syncBluetoothState(bluetoothui::current(SETTINGS.ble));
  }

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true, true);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  uint8_t mac[6] = {};
  if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
    char hostname[sizeof("CrossNext-") + 12];
    std::snprintf(hostname, sizeof(hostname), "CrossNext-%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3],
                  mac[4], mac[5]);
    WiFi.setHostname(hostname);
  }
  if (!cred->password.empty()) {
    WiFi.begin(cred->ssid.c_str(), cred->password.c_str());
  } else {
    WiFi.begin(cred->ssid.c_str());
  }
  wifiActive = true;
  wifiConnected = WiFi.status() == WL_CONNECTED;
  requestUpdate();
}

bool FrontlightPanelActivity::handleHomeGesture() {
  close();
  return true;
}

void FrontlightPanelActivity::loop() {
  const auto bluetooth = bluetoothui::current(SETTINGS.ble);
  {
    RenderLock lock(RenderLock::Mode::Try);
    if (lock.ownsLock() && bluetoothState != bluetooth) {
      syncBluetoothState(bluetooth);
      requestUpdate();
    }
  }
  if (brightness != std::max(MIN_BRIGHTNESS, Frontlight.brightness()) || warmth != Frontlight.warmth() ||
      lightOn != Frontlight.isOn()) {
    RenderLock lock;
    syncLightState(false);
    requestUpdate();
  }
  if (mappedInput.sideButtonAction() == SideButtonAction::ToggleWarmth ||
      mappedInput.homeButtonAction() == HomeButtonAction::ToggleFrontlight) {
    RenderLock lock;
    if (mappedInput.sideButtonAction() == SideButtonAction::ToggleWarmth)
      toggleWarmth();
    else
      toggleLight();
    persistLightSettings();
    return;
  }
  int touchX = -1, touchY = -1;
  const bool held = mappedInput.isScreenTouchHeld(touchX, touchY);
  const bool moved = held && (touchX != lastTouchX || touchY != lastTouchY);
  lastTouchX = held ? touchX : -1;
  lastTouchY = held ? touchY : -1;
  const auto touch = routeTouch(mappedInput, false, /*routeHeld=*/moved);
  if (touch.routed) {
    if (app.invalidated()) {
      if (held)
        sliderPaintPending = true;
      else
        requestUpdate();
    }
    if (sliderPaintPending && millis() - lastPanelPaint.load() >= 120) {
      sliderPaintPending = false;
      requestUpdate();
    }
    if (touch) {
      if (touch.event.dragPermille >= 0) draggingSlider = true;
      return;
    }
    // Swipe up dismisses the sheet, the way it was pulled down from the top
    // edge. draggingSlider keeps a fast slider flick from closing it.
    if (!draggingSlider && mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up) {
      close();
      return;
    }
    // panelBottom > 0 guards the frame the sheet opens in: the release that
    // opened it (a status-bar tap) is still in the input snapshot when the panel
    // runs its first loop(), and panelBottom is only known once render() has
    // measured the layout — so at 0 that release read as "tapped below the
    // sheet" and closed it again before it was ever drawn.
    if (touch.snap.touchReleased && !draggingSlider && panelBottom > 0 && touch.snap.touchY >= panelBottom) {
      close();
      return;
    }
  }
  if (draggingSlider) {
    if (!touch.snap.touchHeld) {
      draggingSlider = false;
      sliderPaintPending = false;
      requestUpdate();
    }
    return;
  }

  const unsigned long pollInterval = (wifiActive && !wifiConnected) ? 400UL : 1000UL;
  if (!touch.snap.touchHeld && millis() - lastClockPoll >= pollInterval) {
    lastClockPoll = millis();
    tm local{};
    const auto now = std::time(nullptr);
    const bool valid = (now > 0 && localtime_r(&now, &local) && local.tm_year >= 120) || halClock.localTime(local);
    const int minute = valid ? local.tm_hour * 60 + local.tm_min : -1;
    const bool connected = WiFi.status() == WL_CONNECTED;
    const bool active = connected || WiFi.getMode() != WIFI_MODE_NULL;
    RenderLock lock;
    if (minute != shownMinute || wifiConnected != connected || wifiActive != active) {
      shownMinute = minute;
      wifiConnected = connected;
      wifiActive = active;
      requestUpdate();
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (Frontlight.present()) toggleLight();
    return;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left},
                                       [this] { adjustBrightness(-BRIGHTNESS_STEP); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right},
                                       [this] { adjustBrightness(BRIGHTNESS_STEP); });
}

void FrontlightPanelActivity::panelScreen(UiScreen& screen, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->buildPanelScreen(screen);
}
void FrontlightPanelActivity::preparePanelModel() {
  status.status.battery.label = nullptr;
  GUI.applyHeaderStatus(renderer, status);
  panelModel = {};
  auto& model = panelModel;
  tm local{};
  const auto now = std::time(nullptr);
  if ((now > 0 && localtime_r(&now, &local) && local.tm_year >= 120) || halClock.localTime(local)) {
    std::snprintf(model.time, sizeof(model.time), "%02d:%02d", local.tm_hour, local.tm_min);
    shownMinute = local.tm_hour * 60 + local.tm_min;
  } else {
    shownMinute = -1;
  }
  const auto& qm = quickmenu::config();
  quickui::Shortcut visible[quickui::kMaxItems]{};
  int count = quickmenu::collectVisible(qm, quickui::supportedShortcutMask(), visible, quickui::kMaxItems);
  if (count <= 0) {
    visible[0] = quickui::Shortcut::Dark;
    count = 1;
  }
  model.row1Count = static_cast<uint8_t>(std::min(4, count));
  for (int i = 0; i < model.row1Count; ++i) model.shortcuts[i] = static_cast<uint8_t>(visible[i]);
  model.extraCount = static_cast<uint8_t>(std::max(0, count - 4));
  for (int i = 0; i < model.extraCount; ++i) model.extraShortcuts[i] = static_cast<uint8_t>(visible[4 + i]);
  for (int n = 0; n < quickui::kAppShortcutCount; ++n) {
    const auto* entry = quickmenu::appShortcut(qm, static_cast<quickui::Shortcut>(quickmenu::kBaseCount + n));
    if (!entry || !entry->title[0] || entry->folder >= shelf::folderCount()) continue;
    const auto& folder = shelf::folders()[entry->folder];
    for (int k = 0; k < folder.count; ++k) {
      if (!std::strcmp(folder.items[k].title, entry->title)) {
        model.appShortcuts[n] = {shelf::label(entry->title), folder.items[k].icon};
        break;
      }
    }
  }
  model.plugins = SETTINGS.pluginsEnabled || !OPDS_STORE.hasServers();
  model.bluetooth = bluetoothState;
  model.wifiConnected = wifiConnected;
  model.wifiActive = wifiActive;
  model.keySoundOn = SETTINGS.keySound != 0;
  model.tiltOn = SETTINGS.tiltPageTurn != CrossPointSettings::TILT_OFF;
  model.brightness = lightOn ? brightness : 0;
  model.warmth = lightOn ? warmth : 0;
  model.rotateRight = SETTINGS.rotationDirection != 0;
  model.battery = status.status.battery.percent;
  model.charging = status.status.battery.charging;
  model.light = Frontlight.present();
  model.temperature = Frontlight.hasColorTemperature();
  model.night = SETTINGS.screenInverted;
  model.touch = mappedInput.hasTouch();
  model.touchOn = !mappedInput.isTouchscreenLocked();
  model.lightOn = lightOn;
  model.shadeBackdrop = !backdropPainted;
}

void FrontlightPanelActivity::buildPanelScreen(UiScreen& screen) {
  chrome::headerHeight = 0;
  pixelui::FontScope fonts(uiTarget, renderer, I18N.getLanguage() != Language::EN);
  uiTarget.setFont(fui::HEADER_CLOCK_FONT, UI_10_FONT_ID);
  quickui::build(screen, panelModel, panelWork);
}

void FrontlightPanelActivity::render(RenderLock&&) {
  preparePanelModel();
  const auto device = uiTarget.deviceContext();
  const auto layout = quickui::layoutForRows(device, panelModel.light, panelModel.temperature, panelModel.touch,
                                             quickui::hasBluetoothStatus(panelModel.bluetooth),
                                             std::max(1, panelModel.tileRows()));
  const bool full = !backdropPainted || cleanRefreshPending || paintedWidth != device.width ||
                    paintedHeight != device.height || paintedOrientation != uint8_t(renderer.getOrientation()) ||
                    paintedLightHeader != chrome::lightHeader || panelBottom != layout.bottom;
  panelBottom = layout.bottom;
  const auto dirty = quickui::dirtyRegion(paintedModel, panelModel, layout, device.width);
  const auto previousClip = uiTarget.clipRect();
  const bool partial = !full && uiTarget.setClipRect(dirty);

  // fui::sheet draws the card body, its bottom rule, and the grabber during
  // renderUi(); the battery band at the card's top is part of the screen build.
  renderUi();
  if (partial) uiTarget.setClipRect(previousClip);
  backdropPainted = true;

  // A tile that rewrote the whole frame (night mode) re-drives every pixel
  // once; ordinary repaints stay on the fast path. HALF: strong enough to
  // flip the whole frame's polarity without the FULL waveform's blackout
  // flash. Any faint residue clears with the panel's dedicated refresh tile
  // or the next scheduled clean refresh.
  if (partial)
    renderer.displayWindow(dirty.x, dirty.y, dirty.width, dirty.height);
  else
    renderer.displayBuffer(cleanRefreshPending ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanRefreshPending = false;
  paintedModel = panelModel;
  paintedWidth = device.width;
  paintedHeight = device.height;
  paintedOrientation = uint8_t(renderer.getOrientation());
  paintedLightHeader = chrome::lightHeader;
  lastPanelPaint.store(millis());
}
