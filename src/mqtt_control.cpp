#include "mqtt_control.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include "network_config.h"

namespace {
WiFiClient transport;
PubSubClient mqtt(transport);
void (*applyDuty)(uint8_t) = nullptr;
unsigned long lastAttempt = 0;
bool attempted = false;

void receiveCommand(char *topic, byte *payload, unsigned int length) {
  if (strcmp(topic, networkConfig().mqttTopic.c_str()) != 0 || !applyDuty || length == 0 || length > 3) return;
  unsigned int value = 0;
  for (unsigned int i = 0; i < length; ++i) {
    if (payload[i] < '0' || payload[i] > '9') return;
    value = value * 10 + payload[i] - '0';
  }
  if (value > 255) return;
  applyDuty(static_cast<uint8_t>(value));
}
}  // namespace

void setupMqtt(void (*setDuty)(uint8_t)) {
  applyDuty = setDuty;
  // Bound TCP connect and MQTT response waits; never wait in a reconnect loop.
  transport.setConnectionTimeout(1000);
  mqtt.setSocketTimeout(1);
  mqtt.setServer(networkConfig().mqttServer.c_str(), networkConfig().mqttPort);
  mqtt.setCallback(receiveCommand);
  if (strlen(networkConfig().mqttServer.c_str()) == 0) {
    Serial.println("MQTT inactive: set MQTT_SERVER in include/wifi_secrets.h to enable it.");
  }
}

void loopMqtt() {
  if (strlen(networkConfig().mqttServer.c_str()) == 0 || WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connected()) {
    mqtt.loop();
    return;
  }
  if (attempted && millis() - lastAttempt < 10000) return;
  lastAttempt = millis();
  attempted = true;
  String id = String("esp32-fan-") + WiFi.macAddress();
  const bool connected = strlen(networkConfig().mqttUsername.c_str()) > 0
      ? mqtt.connect(id.c_str(), networkConfig().mqttUsername.c_str(), networkConfig().mqttPassword.c_str())
      : mqtt.connect(id.c_str());
  if (connected) {
    if (mqtt.subscribe(networkConfig().mqttTopic.c_str())) Serial.println("MQTT connected and subscribed.");
    else {
      mqtt.disconnect();
      Serial.println("MQTT subscription failed; will retry.");
    }
  } else {
    Serial.println("MQTT unavailable; will retry. Web control remains enabled.");
  }
}
