#pragma once

#include <stdint.h>

void motGestureSetup();
enum class MotGestureEvent {
    None,
    TiltLeft,
    TiltRight,
    ServiceTiltLeft,
    ServiceTiltRight,
};
MotGestureEvent motGesturePoll(bool serviceHoldMode = false);
bool motGestureAvailable();

struct MotGravitySample {
    int16_t x;
    int16_t y;
    int16_t z;
    uint32_t sequence;
};

bool motGestureLatestGravity(MotGravitySample &sample);
