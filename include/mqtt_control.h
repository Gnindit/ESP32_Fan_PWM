#pragma once
#include <Arduino.h>

void setupMqtt(void (*setDuty)(uint8_t));
void loopMqtt();
