// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#include "HiLoActivity.h"

#include "../common/ToyboxBridge.h"
#include "tool_hilo.h"

std::unique_ptr<Activity> HiLoActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) toyboxport::ToyboxAppActivity(
      renderer, mappedInput, "Higher or Lower", "tb_hilo", std::unique_ptr<ToolApp>(new (std::nothrow) HiLoTool())));
}
