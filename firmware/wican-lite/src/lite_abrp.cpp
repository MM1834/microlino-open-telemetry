#include "lite_abrp.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <time.h>
#include "telemetry/telemetry.h"
#include "lite_aws.h"
#include "lite_config.h"
#include "lite_network.h"
#include "lite_telemetry_cadence.h"
#include "lite_tls_gate.h"

namespace {
constexpr uint32_t INTERVAL_MS = 60000;
constexpr uint32_t MIN_FREE_HEAP = 70000;
constexpr uint32_t MIN_LARGEST_BLOCK = 45000;
uint32_t lastAttemptMs = 0;
uint32_t lastCadenceEventGeneration = 0;
volatile bool inFlight = false;
volatile int lastHttpCode = 0;
String lastMessage = "not attempted";
volatile bool hasSuccessfulSend = false;
volatile uint32_t lastSuccessMs = 0;
volatile uint32_t failureSequence = 0;
bool waitingForTlsHeap = false;
uint32_t tlsHeapWaitStartedMs = 0;
volatile float lastSentSoc = NAN;
volatile uint32_t lastSentUtc = 0;

struct Request {
    String body;
    String apiKey;
    String token;
};

String isoUtc(time_t value)
{
    struct tm utc {};
    gmtime_r(&value, &utc);
    char buffer[25] = {};
    strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return String(buffer);
}

String litePayload()
{
    const bool freshPower = telemetry.bms.packCurrentValid &&
        millis() - telemetry.bms.packCurrentLastUpdateMs <= 10000;
    const float soc = liteConfig.canProfile == LiteCanProfile::V2
        ? telemetry.bms.socPercent : telemetry.bms.socDisplay;
    const String timestamp = isoUtc(time(nullptr));
    String payload = "[{\"provider\":\"APP_OBD\"";
    payload += ",\"soc\":{\"time\":\"";
    payload += timestamp;
    payload += "\",\"frac\":";
    payload += String(soc / 100.0f, 4);
    payload += "}";
    if (freshPower) {
        payload += ",\"power\":{\"time\":\"";
        payload += timestamp;
        payload += "\",\"w\":";
        payload += String(telemetry.bms.vehiclePowerW, 0);
        payload += "}";
    }
    const char *chargingState = telemetryIsCharging()
        ? "CHARGING_UNKNOWN" : telemetry.bms.plugged ? "PLUGGED_IN" : "NOT_CHARGING";
    payload += ",\"chargingState\":{\"time\":\"";
    payload += timestamp;
    payload += "\",\"state\":\"";
    payload += chargingState;
    payload += "\"}}]";
    return payload;
}

void sendTask(void *parameter)
{
    Request *request = static_cast<Request *>(parameter);
    {
        // The task ends with vTaskDelete(), which does not unwind C++ stack
        // objects. Keep HTTPClient in an inner scope so its destructor releases
        // the dynamically created TLS transport before the task is deleted.
        HTTPClient http;
        http.setConnectTimeout(5000);
        http.setTimeout(7000);
        if (http.begin("https://api.iternio.com/2/app/tlm")) {
            http.addHeader("Content-Type", "application/json");
            http.addHeader("X-API-KEY", request->apiKey);
            http.addHeader("X-TLM-TOKEN", request->token);
            lastHttpCode = http.POST(request->body);
            lastMessage = lastHttpCode > 0 ? http.getString() : http.errorToString(lastHttpCode);
            http.end();
        } else {
            lastHttpCode = 0;
            lastMessage = "http.begin failed";
        }
    }
    if (lastHttpCode == 200) {
        hasSuccessfulSend = true;
        lastSuccessMs = millis();
    } else {
        failureSequence = failureSequence + 1;
    }
    delete request;
    inFlight = false;
    liteTlsRelease(LiteTlsOwner::Abrp);
    vTaskDelete(nullptr);
}

bool configured()
{
    return liteConfig.abrpEnabled && !liteConfig.abrpApiKey.isEmpty() &&
           !liteConfig.abrpUserToken.isEmpty();
}
}

