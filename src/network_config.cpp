#include "network_config.h"
#include <Preferences.h>

#if __has_include("wifi_secrets.h") && !defined(FAN_RELEASE_BUILD)
#include "wifi_secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#define MQTT_SERVER ""
#define MQTT_PORT 1883
#define MQTT_TOPIC "esp32/pwm"
#define MQTT_USERNAME ""
#define MQTT_PASSWORD ""
#endif

namespace {
NetworkConfig config;
}

void loadNetworkConfig() {
  config.ssid = WIFI_SSID;
  config.password = WIFI_PASSWORD;
  config.mqttServer = MQTT_SERVER;
  config.mqttPort = MQTT_PORT;
  config.mqttTopic = MQTT_TOPIC;
  config.mqttUsername = MQTT_USERNAME;
  config.mqttPassword = MQTT_PASSWORD;
  Preferences preferences;
  if (!preferences.begin("fan-network", false)) {
    Serial.println("Could not open network settings; GitHub updates are disabled.");
    return;
  }
  bool stored = true;
  auto save = [&](const char *key, const String &value) {
    if (!preferences.isKey(key) || preferences.getString(key) != value) {
      preferences.putString(key, value);
      if (!preferences.isKey(key) || preferences.getString(key) != value) stored = false;
    }
  };
  // Local builds provision configuration; public builds leave saved values intact.
  if (config.ssid.length()) {
    save("ssid", config.ssid);
    save("password", config.password);
    save("mqtt-server", config.mqttServer);
    save("mqtt-topic", config.mqttTopic);
    save("mqtt-user", config.mqttUsername);
    save("mqtt-password", config.mqttPassword);
    if (preferences.getUShort("mqtt-port", 0) != config.mqttPort) {
      preferences.putUShort("mqtt-port", config.mqttPort);
      if (preferences.getUShort("mqtt-port", 0) != config.mqttPort) stored = false;
    }
  }
  config.ssid = preferences.getString("ssid", config.ssid);
  config.password = preferences.getString("password", config.password);
  config.mqttServer = preferences.getString("mqtt-server", config.mqttServer);
  config.mqttTopic = preferences.getString("mqtt-topic", config.mqttTopic);
  config.mqttUsername = preferences.getString("mqtt-user", config.mqttUsername);
  config.mqttPassword = preferences.getString("mqtt-password", config.mqttPassword);
  config.mqttPort = preferences.getUShort("mqtt-port", config.mqttPort);
  config.saved = stored && !config.ssid.isEmpty();
  preferences.end();
}

const NetworkConfig &networkConfig() { return config; }
