#pragma once
#include <Arduino.h>

struct NetworkConfig {
  String ssid, password, mqttServer, mqttTopic, mqttUsername, mqttPassword;
  uint16_t mqttPort = 1883;
  bool saved = false;
};

void loadNetworkConfig();
const NetworkConfig &networkConfig();