void liteAbrpSetup() { Serial.println(configured() ? "MOT ABRP Lite: enabled" : "MOT ABRP Lite: disabled"); }

void liteAbrpLoop()
{
    const bool socValid = liteConfig.canProfile == LiteCanProfile::V2
        ? telemetry.bms.standardSocValid : telemetry.bms.pioneerSocValid;
    if (waitingForTlsHeap) {
        const bool heapReady = ESP.getFreeHeap() >= MIN_FREE_HEAP &&
            heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= MIN_LARGEST_BLOCK;
        if (!heapReady && millis() - tlsHeapWaitStartedMs < 3000) return;
        if (!heapReady) {
            waitingForTlsHeap = false;
            liteTlsRelease(LiteTlsOwner::Abrp);
            lastMessage = "deferred: insufficient TLS heap after AWS pause";
            return;
        }
        waitingForTlsHeap = false;
    } else {
        const uint32_t cadenceGeneration = liteTelemetryCadenceEventGeneration();
        const bool eventPending = cadenceGeneration != lastCadenceEventGeneration;
        const uint32_t intervalMs = liteTelemetryCadenceIntervalMs(INTERVAL_MS);
        if (!configured() || inFlight || !liteNetworkReady() ||
            !socValid || time(nullptr) < 1700000000 ||
            (!eventPending && millis() - lastAttemptMs < intervalMs)) return;
        lastCadenceEventGeneration = cadenceGeneration;
        lastAttemptMs = millis();
        if (!liteTlsTryAcquire(LiteTlsOwner::Abrp)) {
            lastMessage = "deferred: TLS gate busy";
            return;
        }
        liteAwsPauseForAbrp();
        waitingForTlsHeap = true;
        tlsHeapWaitStartedMs = millis();
        lastMessage = "preparing: AWS paused for ABRP TLS";
        return;
    }
    Request *request = new Request();
    if (request == nullptr) {
        liteTlsRelease(LiteTlsOwner::Abrp);
        lastMessage = "out of memory";
        failureSequence = failureSequence + 1;
        return;
    }
    request->body = litePayload();
    request->apiKey = liteConfig.abrpApiKey;
    request->token = liteConfig.abrpUserToken;
    lastSentSoc = liteConfig.canProfile == LiteCanProfile::V2
        ? telemetry.bms.socPercent : telemetry.bms.socDisplay;
    lastSentUtc = static_cast<uint32_t>(time(nullptr));
    inFlight = true;
    if (xTaskCreate(sendTask, "mot-lite-abrp", 7168, request, 1, nullptr) != pdPASS) {
        inFlight = false;
        delete request;
        liteTlsRelease(LiteTlsOwner::Abrp);
        lastMessage = "task allocation failed";
        failureSequence = failureSequence + 1;
    }
}

String liteAbrpStatus()
{
    return String(configured() ? "enabled" : "disabled") +
        " inFlight=" + (inFlight ? "yes" : "no") +
        " preparing=" + (waitingForTlsHeap ? "yes" : "no") +
        " http=" + String(lastHttpCode) +
        " lastSoc=" + (isnan(lastSentSoc) ? String("--") : String(lastSentSoc, 1)) +
        " lastUtc=" + String(lastSentUtc) +
        " cadence=" + liteTelemetryCadenceMode() +
        " intervalMs=" + String(liteTelemetryCadenceIntervalMs(INTERVAL_MS)) +
        " message=" + lastMessage;
}

bool liteAbrpHealthy()
{
    constexpr uint32_t HEALTH_MAX_AGE_MS = 150000;
    return configured() && hasSuccessfulSend && lastHttpCode == 200 &&
           millis() - lastSuccessMs <= HEALTH_MAX_AGE_MS;
}

uint32_t liteAbrpFailureSequence() { return failureSequence; }
