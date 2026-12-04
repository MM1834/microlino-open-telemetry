#pragma once

#include <Arduino.h>

class WebServer;

void c6DisplayWifiOtaRegisterRoutes(WebServer &server);
bool c6DisplayWifiOtaStart(const char *path, uint32_t imageSize);
bool c6DisplayWifiOtaRequest(const char *path, uint32_t imageSize);
void c6DisplayWifiOtaStop();
void c6DisplayWifiOtaPeerReconnected();
void c6DisplayWifiOtaLoop();
bool c6DisplayWifiOtaActive();
bool c6DisplayWifiOtaGrantReady();
bool c6DisplayWifiOtaExclusiveMode();
const void *c6DisplayWifiOtaGrantData();
size_t c6DisplayWifiOtaGrantSize();
