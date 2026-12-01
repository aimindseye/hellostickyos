// CrossNext Activity wrapper for PocketBGG (from PocketPlay v0.7.0)
// Copyright (c) 2026 Srijith — MIT License
#include "PocketBggActivity.h"

#include <Memory.h>
#include <WiFi.h>

#include <cstring>

#include "../../../Shelf.h"
#include "../../../../MappedInputManager.h"
#include "../../../../activities/network/WifiSelectionActivity.h"
#include "../../../../components/HeaderBackTapTarget.h"
#include "apps/app.h"
#include "core/download.h"
#include "core/graphics.h"
#include "core/storage.h"
#include "pocketbgg.h"

namespace pocketplay {

PocketBggActivity::PocketBggActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("PocketBGG", renderer, mappedInput), app_(pocketBggApp()) {}

PocketBggActivity::~PocketBggActivity() {
  download::stopForSleep();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  setOrientation(Orientation::Portrait);
}

std::unique_ptr<Activity> PocketBggActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<PocketBggActivity>(renderer, mappedInput);
}

bool PocketBggActivity::preventAutoSleep() { return app_.busy(); }

void PocketBggActivity::onEnter() {
  Activity::onEnter();
  HeaderBackTapTarget::set(0, 0, 80, 72);
  storage::begin();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  setOrientation(Orientation::Portrait);
  app_.open();
  dirty_ = true;
  fullRefresh_ = true;
  requestUpdate();
}

void PocketBggActivity::onExit() {
  HeaderBackTapTarget::clear();
  download::stopForSleep();
  app_.retrySave();
  Activity::onExit();
}

void PocketBggActivity::prepareForSleep() {
  download::stopForSleep();
  app_.retrySave();
}

void PocketBggActivity::applyResult(int resInt) {
  const auto res = static_cast<App::TapResult>(resInt);
  switch (res) {
    case App::TapResult::Nothing:
      break;
    case App::TapResult::Redraw:
      dirty_ = true;
      requestUpdate();
      break;
    case App::TapResult::RedrawFull:
      dirty_ = true;
      fullRefresh_ = true;
      requestUpdate();
      break;
    case App::TapResult::Leave:
      download::stopForSleep();
      app_.retrySave();
      shelf::leave(renderer, mappedInput);
      break;
    case App::TapResult::OpenWifi: {
      if (WiFi.status() == WL_CONNECTED) {
        app_.onWifiClosed();
        dirty_ = true;
        requestUpdate();
        break;
      }
      auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
      if (wifi) {
        waitingForWifi_ = true;
        startActivityForResult(std::move(wifi), [this](const ActivityResult&) {
          waitingForWifi_ = false;
          app_.onWifiClosed();
          dirty_ = true;
          fullRefresh_ = true;
          requestUpdate();
        });
      }
      break;
    }
  }
}

void PocketBggActivity::loop() {
  if (waitingForWifi_) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    download::stopForSleep();
    app_.retrySave();
    shelf::leave(renderer, mappedInput);
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    applyResult(static_cast<int>(app_.onUpPressed()));
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    applyResult(static_cast<int>(app_.onDownPressed()));
    return;
  }

  int tapX = 0, tapY = 0;
  if (mappedInput.wasScreenTapped(tapX, tapY)) {
    applyResult(static_cast<int>(app_.onTap(tapX, tapY)));
    return;
  }

  if (app_.update()) {
    dirty_ = true;
    requestUpdate();
  }
}

void PocketBggActivity::render(RenderLock&&) {
  if (!dirty_) return;
  dirty_ = false;

  uint8_t* frame = renderer.getFrameBuffer();
  if (!frame) return;

  std::memset(frame, 0xFF, renderer.getBufferSize());
  app_.draw(frame);

  if (fullRefresh_) {
    fullRefresh_ = false;
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}

}  // namespace pocketplay
