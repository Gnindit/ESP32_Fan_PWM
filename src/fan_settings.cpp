#include "fan_settings.h"
#include <Preferences.h>

namespace {
// Divisible by both 255 and 256, preserving PWM precision across core versions.
constexpr int storedScale = 65280;
constexpr uint16_t unset = 65535;
}

int loadFanDuty(int maxDuty) {
  Preferences preferences;
  if (!preferences.begin("fan-speed", false)) {
    Serial.println("Could not read saved fan speed; starting at 0%.");
    return 0;
  }
  const uint16_t level = preferences.getUShort("level", unset);
  preferences.end();
  if (level > storedScale) return 0;
  return (level * maxDuty + storedScale / 2) / storedScale;
}

bool saveFanDuty(int duty, int maxDuty) {
  if (maxDuty <= 0 || maxDuty > 256 || duty < 0 || duty > maxDuty) return false;
  const uint16_t level = (duty * storedScale + maxDuty / 2) / maxDuty;
  Preferences preferences;
  if (!preferences.begin("fan-speed", false)) return false;
  if (preferences.getUShort("level", unset) != level) {
    preferences.putUShort("level", level);
  }
  const bool saved = preferences.getUShort("level", unset) == level;
  preferences.end();
  return saved;
}
