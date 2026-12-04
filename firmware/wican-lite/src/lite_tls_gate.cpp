#include "lite_tls_gate.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace {
SemaphoreHandle_t mutex = nullptr;
LiteTlsOwner owner = LiteTlsOwner::None;
}

bool liteTlsTryAcquire(LiteTlsOwner requested)
{
    if (mutex == nullptr) mutex = xSemaphoreCreateMutex();
    if (mutex == nullptr || xSemaphoreTake(mutex, 0) != pdTRUE) return false;
    if (owner != LiteTlsOwner::None) {
        xSemaphoreGive(mutex);
        return false;
    }
    owner = requested;
    xSemaphoreGive(mutex);
    return true;
}

void liteTlsRelease(LiteTlsOwner releasing)
{
    if (mutex == nullptr || xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE) return;
    if (owner == releasing) owner = LiteTlsOwner::None;
    xSemaphoreGive(mutex);
}

LiteTlsOwner liteTlsOwner()
{
    if (mutex == nullptr || xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return LiteTlsOwner::None;
    const LiteTlsOwner value = owner;
    xSemaphoreGive(mutex);
    return value;
}

