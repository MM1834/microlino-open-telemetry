#pragma once

#include <Arduino.h>

#include "display/mot_display_ble_protocol.h"

struct C6DisplayIdentitySnapshot {
    bool valid = false;
    bool connected = false;
    char target[MotDisplayBle::kDisplayIdentityTargetBytes]{};
    char firmwareVersion[MotDisplayBle::kOtaVersionBytes]{};
};

void c6DisplayBleSetup();
void c6DisplayBleLoop();
void c6DisplayBleResumeAdvertising();
String c6DisplayBleStatusJson();
C6DisplayIdentitySnapshot c6DisplayBleIdentitySnapshot();
bool c6DisplayBleSetSimulation(uint16_t speedDeciKmh, uint32_t durationMs = 900000U);
bool c6DisplayBleSetDemoSimulation(const String &mode, uint32_t durationMs = 900000U);
void c6DisplayBleStopSimulation();
String c6DisplayBleSimulationStatusJson();
bool c6DisplayBleSetRemoteOtaOffer(
    const char *path, const char *target, const char *predecessor,
    const char *version, uint32_t size, const char *sha256Hex,
    const char *signingKeyId, const char *signatureBase64);
void c6DisplayBleClearRemoteOtaOffer();
