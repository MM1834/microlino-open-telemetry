#include "c6_range_profile.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>

#include <MotAwsIot.h>

#include "telemetry/telemetry.h"

namespace {
constexpr char kNamespace[] = "mot-range";
constexpr uint32_t kMinValidEpoch = 1700000000UL;
constexpr uint32_t kMaximumProfileLifetimeSeconds = 31UL * 24UL * 60UL * 60UL;
constexpr unsigned int kMaximumPayloadBytes = 768;

Preferences preferences;
String expectedVehicleId;
String expectedTopic;
bool subscribed = false;
bool profileValid = false;
uint32_t revision = 0;
uint16_t kmPerSocMilli = 0;
uint8_t targetSocPercent = 0;
uint8_t confidencePercent = 0;
uint32_t calculatedAt = 0;
uint32_t expiresAt = 0;

void clearProfile(bool persist)
{
    profileValid = false;
    kmPerSocMilli = 0;
    targetSocPercent = 0;
    confidencePercent = 0;
    calculatedAt = 0;
    expiresAt = 0;
    if (persist) {
        preferences.clear();
        preferences.putString("vehicle", expectedVehicleId);
        preferences.putUInt("revision", revision);
        preferences.putBool("valid", false);
    }
}

void persistProfile()
{
    preferences.putString("vehicle", expectedVehicleId);
    preferences.putUInt("revision", revision);
    preferences.putUShort("kmSocM", kmPerSocMilli);
    preferences.putUChar("targetSoc", targetSocPercent);
    preferences.putUChar("confidence", confidencePercent);
    preferences.putUInt("calcAt", calculatedAt);
    preferences.putUInt("expiresAt", expiresAt);
    preferences.putBool("valid", profileValid);
}

bool timeAndProfileValid(uint32_t now)
{
    return profileValid && now >= kMinValidEpoch && calculatedAt <= now &&
        expiresAt > now && expiresAt - calculatedAt <= kMaximumProfileLifetimeSeconds;
}
}  // namespace

void c6RangeProfileSetup(const String &vehicleId, const String &topic)
{
    expectedVehicleId = vehicleId;
    expectedTopic = topic;
    preferences.begin(kNamespace, false);
    if (preferences.getString("vehicle", "") != expectedVehicleId) {
        revision = 0;
        clearProfile(false);
        return;
    }
    revision = preferences.getUInt("revision", 0);
    if (!preferences.getBool("valid", false)) {
        clearProfile(false);
        return;
    }
    kmPerSocMilli = preferences.getUShort("kmSocM", 0);
    targetSocPercent = preferences.getUChar("targetSoc", 0);
    confidencePercent = preferences.getUChar("confidence", 0);
    calculatedAt = preferences.getUInt("calcAt", 0);
    expiresAt = preferences.getUInt("expiresAt", 0);
    profileValid = revision > 0 && kmPerSocMilli >= 200 && kmPerSocMilli <= 5000 &&
        targetSocPercent <= 50 && confidencePercent <= 100 && expiresAt > calculatedAt;
    Serial.printf("Range profile: restored valid=%s revision=%lu target=%u\n",
                  profileValid ? "yes" : "no", static_cast<unsigned long>(revision),
                  targetSocPercent);
}

bool c6RangeProfileHandleAwsMessage(char *topic, uint8_t *payload, unsigned int length)
{
    if (!topic || expectedTopic != topic) return false;
    if (!payload || length == 0 || length > kMaximumPayloadBytes) {
        Serial.println("Range profile: rejected invalid payload length");
        return true;
    }
    JsonDocument document;
    if (deserializeJson(document, payload, length)) {
        Serial.println("Range profile: rejected invalid JSON");
        return true;
    }
    const uint8_t version = document["version"] | 0;
    const String vehicleId = document["vehicleId"] | "";
    const uint32_t incomingRevision = document["revision"] | 0UL;
    const bool valid = document["valid"] | false;
    if (version != 1 || vehicleId != expectedVehicleId || incomingRevision == 0) {
        Serial.println("Range profile: rejected identity or version");
        return true;
    }
    if (incomingRevision < revision) {
        Serial.println("Range profile: rejected stale revision");
        return true;
    }
    if (!valid) {
        revision = incomingRevision;
        clearProfile(true);
        Serial.printf("Range profile: cleared revision=%lu\n",
                      static_cast<unsigned long>(revision));
        return true;
    }
    const float kmPerSoc = document["effectiveKmPerSoc"] | NAN;
    const uint8_t incomingTarget = document["targetSocPercent"] | 255;
    const uint8_t incomingConfidence = document["confidencePercent"] | 255;
    const uint32_t incomingCalculatedAt = document["calculatedAt"] | 0UL;
    const uint32_t incomingExpiresAt = document["expiresAt"] | 0UL;
    const uint32_t now = static_cast<uint32_t>(time(nullptr));
    if (!isfinite(kmPerSoc) || kmPerSoc < 0.2F || kmPerSoc > 5.0F ||
        incomingTarget > 50 || incomingConfidence > 100 || now < kMinValidEpoch ||
        incomingCalculatedAt > now + 300UL || incomingExpiresAt <= now ||
        incomingExpiresAt <= incomingCalculatedAt ||
        incomingExpiresAt - incomingCalculatedAt > kMaximumProfileLifetimeSeconds) {
        Serial.println("Range profile: rejected bounds or validity window");
        return true;
    }
    revision = incomingRevision;
    kmPerSocMilli = static_cast<uint16_t>(lroundf(kmPerSoc * 1000.0F));
    targetSocPercent = incomingTarget;
    confidencePercent = incomingConfidence;
    calculatedAt = incomingCalculatedAt;
    expiresAt = incomingExpiresAt;
    profileValid = true;
    persistProfile();
    Serial.printf("Range profile: applied revision=%lu kmPerSoc=%.3f target=%u confidence=%u\n",
                  static_cast<unsigned long>(revision), kmPerSoc, targetSocPercent,
                  confidencePercent);
    return true;
}

void c6RangeProfileLoop(MotAwsIotClient &client, bool connected)
{
    if (!connected) {
        subscribed = false;
        return;
    }
    if (!subscribed) subscribed = client.subscribe("range/profile/v1", 1);
}

C6RangeEstimateSnapshot c6RangeProfileSnapshot()
{
    C6RangeEstimateSnapshot snapshot;
    const uint32_t now = static_cast<uint32_t>(time(nullptr));
    if (!timeAndProfileValid(now) || !telemetry.display.valid ||
        !isfinite(telemetry.display.soc) || telemetry.display.soc < 0.0F ||
        telemetry.display.soc > 100.0F) return snapshot;
    const float usableSoc = max(0.0F, telemetry.display.soc - targetSocPercent);
    snapshot.valid = true;
    snapshot.cloudProfile = true;
    snapshot.rangeToTargetKm = static_cast<uint16_t>(constrain(
        lroundf(usableSoc * kmPerSocMilli / 1000.0F), 0L, 65535L));
    snapshot.targetSocPercent = targetSocPercent;
    snapshot.confidencePercent = confidencePercent;
    snapshot.profileAgeSeconds = now - calculatedAt;
    return snapshot;
}
