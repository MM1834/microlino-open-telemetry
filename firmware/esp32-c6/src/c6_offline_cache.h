#pragma once

#include <Arduino.h>

class MotAwsIotClient;

enum class C6SupplyHistorySource : uint8_t {
    Bm2,
    Bm6,
};

void c6OfflineCacheSetup();
void c6OfflineCacheCaptureBatteryWarning();
void c6OfflineCacheLoop(
    MotAwsIotClient &client,
    bool awsConnected,
    bool freshLivePublished
);
void c6OfflineCacheHandleAwsMessage(char *topic, uint8_t *payload, unsigned int length);
void c6OfflineCachePurge();
size_t c6OfflineCacheImportSupplyHistory(
    const uint16_t *voltageCentiV,
    size_t count,
    uint32_t latestUtcSeconds,
    C6SupplyHistorySource source
);
String c6OfflineCacheStatusJson();
