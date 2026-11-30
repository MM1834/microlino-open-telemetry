#pragma once

#include <Arduino.h>

void liteNetworkSetup();
void liteNetworkLoop();
bool liteNetworkReady();
bool liteNetworkApActive();
String liteNetworkApSsid();
String liteNetworkProfileName();
String liteNetworkState();
String liteNetworkReason();
