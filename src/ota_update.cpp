#include "ota_update.h"
#include "web_pages.h"
#include "github_update.h"
#include "build_info.h"
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <atomic>

namespace {
WebServer *web;
String token, uploadError;
bool started = false, finished = false, ownsLock = false;
size_t expectedSize = 0;
std::atomic<bool> operationBusy{false}, rebootPending{false};
unsigned long rebootAt = 0;

void releaseUpload() {
  if (ownsLock) {
    if (Update.isRunning()) Update.abort();
    otaUnlock();
    ownsLock = false;
  }
  started = finished = false;
}
void failUpload(const String &message) {
  uploadError = message;
  finished = false;
  if (ownsLock && Update.isRunning()) Update.abort();
}
void receiveUpload() {
  HTTPUpload &upload = web->upload();
  if (upload.status == UPLOAD_FILE_START) {
    if (started) {
      failUpload("Only one firmware file is allowed per update.");
      return;
    }
    started = true;
    finished = false;
    uploadError = "";
    ownsLock = otaTryLock();
    if (!ownsLock) { failUpload("Another update operation is active."); return; }
    if (web->header("X-OTA-Token") != token) {
      failUpload("Update session expired. Reload the update page.");
      return;
    }
    const String sizeHeader = web->header("X-Firmware-Size");
    uint64_t size = 0;
    if (sizeHeader.length() == 0 || sizeHeader.length() > 10) {
      failUpload("Missing or invalid firmware size."); return;
    }
    for (unsigned int i = 0; i < sizeHeader.length(); ++i) {
      if (sizeHeader[i] < '0' || sizeHeader[i] > '9') { failUpload("Invalid firmware size."); return; }
      size = size * 10 + (sizeHeader[i] - '0');
    }
    const esp_partition_t *partition = esp_ota_get_next_update_partition(nullptr);
    if (!partition || size == 0 || size > partition->size) {
      failUpload("Firmware does not fit an available OTA slot."); return;
    }
    if (upload.name != "firmware" || !upload.filename.endsWith(".bin")) {
      failUpload("Select a firmware.bin application image."); return;
    }
    expectedSize = static_cast<size_t>(size);
    if (!Update.begin(expectedSize, U_FLASH)) failUpload(Update.errorString());
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    failUpload("Upload interrupted. Current firmware retained.");
    releaseUpload();
  } else if (ownsLock && uploadError.isEmpty() && started) {
    if (upload.status == UPLOAD_FILE_WRITE) {
      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) failUpload(Update.errorString());
    } else if (upload.status == UPLOAD_FILE_END) {
      if (upload.totalSize != expectedSize) failUpload("Firmware upload size mismatch.");
      else finished = true;
    }
  }
}
void finishUpload() {
  if (!started || !ownsLock || !finished || !uploadError.isEmpty()) {
    if (uploadError.isEmpty()) failUpload("No complete firmware upload received.");
    web->send(400, "text/plain", uploadError);
    releaseUpload();
  } else if (!Update.end()) {
    failUpload(Update.errorString());
    web->send(400, "text/plain", String("Update failed: ") + uploadError);
    releaseUpload();
  } else {
    web->sendHeader("Connection", "close");
    web->send(200, "text/plain", "Firmware installed. Restarting controller.");
    ownsLock = started = finished = false;
    otaScheduleRestart();
  }
}
}

bool otaTryLock() { bool expected = false; return operationBusy.compare_exchange_strong(expected, true); }
void otaUnlock() { operationBusy.store(false); }
bool otaBusy() { return operationBusy.load(); }
void otaScheduleRestart() { rebootAt = millis(); rebootPending.store(true); }

void setupOta(WebServer &webServer) {
  web = &webServer;
  char randomToken[33];
  snprintf(randomToken, sizeof(randomToken), "%08lx%08lx%08lx%08lx",
           (unsigned long)esp_random(), (unsigned long)esp_random(),
           (unsigned long)esp_random(), (unsigned long)esp_random());
  token = randomToken;
  const char *headers[] = {"X-OTA-Token", "X-Firmware-Size"};
  web->collectHeaders(headers, 2);
  web->on("/update", HTTP_GET, []() {
    const esp_partition_t *partition = esp_ota_get_next_update_partition(nullptr);
    if (!partition) {
      web->send(503, "text/plain", "No OTA slot available. Install an OTA partition layout using USB."); return;
    }
    String page = FPSTR(updatePage);
    page.replace("$TOKEN$", token);
    page.replace("$MAX$", String(partition->size));
    page.replace("$VERSION$", FIRMWARE_VERSION);
    web->sendHeader("Cache-Control", "no-store");
    web->send(200, "text/html; charset=utf-8", page);
  });
  web->on("/update", HTTP_POST, finishUpload, receiveUpload);
  setupGithubUpdate(webServer, token);
}
void handleOtaLoop() {
  if (rebootPending.load() && millis() - rebootAt >= 750) ESP.restart();
}
