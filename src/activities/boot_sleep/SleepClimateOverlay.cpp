#include "SleepClimateOverlay.h"

#include <GfxRenderer.h>
#include <HalEnvironmentSensor.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "CrossPointSettings.h"
#include "fontIds.h"

namespace sleepclimate {

Reading sampleIfEnabled() {
  Reading out;
  if (!SETTINGS.sleepClimate) return out;
  HalEnvironmentSensor::Reading sensor;
  if (!halEnvironmentSensor.read(sensor)) return out;
  out.tempC = sensor.tempC;
  out.humidityPct = sensor.humidityPct;
  out.valid = true;
  return out;
}

void draw(const GfxRenderer& renderer, const Reading& reading, const bool topLeft) {
  if (!reading.valid) return;

  char label[32];
  std::snprintf(label, sizeof(label), "%.1f\xC2\xB0" "C \xC2\xB7 %d%%",
                static_cast<double>(reading.tempC), static_cast<int>(std::lround(reading.humidityPct)));

  constexpr int fontId = UI_10_FONT_ID;
  const auto bounds = renderer.getTextBounds(fontId, label);
  const int padX = 12;
  const int padY = 6;
  const int pillW = std::max(bounds.width, 40) + padX * 2;
  const int pillH = std::max(bounds.height, 14) + padY * 2;
  const int margin = 14;

  const int screenW = renderer.getScreenWidth();
  const int x = topLeft ? margin : std::max(margin, screenW - margin - pillW);
  const int y = margin;

  // Differential (non-absolute) gray planes encode "no nudge" as 0 (state=true)
  // and gray nudge as 1 (state=false). Clear the pill rect to 0 so underlying
  // gray pixels do not muddy the crisp B/W pill.
  if (renderer.getRenderMode() != GfxRenderer::BW && !renderer.grayPlanesAreAbsolute()) {
    renderer.fillRect(x, y, pillW, pillH, true);
    return;
  }

  renderer.fillRect(x, y, pillW, pillH, false);
  renderer.drawRect(x, y, pillW, pillH, 2, true);
  const int textX = x + (pillW - bounds.width) / 2 - bounds.left;
  const int textY = y + (pillH - bounds.height) / 2 - bounds.top;
  renderer.drawText(fontId, textX, textY, label, true);
}

}  // namespace sleepclimate
