#pragma once
#include <WebServer.h>

void setupOta(WebServer &webServer);
void handleOtaLoop();

// Shared gate for manual uploads and background GitHub operations.
bool otaTryLock();
void otaUnlock();
bool otaBusy();
void otaScheduleRestart();
