#pragma once

#include <Arduino.h>

class MotAwsIotClient;

struct C6RangeEstimateSnapshot {
    bool valid = false;
    bool cloudProfile = false;
    uint16_t rangeToTargetKm = 0;
    uint8_t targetSocPercent = 0;
    uint8_t confidencePercent = 0;
    uint32_t profileAgeSeconds = 0;
};

void c6RangeProfileSetup(const String &vehicleId, const String &topic);
bool c6RangeProfileHandleAwsMessage(char *topic, uint8_t *payload, unsigned int length);
void c6RangeProfileLoop(MotAwsIotClient &client, bool connected);
C6RangeEstimateSnapshot c6RangeProfileSnapshot();
