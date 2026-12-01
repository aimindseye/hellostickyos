// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#include "MemoryActivity.h"

#include "../common/ToyboxBridge.h"
#include "tool_memory.h"

std::unique_ptr<Activity> MemoryActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) toyboxport::ToyboxAppActivity(
      renderer, mappedInput, "Memory", "tb_mem", std::unique_ptr<ToolApp>(new (std::nothrow) MemoryTool())));
}
