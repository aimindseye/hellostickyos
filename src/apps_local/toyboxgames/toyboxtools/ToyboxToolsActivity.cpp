// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#include "ToyboxToolsActivity.h"

#include <memory>

#include "../common/ToyboxBridge.h"
#include "../common/chrome.h"
#include "../common/tools/tools_ui.h"
#include "tool_coin.h"
#include "tool_picker.h"
#include "tool_recipe.h"

namespace {

class ToyboxHubTool : public ToolApp {
 public:
  const char* title() const override {
    return active_ ? active_->title() : "TOYBOX TOOLS";
  }

  void enter(ToolsHost& h) override {
    ToolApp::enter(h);
    active_.reset();
    sel_ = 0;
  }

  void render(ToolsCanvas& c) override {
    if (active_) {
      active_->render(c);
      return;
    }
    host().topBar("TOYBOX TOOLS", false);
    const char* titles[3] = {"Coin Flip", "Decision Picker", "Kitchen Recipes"};
    const char* subs[3] = {
        "Flip 1, 5 or 10 coins with persistent stats",
        "Weighted wheel & multi-list random picker",
        "SD /recipes/*.json schema.org step reader",
    };
    for (int i = 0; i < 3; ++i) {
      const int y = 84 + i * 116;
      const TRect card{20, y, c.width() - 40, 100};
      c.drawRect(card.x, card.y, card.w, card.h, sel_ == i ? 3 : 1, true);
      c.text(card.x + 18, card.y + 18, titles[i], TS_LARGE, true, sel_ == i);
      c.textClipped(card.x + 18, card.y + 62, card.w - 36, subs[i], TS_SMALL, true);
    }
    c.textCentered(c.width() / 2, c.height() - 44, "From z4b333/sticky-toybox (MIT)", TS_SMALL, true);
  }

  void onTap(int x, int y) override {
    if (active_) {
      if (host().isBackTap(x, y)) {
        // Let the child handle inner back first if needed, or return to selector
        active_->flush();
        active_.reset();
        host().setCanvasRotation(0);
        host().beep(1);
        host().refresh(true);
        return;
      }
      active_->onTap(x, y);
      return;
    }
    if (host().isBackTap(x, y)) {
      host().beep(1);
      host().goHub();
      return;
    }
    for (int i = 0; i < 3; ++i) {
      const int cy = 84 + i * 116;
      if (tHit(x, y, 20, cy, canvas().width() - 40, 100)) {
        openChild(i);
        return;
      }
    }
  }

  void onSwipe(int dx, int dy) override {
    if (active_) active_->onSwipe(dx, dy);
  }
  void onHold(int x, int y) override {
    if (active_) active_->onHold(x, y);
  }
  void tick() override {
    if (active_) active_->tick();
  }
  bool wantsTick() const override { return active_ && active_->wantsTick(); }
  void flush() override {
    if (active_) active_->flush();
  }
  void beforeSleep() override {
    if (active_) active_->beforeSleep();
  }

  bool onButton(SideBtn b) override {
    if (active_) return active_->onButton(b);
    if (b == SideBtn::Up) {
      sel_ = (sel_ + 2) % 3;
      host().beep(0);
      host().refresh(false);
      return true;
    }
    if (b == SideBtn::Down) {
      sel_ = (sel_ + 1) % 3;
      host().beep(0);
      host().refresh(false);
      return true;
    }
    if (b == SideBtn::Ok) {
      openChild(sel_);
      return true;
    }
    return false;
  }

 private:
  void openChild(int idx) {
    sel_ = idx;
    if (idx == 0)
      active_.reset(new (std::nothrow) CoinTool());
    else if (idx == 1)
      active_.reset(new (std::nothrow) PickerTool());
    else
      active_.reset(new (std::nothrow) RecipeTool());
    if (active_) {
      active_->enter(host());
      host().beep(1);
      host().refresh(true);
    }
  }

  std::unique_ptr<ToolApp> active_;
  int sel_ = 0;
};

}  // namespace

std::unique_ptr<Activity> ToyboxToolsActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) toyboxport::ToyboxAppActivity(
      renderer, mappedInput, "Toybox Tools", "tb_tools", std::unique_ptr<ToolApp>(new (std::nothrow) ToyboxHubTool())));
}
