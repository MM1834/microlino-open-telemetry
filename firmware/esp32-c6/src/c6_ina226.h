#pragma once

#include <stdint.h>

// Zero means no valid vehicle-side voltage; never substitutes for BatMon.
uint16_t c6Ina226VehicleMillivolts();
uint32_t c6Ina226SampleAgeMs();
