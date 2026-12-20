#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <esp_arduino_version.h>
#include "network_config.h"
#include "ota_update.h"
#include "web_pages.h"
#include "mqtt_control.h"
#include "fan_settings.h"

// Preserve the original wiring and PWM frequency. Both outputs share one speed.
constexpr int pwmPin1 = 27;
constexpr int pwmPin2 = 14;
constexpr int frequency = 25000;
constexpr int resolution = 8;
// Arduino-ESP32 4.x changed the full-duty value to 2^resolution.
#if ESP_ARDUINO_VERSION_MAJOR >= 4
constexpr int maxDuty = 256;
#else
constexpr int maxDuty = 255;
#endif
constexpr char hostname[] = "esp32-fan";

WebServer server(80);
int speedPercent = 0;
int appliedDuty = 0;
bool pwmReady = false;
bool wasConnected = false;
bool mdnsStarted = false;
unsigned long lastReconnect = 0;


void writeDuty(int duty, bool persist = true) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pwmPin1, duty);
  ledcWrite(pwmPin2, duty);
#else
  ledcWrite(0, duty);
  ledcWrite(1, duty);
#endif
  appliedDuty = duty;
  speedPercent = (duty * 100 + maxDuty / 2) / maxDuty;
  if (persist && !saveFanDuty(duty, maxDuty)) {
    Serial.println("Fan speed applied but could not be saved for restart.");
  }
}

void writeSpeed(int percent) {
  writeDuty((percent * maxDuty + 50) / 100);
}

void writeMqttDuty(uint8_t value) {
  // Preserve MQTT's 0-255 scale, including full duty across core versions.
  writeDuty((value * maxDuty + 127) / 255);
}

void sendStatus() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", String("{\"percent\":") + speedPercent +
              ",\"duty\":" + appliedDuty +
              ",\"maxDuty\":" + maxDuty + "}");
}

void handleSpeed() {
  // Require decimal digits only; invalid requests must never change the outputs.
  const String input = server.arg("percent");
  if (!server.hasArg("percent") || input.length() == 0 || input.length() > 3) {
    server.send(400, "text/plain", "Expected percent from 0 to 100");
    return;
  }
  for (unsigned int i = 0; i < input.length(); ++i) {
    if (input[i] < '0' || input[i] > '9') {
      server.send(400, "text/plain", "Expected percent from 0 to 100");
      return;
    }
  }
  const int percent = input.toInt();
  if (percent > 100) {
    server.send(400, "text/plain", "Expected percent from 0 to 100");
    return;
  }
  writeSpeed(percent);
  sendStatus();
}

void setup() {
  Serial.begin(115200);
  loadNetworkConfig();
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  const bool firstReady = ledcAttach(pwmPin1, frequency, resolution);
  const bool secondReady = ledcAttach(pwmPin2, frequency, resolution);
  pwmReady = firstReady && secondReady;
#else
  const double firstFrequency = ledcSetup(0, frequency, resolution);
  const double secondFrequency = ledcSetup(1, frequency, resolution);
  ledcAttachPin(pwmPin1, 0);
  ledcAttachPin(pwmPin2, 1);
  pwmReady = firstFrequency > 0 && secondFrequency > 0;
#endif
  if (!pwmReady) {
    Serial.println("PWM initialization failed; check the board and GPIO pins.");
    return;
  }
  writeDuty(loadFanDuty(maxDuty), false);

  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", indexHtml);
  });
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/speed", HTTP_POST, handleSpeed);
  setupOta(server);
  setupMqtt(writeMqttDuty);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname);
  WiFi.setAutoReconnect(true);
  WiFi.begin(networkConfig().ssid.c_str(), networkConfig().password.c_str());
  lastReconnect = millis();
  server.begin();
  Serial.println("Connecting to Wi-Fi; fan control will be available on the local network.");
}

void loop() {
  handleOtaLoop();
  if (!pwmReady) {
    delay(10);
    return;
  }
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    Serial.print("Fan control: http://");
    Serial.println(WiFi.localIP());
    mdnsStarted = MDNS.begin(hostname);
    if (mdnsStarted) {
      MDNS.addService("http", "tcp", 80);
      Serial.println("Also available at http://esp32-fan.local/ where mDNS is supported.");
    }
  } else if (!connected && wasConnected) {
    if (mdnsStarted) MDNS.end();
    mdnsStarted = false;
    Serial.println("Wi-Fi disconnected; keeping the last fan command and reconnecting.");
  }
  wasConnected = connected;
  if (!connected && millis() - lastReconnect >= 15000) {
    lastReconnect = millis();
    WiFi.reconnect();
  }
  if (connected) {
    server.handleClient();
    if (!otaBusy()) loopMqtt();
  }
  delay(2);
}
