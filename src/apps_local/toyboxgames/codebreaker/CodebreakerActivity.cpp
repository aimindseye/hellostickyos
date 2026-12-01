// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#include "CodebreakerActivity.h"

#include "../common/ToyboxBridge.h"
#include "tool_code.h"

std::unique_ptr<Activity> CodebreakerActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return std::unique_ptr<Activity>(new (std::nothrow) toyboxport::ToyboxAppActivity(
      renderer, mappedInput, "Codebreaker", "tb_code", std::unique_ptr<ToolApp>(new (std::nothrow) CodeTool())));
}
