#pragma once

#include <Arduino.h>

struct C6TpmsWheelSnapshot {
    bool valid;
    bool stale;
    uint16_t pressureKpa;
    bool temperatureValid;
    int8_t temperatureC;
    uint32_t sourceAgeSeconds;
};

struct C6TpmsSnapshot {
    C6TpmsWheelSnapshot wheels[4];
    bool lowPressureAlarm;
    bool highPressureWarning;
};

void c6TpmsSetup();
void c6TpmsLoop();
bool c6TpmsDecodeAdvertisement(const String &manufacturerData, const String &name,
                               const String &address, int rssi, bool advertisesFbb0);
String c6TpmsStatusJson();
String c6TpmsProvisioningJson();
void c6TpmsPairingBegin();
void c6TpmsPairingCancel();
bool c6TpmsPairingBind(uint8_t wheelIndex, const String &address,
                       const String &protocol, String &error);
bool c6TpmsPairingUnbind(uint8_t wheelIndex, String &error);
C6TpmsSnapshot c6TpmsSnapshot();
void c6TpmsPrintStatus();
bool c6TpmsDiagnosticEnabled();
