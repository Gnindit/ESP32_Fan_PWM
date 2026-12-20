#include "fan_settings.h"
#include <Preferences.h>
#include <cassert>
#include <iostream>

int main() {
  assert(loadFanDuty(256) == 0);
  assert(Preferences::writes == 0);
  for (int maximum : {255, 256}) {
    for (int duty = 0; duty <= maximum; ++duty) {
      assert(saveFanDuty(duty, maximum));
      assert(loadFanDuty(maximum) == duty);
      const int writes = Preferences::writes;
      assert(saveFanDuty(duty, maximum));
      assert(Preferences::writes == writes);
    }
  }
  assert(saveFanDuty(255, 255));
  assert(loadFanDuty(256) == 256);
  assert(saveFanDuty(128, 256));
  assert(loadFanDuty(255) == 128);
  Preferences::failWrites = true;
  assert(!saveFanDuty(0, 256));
  assert(loadFanDuty(256) == 128);
  Preferences::failWrites = false;
  assert(saveFanDuty(0, 256));
  assert(loadFanDuty(256) == 0);
  Preferences::numbers["level"] = 65281;
  assert(loadFanDuty(256) == 0);
  assert(!saveFanDuty(-1, 256));
  assert(!saveFanDuty(257, 256));
  assert(!saveFanDuty(0, 0));
  std::cout << "Fan setting persistence tests passed\n";
}
