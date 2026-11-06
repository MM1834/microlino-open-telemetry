#pragma once

#include <Arduino.h>

namespace S3LongBoard {

constexpr uint16_t kWidth = 640;
constexpr uint16_t kHeight = 180;

bool begin();
void pushPixels(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                const uint16_t *pixels);
bool readTouch(uint16_t &x, uint16_t &y, bool &pressed);
void setLandscapeFlipped(bool flipped);
void setBacklight(uint8_t percent);

}  // namespace S3LongBoard
