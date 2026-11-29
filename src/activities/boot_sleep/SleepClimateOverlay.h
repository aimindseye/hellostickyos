#pragma once

class GfxRenderer;

namespace sleepclimate {

struct Reading {
  float tempC = 0.0f;
  float humidityPct = 0.0f;
  bool valid = false;
};

// Reads the on-board climate sensor once when SETTINGS.sleepClimate is enabled.
Reading sampleIfEnabled();

// Draws a compact temperature/humidity badge into the active framebuffer/plane.
// Call after background/content rendering and before displayBuffer() (or before
// invertScreen() on light-to-dark themes so polarity stays consistent).
void draw(const GfxRenderer& renderer, const Reading& reading, bool topLeft = false);

}  // namespace sleepclimate
