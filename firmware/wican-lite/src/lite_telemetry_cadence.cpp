#include "lite_telemetry_cadence.h"

#include <math.h>

#include "lite_supply.h"
#include "telemetry/telemetry.h"

namespace {
constexpr float ACTIVE_POWER_W = 200.0f;
constexpr float POWER_PEAK_W = 12000.0f;
constexpr uint32_t SIGNAL_FRESH_MS = 10000;
constexpr uint32_t EVENT_WAKE_MS = 60000;
constexpr uint32_t PARKED_FIVE_AFTER_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t PARKED_TEN_AFTER_MS = 30UL * 60UL * 1000UL;
constexpr uint32_t CHARGING_INTERVAL_MS = 30000;
constexpr uint32_t PARKED_FIVE_INTERVAL_MS = 5UL * 60UL * 1000UL;
constexpr uint32_t PARKED_TEN_INTERVAL_MS = 10UL * 60UL * 1000UL;

enum class Mode : uint8_t { Active, Awake, Charging, ParkedFive, ParkedTen };

struct ObservedState {
    bool initialized = false;
    bool active = false;
    bool charging = false;
    bool plugged = false;
    bool undervoltage = false;
    bool powerPeak = false;
};

ObservedState observed;
uint32_t eventGeneration = 1;
uint32_t inactivitySinceMs = 0;
uint32_t wakeUntilMs = 0;
Mode mode = Mode::Active;

uint32_t atLeast(uint32_t configured, uint32_t minimum)
{
    return configured < minimum ? minimum : configured;
}

bool beforeDeadline(uint32_t nowMs, uint32_t deadlineMs)
{
    return deadlineMs != 0 && static_cast<int32_t>(deadlineMs - nowMs) > 0;
}
}

void liteTelemetryCadenceSetup()
{
    observed = ObservedState();
    eventGeneration = 1;
    inactivitySinceMs = millis();
    wakeUntilMs = 0;
    mode = Mode::Active;
}

void liteTelemetryCadenceUpdate()
{
    const uint32_t nowMs = millis();
    const bool statusFresh = telemetry.bms.statusLastUpdateMs != 0 &&
        static_cast<uint32_t>(nowMs - telemetry.bms.statusLastUpdateMs) <= SIGNAL_FRESH_MS;
    const bool powerFresh = telemetry.bms.packCurrentValid &&
        static_cast<uint32_t>(nowMs - telemetry.bms.packCurrentLastUpdateMs) <= SIGNAL_FRESH_MS;
    const bool charging = statusFresh && telemetryIsCharging();
    const bool plugged = statusFresh && telemetry.bms.plugged;
    const float powerW = powerFresh ? telemetry.bms.vehiclePowerW : 0.0f;
    const bool active = powerFresh && isfinite(powerW) && fabsf(powerW) >= ACTIVE_POWER_W;
    const bool powerPeak = active && fabsf(powerW) >= POWER_PEAK_W;
    const bool undervoltage = liteSupplyValid() && liteSupplyUndervoltage();

    if (!observed.initialized) {
        observed = {true, active, charging, plugged, undervoltage, powerPeak};
        inactivitySinceMs = active ? 0 : nowMs;
    } else {
        const bool activeChanged = active != observed.active;
        const bool chargeChanged = charging != observed.charging;
        const bool pluggedChanged = plugged != observed.plugged;
        const bool undervoltageChanged = undervoltage != observed.undervoltage;
        const bool peakStarted = powerPeak && !observed.powerPeak;
        if (activeChanged || chargeChanged || pluggedChanged ||
            undervoltageChanged || peakStarted) eventGeneration++;
        if (chargeChanged || pluggedChanged || undervoltageChanged || peakStarted)
            wakeUntilMs = nowMs + EVENT_WAKE_MS;
        if (activeChanged) inactivitySinceMs = active ? 0 : nowMs;
        observed = {true, active, charging, plugged, undervoltage, powerPeak};
    }

    if (active) mode = Mode::Active;
    else if (charging) mode = Mode::Charging;
    else if (beforeDeadline(nowMs, wakeUntilMs)) mode = Mode::Awake;
    else {
        if (inactivitySinceMs == 0) inactivitySinceMs = nowMs;
        const uint32_t inactiveMs = static_cast<uint32_t>(nowMs - inactivitySinceMs);
        if (inactiveMs < PARKED_FIVE_AFTER_MS) mode = Mode::Active;
        else if (inactiveMs < PARKED_TEN_AFTER_MS) mode = Mode::ParkedFive;
        else mode = Mode::ParkedTen;
    }
}

uint32_t liteTelemetryCadenceEventGeneration() { return eventGeneration; }

uint32_t liteTelemetryCadenceIntervalMs(uint32_t activeIntervalMs)
{
    switch (mode) {
        case Mode::Charging: return atLeast(activeIntervalMs, CHARGING_INTERVAL_MS);
        case Mode::ParkedFive: return atLeast(activeIntervalMs, PARKED_FIVE_INTERVAL_MS);
        case Mode::ParkedTen: return atLeast(activeIntervalMs, PARKED_TEN_INTERVAL_MS);
        default: return activeIntervalMs;
    }
}

const char *liteTelemetryCadenceMode()
{
    switch (mode) {
        case Mode::Active: return "active";
        case Mode::Awake: return "event-awake";
        case Mode::Charging: return "charging";
        case Mode::ParkedFive: return "parked-5min";
        case Mode::ParkedTen: return "parked-10min";
    }
    return "unknown";
}
