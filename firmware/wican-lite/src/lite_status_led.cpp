#include "lite_status_led.h"

#include <Arduino.h>

#include "lite_abrp.h"
#include "lite_aws.h"
#include "lite_can.h"
#include "lite_config.h"
#include "lite_network.h"

namespace {
constexpr uint8_t BLUE_PIN = 7;
constexpr uint8_t GREEN_PIN = 8;
constexpr uint8_t YELLOW_PIN = 9;
constexpr bool BLUE_ACTIVE_HIGH = true;
constexpr bool GREEN_ACTIVE_HIGH = false;
constexpr bool YELLOW_ACTIVE_HIGH = false;

uint32_t observedAbrpFailureSequence = 0;
uint32_t abrpFailurePulseStartedMs = 0;

void setLed(uint8_t pin, bool activeHigh, bool on)
{
    digitalWrite(pin, on == activeHigh ? HIGH : LOW);
}
}

void liteStatusLedSetup()
{
    // GPIO8 and GPIO9 are ESP32-C3 strapping pins. Configure all three LEDs only
    // here, after the ROM/bootloader has completed sampling the straps.
    pinMode(BLUE_PIN, OUTPUT);
    pinMode(GREEN_PIN, OUTPUT);
    pinMode(YELLOW_PIN, OUTPUT);
    setLed(BLUE_PIN, BLUE_ACTIVE_HIGH, true);
    setLed(GREEN_PIN, GREEN_ACTIVE_HIGH, false);
    setLed(YELLOW_PIN, YELLOW_ACTIVE_HIGH, false);
    observedAbrpFailureSequence = liteAbrpFailureSequence();
}

void liteStatusLedLoop()
{
    const uint32_t now = millis();

    // Power/runtime: normally on, with a short off pulse every five seconds.
    setLed(BLUE_PIN, BLUE_ACTIVE_HIGH, now % 5000 >= 100);

    const bool online = liteNetworkReady();
    bool servicesHealthy = online;
    if (online && liteConfig.motCloudEnabled) servicesHealthy = liteAwsConnected();
    if (online && liteConfig.abrpEnabled) servicesHealthy &= liteAbrpHealthy();
    const bool greenOn = online && (servicesHealthy || (now / 500) % 2 == 0);
    setLed(GREEN_PIN, GREEN_ACTIVE_HIGH, greenOn);

    const uint32_t failureSequence = liteAbrpFailureSequence();
    if (failureSequence != observedAbrpFailureSequence) {
        observedAbrpFailureSequence = failureSequence;
        abrpFailurePulseStartedMs = now;
    }

    bool yellowOn = false;
    if (liteCanAlert()) {
        yellowOn = (now / 125) % 2 == 0;
    } else if (liteNetworkApActive()) {
        yellowOn = (now / 500) % 2 == 0;
    } else if (abrpFailurePulseStartedMs) {
        const uint32_t age = now - abrpFailurePulseStartedMs;
        yellowOn = age < 100 || (age >= 200 && age < 300);
        if (age >= 400) abrpFailurePulseStartedMs = 0;
    }
    setLed(YELLOW_PIN, YELLOW_ACTIVE_HIGH, yellowOn);
}
