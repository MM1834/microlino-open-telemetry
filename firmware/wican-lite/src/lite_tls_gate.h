#pragma once

#include <Arduino.h>

enum class LiteTlsOwner : uint8_t { None, Aws, Abrp };

bool liteTlsTryAcquire(LiteTlsOwner owner);
void liteTlsRelease(LiteTlsOwner owner);
LiteTlsOwner liteTlsOwner();

