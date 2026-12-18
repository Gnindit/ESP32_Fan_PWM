#include <WiFi.h>
#include "wifi_secrets.h"
#include <PubSubClient.h>

// Wi-Fi credentials
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

// MQTT Broker
const char* mqtt_server = MQTT_SERVER;

// PWM settings
const int pwmPin1 = 27;
const int pwmPin2 = 14;
const int freq = 25000;
const int pwmChannel = 0;
const int resolution = 8; // 8-bit (0-255)

int print = 0;

WiFiClient espClient;
PubSubClient client(espClient);

void setup_wifi() {
  delay(10);
  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("WiFi connected");
  Serial.println(WiFi.localIP());
}

void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message received on topic: ");
  Serial.println(topic);

  payload[length] = '\0'; // Null-terminate payload
  String message = String((char*)payload);

  int pwmValue = message.toInt();
  pwmValue = constrain(pwmValue, 0, 255); // Clamp to valid PWM range
  // int inputValue = 75;  // Example input between 0–100
  // int outputValue = map(inputValue, 0, 100, 0, 255);  // Result: 191
  ledcWrite(pwmPin1, pwmValue);
  delay(100);
  ledcWrite(pwmPin2, pwmValue);
  delay(100);
  int pwmval1 = ledcRead(pwmPin1);
  delay(100);
  int pwmval2 = ledcRead(pwmPin2);
  delay(100);
  Serial.print("PWM1 set to: " );
  Serial.println(pwmval1);
  Serial.print("PWM2 set to: " );
  Serial.println(pwmval2);
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect("ESP32Client")) {
      Serial.println("connected");
      client.subscribe("esp32/pwm");
      // client.subscribe("esp32/pwm2");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

    ledcAttach(pwmPin1, freq, resolution);
    ledcAttach(pwmPin2, freq, resolution);    
  // ledcAttach(pwmPin1, pwmChannel);
  // ledcAttach(pwmPin1, freq, resolution, pwmChannel);

  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }

if (print == 1) {
  int pwmval1 = ledcRead(pwmPin1);
  delay(100);
  int pwmval2 = ledcRead(pwmPin2);
  delay(100);
  Serial.print("PWM1 set to: " );
  Serial.println(pwmval1);
  Serial.print("PWM2 set to: " );
  Serial.println(pwmval2);
  print = 0;
}

  client.loop();
}
