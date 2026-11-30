#include "lite_supply.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr uint8_t SUPPLY_ADC_PIN = 4;
constexpr uint8_t SAMPLE_COUNT = 9;
constexpr uint32_t SAMPLE_INTERVAL_MS = 1000;
constexpr float DIVIDER_RATIO = 116.0f / 16.0f;
constexpr float BOARD_OFFSET_V = 0.2f;
constexpr float VALID_MIN_V = 6.0f;
constexpr float VALID_MAX_V = 18.0f;
constexpr float UNDERVOLTAGE_ENTER_V = 11.8f;
constexpr float UNDERVOLTAGE_EXIT_V = 12.2f;
constexpr uint32_t QUALIFY_MS = 60000;

uint32_t lastSampleMs = 0;
uint32_t candidateSinceMs = 0;
uint16_t adcMillivolts = 0;
float supplyVoltage = NAN;
bool valid = false;
bool undervoltage = false;
bool candidate = false;

uint16_t medianMillivolts()
{
    uint16_t values[SAMPLE_COUNT];
    for (uint8_t i = 0; i < SAMPLE_COUNT; ++i) {
        values[i] = static_cast<uint16_t>(analogReadMilliVolts(SUPPLY_ADC_PIN));
        delayMicroseconds(500);
    }
    std::sort(values, values + SAMPLE_COUNT);
    return values[SAMPLE_COUNT / 2];
}

void updateState(bool nextCandidate, uint32_t now)
{
    if (nextCandidate == undervoltage) {
        candidate = nextCandidate;
        candidateSinceMs = 0;
        return;
    }
    if (candidate != nextCandidate || candidateSinceMs == 0) {
        candidate = nextCandidate;
        candidateSinceMs = now;
        return;
    }
    if (now - candidateSinceMs >= QUALIFY_MS) {
        undervoltage = nextCandidate;
        candidateSinceMs = 0;
        Serial.printf("12V supply state=%s voltage=%.2fV\n",
                      undervoltage ? "undervoltage" : "normal", supplyVoltage);
    }
}
}

void liteSupplySetup()
{
    analogReadResolution(12);
    analogSetPinAttenuation(SUPPLY_ADC_PIN, ADC_11db);
    liteSupplyLoop();
}

void liteSupplyLoop()
{
    const uint32_t now = millis();
    if (lastSampleMs != 0 && now - lastSampleMs < SAMPLE_INTERVAL_MS) return;
    lastSampleMs = now;
    adcMillivolts = medianMillivolts();

    // Original WiCAN upstream firmware uses the 116:16 divider ratio for the
    // OBD hardware and a +0.2 V board correction. Physical MOT calibration is
    // still an acceptance gate for this hardware revision.
    supplyVoltage = adcMillivolts / 1000.0f * DIVIDER_RATIO + BOARD_OFFSET_V;
    valid = std::isfinite(supplyVoltage) && supplyVoltage >= VALID_MIN_V &&
        supplyVoltage <= VALID_MAX_V;
    if (!valid) {
        candidateSinceMs = 0;
        return;
    }
    updateState(undervoltage
        ? supplyVoltage < UNDERVOLTAGE_EXIT_V
        : supplyVoltage < UNDERVOLTAGE_ENTER_V, now);
}

bool liteSupplyValid() { return valid; }
float liteSupplyVoltage() { return supplyVoltage; }
uint16_t liteSupplyAdcMillivolts() { return adcMillivolts; }
bool liteSupplyUndervoltage() { return valid && undervoltage; }
const char *liteSupplyStateName()
{
    if (!valid) return "unavailable";
    if (undervoltage) return "undervoltage";
    if (candidateSinceMs != 0) return candidate ? "qualifying-low" : "recovering";
    return "normal";
}

