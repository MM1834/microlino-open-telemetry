#pragma once

#include <Arduino.h>

bool liteCanSetup();
void liteCanLoop();
void liteCanSetMonitor(bool enabled);
void liteCanPrintDiagnostics();
bool liteCanMonitorEnabled();
uint32_t liteCanFrames();
uint32_t liteCanErrors();
bool liteCanAlert();
