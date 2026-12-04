#pragma once

#include <Arduino.h>

void liteSupplySetup();
void liteSupplyLoop();
bool liteSupplyValid();
float liteSupplyVoltage();
uint16_t liteSupplyAdcMillivolts();
bool liteSupplyUndervoltage();
const char *liteSupplyStateName();

