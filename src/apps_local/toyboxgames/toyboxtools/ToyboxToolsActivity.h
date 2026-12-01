// Ported from Sticky Toybox (https://github.com/z4b333/sticky-toybox)
// Copyright (c) 2026 z4b333 — MIT License
#pragma once

#include <memory>

#include "../../../activities/Activity.h"

class ToyboxToolsActivity {
 public:
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
};
