#pragma once

#include <Arduino.h>

void liteAbrpSetup();
void liteAbrpLoop();
String liteAbrpStatus();
bool liteAbrpHealthy();
uint32_t liteAbrpFailureSequence();
