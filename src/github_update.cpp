#include "github_update.h"
#include "ota_update.h"
#include "ota_policy.h"
#include "network_config.h"
#include "build_info.h"
#include <ArduinoJson.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <time.h>

namespace {
constexpr char repository[] = "Gnindit/ESP32_Fan_PWM";
constexpr char assetName[] = "esp32-fan-esp32dev.bin";
constexpr char manifestName[] = "esp32-fan-esp32dev.json";
constexpr char latestUrl[] = "https://api.github.com/repos/Gnindit/ESP32_Fan_PWM/releases/latest";
struct Release { String tag, url, hash; size_t size = 0; };
struct State { String phase = "idle", message = "Ready to check GitHub.", latest; int progress = 0; bool available = false; };
State state;
Release candidate;
SemaphoreHandle_t stateMutex;
String pageToken;

struct Guard {
  Guard() { xSemaphoreTake(stateMutex, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(stateMutex); }
};
void report(const char *phase, const String &message, int progress = 0) {
  Guard guard; state.phase = phase; state.message = message; state.progress = progress;
}

struct Download {
  esp_http_client_handle_t client = nullptr;
  String location;
  int status = 0;
  int64_t length = -1;
  ~Download() { close(); }
  void close() {
    if (client) { esp_http_client_close(client); esp_http_client_cleanup(client); client = nullptr; }
  }
  static esp_err_t event(esp_http_client_event_t *event) {
    auto *self = static_cast<Download *>(event->user_data);
    if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key &&
        strcasecmp(event->header_key, "Location") == 0) self->location = event->header_value;
    return ESP_OK;
  }
  bool open(String url) {
    for (int redirect = 0; redirect <= 5; ++redirect) {
      close(); location = "";
      if (!OtaPolicy::allowedUrl(url.c_str())) return false;
      esp_http_client_config_t config = {};
      config.url = url.c_str();
      config.crt_bundle_attach = esp_crt_bundle_attach;
      config.timeout_ms = 15000;
      config.buffer_size = 2048;
      config.buffer_size_tx = 4096; // GitHub signed redirect URLs exceed 512 bytes.
      config.disable_auto_redirect = true;
      config.event_handler = event;
      config.user_data = this;
      config.user_agent = "ESP32-Fan-PWM";
      client = esp_http_client_init(&config);
      if (!client || esp_http_client_open(client, 0) != ESP_OK) return false;
      length = esp_http_client_fetch_headers(client);
      status = esp_http_client_get_status_code(client);
      if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
        if (location.isEmpty()) return false;
        url = location;
        continue;
      }
      return status == 200;
    }
    return false;
  }
  bool readText(String &text, size_t limit) {
    text = "";
    if (length > static_cast<int64_t>(limit)) return false;
    uint8_t bytes[1024];
    unsigned long deadline = millis();
    while (millis() - deadline < 60000) {
      int count = esp_http_client_read(client, reinterpret_cast<char *>(bytes), sizeof(bytes));
      if (count < 0) return false;
      if (!count) return esp_http_client_is_complete_data_received(client);
      if (text.length() + count > limit) return false;
      text.concat(reinterpret_cast<char *>(bytes), count);
      vTaskDelay(1);
    }
    return false;
  }
};

bool syncClock() {
  if (time(nullptr) > 1735689600) return true;
  configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
  const unsigned long start = millis();
  while (time(nullptr) < 1735689600 && millis() - start < 20000) vTaskDelay(pdMS_TO_TICKS(100));
  return time(nullptr) > 1735689600;
}

