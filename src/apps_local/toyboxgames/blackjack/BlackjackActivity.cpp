// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#include "BlackjackActivity.h"

#include "../common/ToyboxBridge.h"
#include "tool_blackjack.h"

std::unique_ptr<Activity> BlackjackActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) toyboxport::ToyboxAppActivity(
      renderer, mappedInput, "Blackjack", "tb_bj", std::unique_ptr<ToolApp>(new (std::nothrow) BlackjackTool())));
}
