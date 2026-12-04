#pragma once

#include <Arduino.h>

void liteTelemetryCadenceSetup();
void liteTelemetryCadenceUpdate();
uint32_t liteTelemetryCadenceEventGeneration();
uint32_t liteTelemetryCadenceIntervalMs(uint32_t activeIntervalMs);
const char *liteTelemetryCadenceMode();