bool discover(Release &release, String &error) {
  Download request;
  if (!request.open(latestUrl)) {
    if (request.status == 404) error = "No published GitHub release is available yet.";
    else if (request.status == 403 || request.status == 429) error = "GitHub rate limit reached. Try again later.";
    else error = "Could not reach GitHub over verified HTTPS. Check Internet access and device time.";
    return false;
  }
  String response;
  if (!request.readText(response, 32768)) { error = "GitHub release response was incomplete or too large."; return false; }
  request.close();
  JsonDocument json;
  JsonDocument filter;
  filter["tag_name"] = true; filter["draft"] = true; filter["prerelease"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  filter["assets"][0]["size"] = true;
  if (deserializeJson(json, response, DeserializationOption::Filter(filter))) { error = "Invalid GitHub release response."; return false; }
  release.tag = json["tag_name"] | "";
  OtaPolicy::Version version;
  if (json["draft"].as<bool>() || json["prerelease"].as<bool>() || !OtaPolicy::parseVersion(release.tag.c_str(), version)) {
    error = "The latest release must use a stable vMAJOR.MINOR.PATCH tag."; return false;
  }
  const String base = String("https://github.com/") + repository + "/releases/download/" + release.tag + "/";
  bool foundFirmware = false, foundManifest = false;
  size_t assetSize = 0;
  for (JsonObject asset : json["assets"].as<JsonArray>()) {
    const String name = asset["name"] | "";
    const String url = asset["browser_download_url"] | "";
    if (name == assetName && url == base + assetName) { foundFirmware = true; assetSize = asset["size"].as<size_t>(); }
    if (name == manifestName && url == base + manifestName) foundManifest = true;
  }
  if (!foundFirmware || !foundManifest) { error = "Release firmware assets are not ready. Wait for the Firmware workflow to finish."; return false; }
  // Free the potentially large API document before opening the next TLS connection.
  json.clear(); filter.clear(); response = String();
  if (!request.open(base + manifestName) || !request.readText(response, 2048) || deserializeJson(json, response)) {
    error = "Could not read the firmware manifest."; return false;
  }
  release.size = json["size"].as<size_t>();
  release.hash = json["sha256"] | "";
  const esp_partition_t *partition = esp_ota_get_next_update_partition(nullptr);
  if (json["schema"].as<int>() != 1 || String(json["project"] | "") != repository ||
      String(json["target"] | "") != "esp32dev" || String(json["chip"] | "") != "esp32" ||
      String(json["version"] | "") != release.tag || String(json["asset"] | "") != assetName ||
      !OtaPolicy::validSha256(release.hash.c_str()) || !partition || release.size < 24 ||
      release.size > partition->size || release.size != assetSize) {
    error = "Release manifest does not match this board, image, or OTA slot."; return false;
  }
  release.url = base + assetName;
  return true;
}

bool install(const Release &release, String &error) {
  Download firmware;
  if (!firmware.open(release.url) || firmware.length != static_cast<int64_t>(release.size)) {
    error = "Could not download the firmware or its size changed."; return false;
  }
  if (!Update.begin(release.size, U_FLASH)) { error = Update.errorString(); return false; }
  if (!Update.setSHA256(release.hash.c_str())) { error = "Invalid firmware checksum."; Update.abort(); return false; }
  uint8_t bytes[2048];
  size_t received = 0;
  uint8_t header[24];
  size_t headerLength = 0;
  const unsigned long start = millis();
  while (received < release.size && millis() - start < 180000) {
    const size_t wanted = (release.size - received < sizeof(bytes)) ? release.size - received : sizeof(bytes);
    const int count = esp_http_client_read(firmware.client, reinterpret_cast<char *>(bytes), wanted);
    if (count <= 0) { error = "Firmware download was interrupted."; Update.abort(); return false; }
    size_t consumed = 0;
    if (headerLength < sizeof(header)) {
      consumed = (static_cast<size_t>(count) < sizeof(header) - headerLength) ? count : sizeof(header) - headerLength;
      memcpy(header + headerLength, bytes, consumed);
      headerLength += consumed;
      if (headerLength == sizeof(header)) {
        if (!OtaPolicy::validEsp32Header(header, headerLength)) {
          error = "Firmware is not an ESP32 application image."; Update.abort(); return false;
        }
        if (Update.write(header, sizeof(header)) != sizeof(header)) {
          error = Update.errorString(); Update.abort(); return false;
        }
      }
    }
    const size_t remainder = count - consumed;
    if (remainder && Update.write(bytes + consumed, remainder) != remainder) {
      error = Update.errorString(); Update.abort(); return false;
    }
    received += count;
    report("downloading", "Downloading and verifying firmware…", received * 100 / release.size);
    vTaskDelay(1);
  }
  if (received != release.size) { error = "Firmware download timed out."; Update.abort(); return false; }
  if (!Update.end()) { error = Update.errorString(); if (Update.isRunning()) Update.abort(); return false; }
  return true;
}

void worker(void *argument) {
  const bool installing = argument != nullptr;
  String error;
  bool success = false;
  if (WiFi.status() != WL_CONNECTED) error = "Connect to Wi-Fi before checking GitHub.";
  else if (!syncClock()) error = "Could not synchronize the clock for HTTPS. Check Internet access.";
  else if (installing) {
    Release release;
    { Guard guard; release = candidate; }
    success = install(release, error);
    if (success) {
      report("restarting", "Firmware installed. Restarting controller.", 100);
      otaScheduleRestart();
    }
  } else {
    Release release;
    success = discover(release, error);
    if (success) {
      const bool available = OtaPolicy::newer(release.tag.c_str(), FIRMWARE_VERSION);
      Guard guard;
      candidate = release;
      state.latest = release.tag;
      state.available = available;
      state.phase = "ready";
      state.message = available ? "A newer firmware version is available." : "You already have this version or a newer version.";
    }
  }
  if (!success) {
    { Guard guard; state.available = false; }
    report("error", error);
  }
  if (!installing || !success) otaUnlock();
  vTaskDelete(nullptr);
}

void startJob(WebServer &server, bool installing) {
  if (server.header("X-OTA-Token") != pageToken) { server.send(403, "text/plain", "Reload the update page and try again."); return; }
  if (!networkConfig().saved) { server.send(503, "text/plain", "Install a local build once to save Wi-Fi/MQTT settings before using public firmware."); return; }
  if (!otaTryLock()) { server.send(409, "text/plain", "Another update operation is active."); return; }
  if (installing) {
    Guard guard;
    if (!state.available || server.arg("version") != candidate.tag) {
      otaUnlock(); server.send(409, "text/plain", "Check for a newer version first."); return;
    }
    state.available = false;
  }
  report(installing ? "downloading" : "checking", installing ? "Starting firmware download…" : "Checking GitHub Releases…");
  if (xTaskCreate(worker, "github-ota", 16384, installing ? reinterpret_cast<void *>(1) : nullptr, 1, nullptr) != pdPASS) {
    report("error", "Not enough memory to start the update.");
    otaUnlock(); server.send(503, "text/plain", "Not enough memory to start the update."); return;
  }
  server.send(202, "text/plain", installing ? "Firmware download started." : "Checking GitHub.");
}
}

void setupGithubUpdate(WebServer &server, const String &uploadToken) {
  pageToken = uploadToken;
  stateMutex = xSemaphoreCreateMutex();
  if (!stateMutex) return;
  server.on("/api/github/status", HTTP_GET, [&server]() {
    JsonDocument json;
    {
      Guard guard;
      json["phase"] = state.phase; json["message"] = state.message;
      json["latest"] = state.latest; json["available"] = state.available;
      json["progress"] = state.progress;
    }
    json["current"] = FIRMWARE_VERSION;
    json["busy"] = otaBusy();
    String result; serializeJson(json, result);
    server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", result);
  });
  server.on("/api/github/check", HTTP_POST, [&server]() { startJob(server, false); });
  server.on("/api/github/install", HTTP_POST, [&server]() { startJob(server, true); });
}
