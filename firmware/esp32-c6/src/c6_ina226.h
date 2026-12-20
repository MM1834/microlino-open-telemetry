#pragma once

#include <stdint.h>

// Zero means no valid vehicle-side voltage; never substitutes for BatMon.
uint16_t c6Ina226VehicleMillivolts();
uint32_t c6Ina226SampleAgeMs();

constexpr uint16_t kObdStartLowMillivolts = 12500;
uint16_t c6Ina226StartMillivolts();
uint32_t c6Ina226PublishGeneration();
