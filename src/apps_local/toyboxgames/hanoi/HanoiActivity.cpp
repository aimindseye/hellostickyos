// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#include "HanoiActivity.h"

#include "../common/ToyboxBridge.h"
#include "tool_hanoi.h"

std::unique_ptr<Activity> HanoiActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) toyboxport::ToyboxAppActivity(
      renderer, mappedInput, "Tower of Hanoi", "tb_hanoi", std::unique_ptr<ToolApp>(new (std::nothrow) HanoiTool())));
}
