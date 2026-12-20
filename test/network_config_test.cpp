#include "network_config.h"
#include <Preferences.h>
#include <cassert>
#include <iostream>

int main() {
#ifdef FAN_RELEASE_BUILD
  loadNetworkConfig(); assert(!networkConfig().saved);
  Preferences::strings = {{"ssid", "stored-network"}, {"password", "stored-passphrase"},
                         {"mqtt-server", "stored-broker"}, {"mqtt-topic", "stored/topic"},
                         {"mqtt-user", "stored-user"}, {"mqtt-password", "stored-secret"}};
  Preferences::numbers["mqtt-port"] = 1885;
  loadNetworkConfig();
  assert(networkConfig().saved);
  assert(networkConfig().ssid == "stored-network");
  assert(networkConfig().password == "stored-passphrase");
  assert(networkConfig().mqttServer == "stored-broker");
  assert(networkConfig().mqttTopic == "stored/topic");
  assert(networkConfig().mqttUsername == "stored-user");
  assert(networkConfig().mqttPassword == "stored-secret");
  assert(networkConfig().mqttPort == 1885);
  assert(Preferences::writes == 0);
#else
  loadNetworkConfig();
  assert(networkConfig().saved);
  assert(networkConfig().ssid == "test-network");
  assert(networkConfig().mqttServer == "test-broker");
  assert(networkConfig().mqttPort == 1884);
  const int writes = Preferences::writes;
  loadNetworkConfig(); assert(Preferences::writes == writes);
  Preferences::strings.clear(); Preferences::numbers.clear(); Preferences::failWrites = true;
  loadNetworkConfig(); assert(!networkConfig().saved);
#endif
  std::cout << "Network persistence tests passed\n";
}
