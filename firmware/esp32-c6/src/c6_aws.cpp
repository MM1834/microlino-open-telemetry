#include "c6_aws.h"
#include "c6_ina226.h"

#include <ArduinoJson.h>
#include <math.h>
#include <time.h>

#include "c6_config.h"
#include "c6_display_ble.h"
#include "c6_charge_journal.h"
#include "c6_bm2_diag.h"
#include "c6_tpms.h"
#include "c6_gps.h"
#include "c6_journey_energy.h"
#include "c6_network.h"
#include "c6_offline_cache.h"
#include "c6_range_profile.h"
#include "c6_remote_ota.h"
#include "c6_telemetry_cadence.h"
#include "system/device_id.h"
#include "system/version.h"
#include "telemetry/telemetry.h"

#ifdef MOT_AWS_IOT
#include <MotAwsIot.h>

namespace {
MotAwsCredentials credentials;
MotAwsIotClient client;
uint32_t lastPublishMs = 0;
bool freshLivePublished = false;
#if defined(MOT_OBD_INA226) || (defined(MOT_INA226_TEST) && defined(MOT_INA226_AWS))
bool obdStartupPublished = false;
uint32_t lastObdPublishGeneration = 0;
#endif
bool successfulPublishSeen = false;
volatile bool endpointPrepared = false;
String preparedNetworkPath;
String activeAwsNetworkPath;
uint32_t lastSuccessfulPublishMs = 0;
uint32_t telemetrySequence = 0;
uint32_t lastCadenceEventGeneration = 0;
String lastPublishedIp;
uint32_t lastIpPublishAttemptMs = 0;
constexpr size_t TELEMETRY_ENVELOPE_MAX_BYTES = 4096;
constexpr uint32_t IP_PUBLISH_RETRY_MS = 5000;
constexpr uint32_t ALTITUDE_DISPLAY_MAX_AGE_MS = 3000;
constexpr float ALTITUDE_MIN_MOVING_SPEED_KMH = 1.0f;
constexpr uint32_t BOARD_NETWORK_CLOUD_INTERVAL_MS = 5UL * 60UL * 1000UL;
constexpr uint32_t VEHICLE_MODE_DISPLAY_FRESH_MS = 3000;
constexpr uint32_t VEHICLE_MODE_BMS_FRESH_MS = 10000;
constexpr uint32_t SOFTWARE_VERSION_PUBLISH_INTERVAL_MS = 24UL * 60UL * 60UL * 1000UL;
enum class BoardNetworkMode : uint8_t { Unknown, Off, Driving, Charging };
uint32_t lastBoardNetworkPublishMs = 0;
BoardNetworkMode lastBoardNetworkMode = BoardNetworkMode::Unknown;
bool boardNetworkPublished = false;
uint32_t lastSoftwareVersionPublishMs = 0;
String lastSoftwareVersionFingerprint;
uint32_t lastDisplayIdentityPublishMs = 0;
String lastDisplayIdentityFingerprint;
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
portMUX_TYPE statusSnapshotMux = portMUX_INITIALIZER_UNLOCKED;
char statusSnapshot[1024] = "starting";
volatile bool connectedSnapshot = false;
volatile bool recentlyHealthySnapshot = false;
volatile bool allowsAbrpSnapshot = false;
volatile bool readyForTlsPauseSnapshot = false;
#endif
constexpr uint32_t AWS_RECENTLY_HEALTHY_MS = 30000;
constexpr uint32_t AWS_TLS_PAUSE_STABLE_MS = 5000;
uint32_t connectedObservedSinceMs = 0;

String uint64Text(uint64_t value)
{
    char buffer[24];
    snprintf(buffer, sizeof(buffer), "%llu",
             static_cast<unsigned long long>(value));
    return String(buffer);
}

String networkPathIdentity()
{
    return c6NetworkProfileName() + "|" + c6NetworkIp() + "|" +
        c6NetworkBssid();
}

bool altitudePublishable()
{
    const bool displayFresh = telemetry.display.valid &&
        static_cast<uint32_t>(millis() - telemetry.display.lastUpdateMs) <=
            ALTITUDE_DISPLAY_MAX_AGE_MS;
    const bool moving = displayFresh && isfinite(telemetry.display.speedKmh) &&
        telemetry.display.speedKmh > ALTITUDE_MIN_MOVING_SPEED_KMH;
    return c6GpsAltitudePublishable(moving);
}

BoardNetworkMode boardNetworkMode()
{
    const uint32_t nowMs = millis();
    const bool bmsFresh = telemetry.bms.statusLastUpdateMs != 0 &&
        static_cast<uint32_t>(nowMs - telemetry.bms.statusLastUpdateMs) <=
            VEHICLE_MODE_BMS_FRESH_MS;
    const bool chargingFresh = telemetry.charging.valid &&
        static_cast<uint32_t>(nowMs - telemetry.charging.lastUpdateMs) <=
            VEHICLE_MODE_BMS_FRESH_MS;
    if ((bmsFresh || chargingFresh) && telemetryIsCharging())
        return BoardNetworkMode::Charging;
    const bool displayFresh = telemetry.display.valid &&
        static_cast<uint32_t>(nowMs - telemetry.display.lastUpdateMs) <=
            VEHICLE_MODE_DISPLAY_FRESH_MS;
    const bool moving = displayFresh && isfinite(telemetry.display.speedKmh) &&
        telemetry.display.speedKmh > 1.0F;
    const bool currentFresh = telemetry.bms.packCurrentValid &&
        static_cast<uint32_t>(nowMs - telemetry.bms.packCurrentLastUpdateMs) <=
            VEHICLE_MODE_BMS_FRESH_MS;
    if (moving || (currentFresh && telemetry.bms.isDischarging))
        return BoardNetworkMode::Driving;
    return (displayFresh || bmsFresh || chargingFresh || currentFresh)
        ? BoardNetworkMode::Off : BoardNetworkMode::Unknown;
}

bool boardNetworkCloudDue()
{
    const C6BoardNetworkDisplaySnapshot snapshot = c6Bm2DiagDisplaySnapshot();
    if (!snapshot.voltageValid || snapshot.sourceAgeSeconds > 300U) return false;
    return !boardNetworkPublished || boardNetworkMode() != lastBoardNetworkMode ||
        static_cast<uint32_t>(millis() - lastBoardNetworkPublishMs) >=
            BOARD_NETWORK_CLOUD_INTERVAL_MS;
}

String softwareVersionFingerprint()
{
    String value;
    if (telemetry.vehicleSoftware.vcuValid)
        value += "vcu=" + String(telemetry.vehicleSoftware.vcuMajor) + "." +
            String(telemetry.vehicleSoftware.vcuMinor) + "." + String(telemetry.vehicleSoftware.vcuBuild);
    if (telemetry.vehicleSoftware.ipcValid)
        value += "|ipc=" + String(telemetry.vehicleSoftware.ipcMajor) + "." +
            String(telemetry.vehicleSoftware.ipcMinor) + "." + String(telemetry.vehicleSoftware.ipcPatch);
    if (telemetry.vehicleSoftware.bduValid)
        value += "|bdu=" + String(telemetry.vehicleSoftware.bduMajor) + "." +
            String(telemetry.vehicleSoftware.bduMinor) + "." + String(telemetry.vehicleSoftware.bduPatch);
    return value;
}

void handleAwsMessage(char *topic, uint8_t *payload, unsigned int length)
{
    if (c6RangeProfileHandleAwsMessage(topic, payload, length)) return;
    if (c6RemoteOtaHandleAwsMessage(client, topic, payload, length)) return;
    c6OfflineCacheHandleAwsMessage(topic, payload, length);
    c6JourneyBackfillHandleAwsMessage(topic, payload, length);
    c6ChargeBackfillHandleAwsMessage(topic, payload, length);
}

MotAwsRuntime runtime()
{
    MotAwsRuntime value;
    value.deviceId = motDeviceId();
    value.deviceName = motHostname();
    value.board = MOT_BOARD;
    value.firmwareVersion = MOT_VERSION;
    value.can1Profile = decoderProfileKey(c6Config.can1Profile);
    value.can2Profile = decoderProfileKey(c6Config.can2Profile);
    value.networkMode = "WiFi STA";
    value.transport = "WiFi";
    value.ipAddress = c6NetworkIp();
    value.wifiRssi = c6NetworkRssi();
    value.uptimeSec = millis() / 1000;
    return value;
}

bool publishTelemetry()
{
    if (!client.connected()) return false;
    const C6DisplayIdentitySnapshot displayIdentity = c6DisplayBleIdentitySnapshot();
    const String currentDisplayIdentityFingerprint = displayIdentity.valid
        ? String(displayIdentity.target) + "|" + displayIdentity.firmwareVersion
        : String();
    const bool displayIdentityDue = displayIdentity.valid &&
        (lastDisplayIdentityPublishMs == 0 ||
         currentDisplayIdentityFingerprint != lastDisplayIdentityFingerprint ||
         static_cast<uint32_t>(millis() - lastDisplayIdentityPublishMs) >=
            SOFTWARE_VERSION_PUBLISH_INTERVAL_MS);
    if (displayIdentityDue &&
        client.publish("system/display_target", displayIdentity.target, true) &&
        client.publish("system/display_firmware_version",
                       displayIdentity.firmwareVersion, true)) {
        lastDisplayIdentityPublishMs = millis();
        lastDisplayIdentityFingerprint = currentDisplayIdentityFingerprint;
    }
    JsonDocument document;
    document["version"] = 1;
    document["vehicleId"] = credentials.vehicleId;
    document["deviceId"] = motDeviceId();
    document["sequence"] = ++telemetrySequence;
    document["sampledAt"] = static_cast<uint64_t>(time(nullptr)) * 1000ULL;
    JsonObject values = document["values"].to<JsonObject>();
#if defined(MOT_OBD_INA226) || (defined(MOT_INA226_TEST) && defined(MOT_INA226_AWS))
    const uint16_t startMv = obdStartupPublished ? 0 : c6Ina226StartMillivolts();
    if (startMv) {
        values["vehicle/board_voltage_start_v"] = startMv / 1000.0f;
        values["vehicle/board_voltage_start_low"] = startMv < kObdStartLowMillivolts;
    }
    const uint16_t vehicleMillivolts = c6Ina226VehicleMillivolts();
    values["vehicle/board_voltage_valid"] = vehicleMillivolts != 0;
    if (vehicleMillivolts)
        values["vehicle/board_voltage_v"] = vehicleMillivolts / 1000.0f;
#endif
    const String currentSoftwareFingerprint = softwareVersionFingerprint();
    const bool softwareVersionsIncluded = !currentSoftwareFingerprint.isEmpty() &&
        (lastSoftwareVersionPublishMs == 0 ||
         currentSoftwareFingerprint != lastSoftwareVersionFingerprint ||
         static_cast<uint32_t>(millis() - lastSoftwareVersionPublishMs) >=
            SOFTWARE_VERSION_PUBLISH_INTERVAL_MS);
    const C6TpmsSnapshot tyreSource = c6TpmsSnapshot();
    static constexpr const char *tyreTopics[] = {
        "vehicle/tyre_pressure_front_left", "vehicle/tyre_pressure_front_right",
        "vehicle/tyre_pressure_rear_left", "vehicle/tyre_pressure_rear_right",
    };
    static constexpr const char *tyreAgeTopics[] = {
        "vehicle/tyre_pressure_front_left_age_s", "vehicle/tyre_pressure_front_right_age_s",
        "vehicle/tyre_pressure_rear_left_age_s", "vehicle/tyre_pressure_rear_right_age_s",
    };
    static constexpr const char *tyreStaleTopics[] = {
        "vehicle/tyre_pressure_front_left_stale", "vehicle/tyre_pressure_front_right_stale",
        "vehicle/tyre_pressure_rear_left_stale", "vehicle/tyre_pressure_rear_right_stale",
    };
    static constexpr const char *tyreValidTopics[] = {
        "vehicle/tyre_pressure_front_left_valid", "vehicle/tyre_pressure_front_right_valid",
        "vehicle/tyre_pressure_rear_left_valid", "vehicle/tyre_pressure_rear_right_valid",
    };
    bool tyreValueIncluded = false;
    for (size_t index = 0; index < 4; ++index) {
        values[tyreValidTopics[index]] = tyreSource.wheels[index].valid;
        if (!tyreSource.wheels[index].valid) continue;
        values[tyreTopics[index]] = tyreSource.wheels[index].pressureKpa / 100.0F;
        values[tyreAgeTopics[index]] = tyreSource.wheels[index].sourceAgeSeconds;
        values[tyreStaleTopics[index]] = tyreSource.wheels[index].stale;
        tyreValueIncluded = true;
    }
    values["vehicle/tyre_pressure_alarm"] =
        tyreValueIncluded && tyreSource.lowPressureAlarm;
    const C6BoardNetworkDisplaySnapshot boardNetwork = c6Bm2DiagDisplaySnapshot();
    const BoardNetworkMode currentBoardNetworkMode = boardNetworkMode();
    const bool boardNetworkDue = !boardNetworkPublished ||
        currentBoardNetworkMode != lastBoardNetworkMode ||
        static_cast<uint32_t>(millis() - lastBoardNetworkPublishMs) >=
            BOARD_NETWORK_CLOUD_INTERVAL_MS;
    const bool boardNetworkIncluded = boardNetworkDue && boardNetwork.voltageValid &&
        boardNetwork.sourceAgeSeconds <= 3600U;
    values["system/supply_voltage_valid"] = boardNetwork.voltageValid;
    values["system/supply_temperature_valid"] = boardNetwork.temperatureValid;
    if (boardNetworkIncluded) {
        values["system/supply_voltage"] = boardNetwork.voltageCentiV / 100.0f;
        values["system/supply_voltage_source"] = "bm2_ble";
        values["system/supply_voltage_source_age_s"] = boardNetwork.sourceAgeSeconds;
        values["system/supply_voltage_stale"] = boardNetwork.voltageStale;
        values["system/supply_undervoltage"] =
            !boardNetwork.voltageStale && boardNetwork.lowAlarmQualified;
        values["system/supply_overvoltage"] =
            !boardNetwork.voltageStale && boardNetwork.highAlarmQualified;
    }
    if (boardNetworkDue && boardNetwork.temperatureValid &&
        boardNetwork.sourceAgeSeconds <= 3600U) {
        values["system/supply_temperature_c"] = boardNetwork.temperatureDeciC / 10.0f;
        values["system/supply_temperature_source"] = "bm6_ble";
        values["system/supply_temperature_source_age_s"] = boardNetwork.sourceAgeSeconds;
        values["system/supply_temperature_stale"] = boardNetwork.temperatureStale;
    }
    const bool freshBmsCurrent = telemetry.bms.packCurrentValid &&
        millis() - telemetry.bms.packCurrentLastUpdateMs <= 10000;
    const bool freshBmsStatus = telemetry.bms.statusLastUpdateMs != 0 &&
        telemetry.bms.packStatusValid &&
        millis() - telemetry.bms.statusLastUpdateMs <= 10000;
    if (telemetry.display.valid) {
        values["display/soc"] = roundf(telemetry.display.soc * 10.0f) / 10.0f;
        values["display/speed_kmh"] = roundf(telemetry.display.speedKmh * 10.0f) / 10.0f;
        values["display/odometer_km"] = roundf(telemetry.display.odometerKm * 10.0f) / 10.0f;
        values["display/estimated_range_km"] = telemetry.display.estimatedRangeKm;
    }
    values["access/central_lock_valid"] = telemetry.access.centralLockValid;
    if (telemetry.access.centralLockValid)
        values["access/central_locked"] = telemetry.access.centralLocked;
    if (telemetry.access.doorOpenValid)
        values["access/door_open"] = telemetry.access.doorOpen;
    const bool journeyIncluded = c6JourneyEnergyAddToEnvelope(values);
    if (telemetry.display.valid && isfinite(telemetry.display.tripKm))
        values["display/trip_km"] = roundf(telemetry.display.tripKm * 10.0f) / 10.0f;
    if (freshBmsCurrent && freshBmsStatus) {
        values["charging/is_charging"] = telemetryIsCharging();
        values["charging/plugged"] = telemetry.bms.plugged;
        values["charging/power_signed"] =
            static_cast<int>(lroundf(telemetry.bms.vehiclePowerW / 100.0f));
    } else if (telemetry.charging.valid) {
        values["charging/is_charging"] = telemetryIsCharging();
        values["charging/power_signed"] = telemetry.charging.powerSigned;
    }
    if (telemetry.bms.packStatusValid) {
        values["bms/pack_voltage"] = roundf(telemetry.bms.packVoltageMv) / 1000.0f;
        values["bms/status_byte"] = telemetry.bms.statusByte;
    }
    if (telemetry.bms.pioneerSocValid) {
        values["bms/soc_internal"] = roundf(telemetry.bms.socInternal * 10.0f) / 10.0f;
        values["bms/soc_display"] = roundf(telemetry.bms.socDisplay * 10.0f) / 10.0f;
    }
    if (telemetry.bms.standardSocValid)
        values["bms/standard_soc"] = roundf(telemetry.bms.socPercent * 100.0f) / 100.0f;
    if (telemetry.bms.sohValid)
        values["bms/soh_percent"] = roundf(telemetry.bms.sohPercent * 100.0f) / 100.0f;
    if (telemetry.bms.packCurrentValid) {
        values["bms/pack_current"] = roundf(telemetry.bms.packCurrentA * 10.0f) / 10.0f;
        values["bms/pack_power_w"] = lroundf(telemetry.bms.packPowerW);
        values["bms/vehicle_power_w"] = lroundf(telemetry.bms.vehiclePowerW);
        values["bms/is_regenerating"] = telemetry.bms.isRegenerating;
        values["bms/is_discharging"] = telemetry.bms.isDischarging;
    }
    if (telemetry.bms.cellVoltagesValid) {
        values["bms/cell_min_mv"] = telemetry.bms.minCellVoltageMv;
        values["bms/cell_max_mv"] = telemetry.bms.maxCellVoltageMv;
        values["bms/cell_delta_mv"] = telemetry.bms.cellVoltageDeltaMv;
    }
    if (softwareVersionsIncluded && telemetry.vehicleSoftware.vcuValid)
        values["vehicle/vcu_software_version"] = String(telemetry.vehicleSoftware.vcuMajor) + "." +
            String(telemetry.vehicleSoftware.vcuMinor) + "." + String(telemetry.vehicleSoftware.vcuBuild);
    if (softwareVersionsIncluded && telemetry.vehicleSoftware.ipcValid)
        values["vehicle/ipc_software_version"] = String(telemetry.vehicleSoftware.ipcMajor) + "." +
            String(telemetry.vehicleSoftware.ipcMinor) + "." + String(telemetry.vehicleSoftware.ipcPatch);
    if (softwareVersionsIncluded && telemetry.vehicleSoftware.bduValid)
        values["vehicle/bdu_software_version"] = String(telemetry.vehicleSoftware.bduMajor) + "." +
            String(telemetry.vehicleSoftware.bduMinor) + "." + String(telemetry.vehicleSoftware.bduPatch);
    if (c6GpsValid()) {
        values["location/latitude"] = round(c6GpsLatitude() * 1000000.0) / 1000000.0;
        values["location/longitude"] = round(c6GpsLongitude() * 1000000.0) / 1000000.0;
        values["location/speed_kmph"] = round(c6GpsSpeedKmph() * 100.0) / 100.0;
        if (altitudePublishable()) {
            values["location/altitude_m"] = round(c6GpsAltitudeMeters() * 10.0) / 10.0;
        }
        values["location/satellites"] = c6GpsSatellites();
    }
    String payload;
    payload.reserve(2048);
    serializeJson(document, payload);
    if (payload.length() > TELEMETRY_ENVELOPE_MAX_BYTES) return false;
    const bool published = client.publish("telemetry/state/v1", payload, true);
    if (published) {
        successfulPublishSeen = true;
#if defined(MOT_OBD_INA226) || (defined(MOT_INA226_TEST) && defined(MOT_INA226_AWS))
        if (startMv) obdStartupPublished = true;
#endif
        lastSuccessfulPublishMs = millis();
        if (journeyIncluded) c6JourneyEnergyEnvelopePublished();
        if (boardNetworkIncluded) {
            boardNetworkPublished = true;
            lastBoardNetworkPublishMs = millis();
            lastBoardNetworkMode = currentBoardNetworkMode;
        }
        if (softwareVersionsIncluded) {
            lastSoftwareVersionPublishMs = millis();
            lastSoftwareVersionFingerprint = currentSoftwareFingerprint;
        }
    }
    return published;
}

String buildAwsStatus()
{
    if (!c6Config.motCloudEnabled) return "disabled; credentials retained";
    const MotAwsStatus &status = client.status();
    return String(status.connected ? "connected" : "disconnected") +
           " credentials=" + (status.credentialsLoaded ? "yes" : "no") +
           " publishes=" + String(status.publishCount) +
           " payloadBytes=" + uint64Text(status.payloadBytes) +
           " mqttPublishBytes=" + uint64Text(status.mqttPublishBytes) +
           " cadence=" + c6TelemetryCadenceMode() +
           " intervalMs=" + String(c6TelemetryCadenceIntervalMs(c6Config.publishIntervalMs)) +
           " attempts=" + String(status.connectAttempts) +
           " connects=" + String(status.reconnectCount) +
           " disconnects=" + String(status.disconnectCount) +
           " failures=" + String(status.consecutiveConnectFailures) +
           " totalFailures=" + String(status.totalConnectFailures) +
           " lastConnectMs=" + String(status.lastConnectDurationMs) +
           " retryMs=" + String(status.reconnectDelayMs) +
           " endpointIp=" + (client.resolvedEndpointAddress().isEmpty()
               ? "unresolved" : client.resolvedEndpointAddress()) +
           " tlsCode=" + String(status.tlsErrorCode) +
           " tls=" + (status.tlsError.isEmpty() ? "none" : status.tlsError) +
           " message=" + status.message;
}

void refreshStatusSnapshot()
{
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    const String value = buildAwsStatus();
    const bool connected = client.connected();
    const bool recentlyHealthy = successfulPublishSeen &&
        millis() - lastSuccessfulPublishMs <= AWS_RECENTLY_HEALTHY_MS;
    const bool allowsAbrp = !c6Config.motCloudEnabled || !client.enabled() || connected;
    const bool readyForTlsPause = !c6Config.motCloudEnabled || !client.enabled() ||
        (connected && connectedObservedSinceMs != 0 &&
         millis() - connectedObservedSinceMs >= AWS_TLS_PAUSE_STABLE_MS &&
         recentlyHealthy);
    portENTER_CRITICAL(&statusSnapshotMux);
    strlcpy(statusSnapshot, value.c_str(), sizeof(statusSnapshot));
    connectedSnapshot = connected;
    recentlyHealthySnapshot = recentlyHealthy;
    allowsAbrpSnapshot = allowsAbrp;
    readyForTlsPauseSnapshot = readyForTlsPause;
    portEXIT_CRITICAL(&statusSnapshotMux);
#endif
}
}

void c6AwsVolumeCounters(
    uint32_t &publishCount, uint64_t &payloadBytes, uint64_t &mqttPublishBytes,
    uint32_t &connectAttempts, uint32_t &reconnects, uint32_t &disconnects)
{
    const MotAwsStatus &status = client.status();
    publishCount = status.publishCount;
    payloadBytes = status.payloadBytes;
    mqttPublishBytes = status.mqttPublishBytes;
    connectAttempts = status.connectAttempts;
    reconnects = status.reconnectCount;
    disconnects = status.disconnectCount;
}

void c6AwsSetup()
{
    if (!c6Config.motCloudEnabled) {
        Serial.println("AWS IoT: MOT Cloud disabled; credentials retained");
        refreshStatusSnapshot();
        return;
    }
    if (!motLoadAwsCredentials(credentials)) {
        Serial.println("AWS IoT: " + credentials.message);
        refreshStatusSnapshot();
        return;
    }
    client.begin(credentials);
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    // Keep the first connection's retained identity set compact as well. The
    // local display and remote-OTA status path must remain responsive even on
    // a marginal hotspot.
    client.setMinimalBirth(true);
#endif
    client.setMessageCallback(handleAwsMessage);
    c6RangeProfileSetup(credentials.vehicleId, client.topic("range/profile/v1"));
    c6RemoteOtaSetup(credentials.thingName);
    Serial.printf("AWS IoT: configured thing=%s vehicle=%s\n",
                  credentials.thingName.c_str(), credentials.vehicleId.c_str());
    refreshStatusSnapshot();
}

void c6AwsLoop()
{
    if (!c6Config.motCloudEnabled) {
        if (client.connected()) client.disconnect();
        refreshStatusSnapshot();
        return;
    }
    const bool networkReady = c6NetworkTransportReady() && endpointPrepared &&
        client.endpointResolutionReady();
    const String networkPath = networkReady ? networkPathIdentity() : String();
    if (networkReady && !networkPath.isEmpty() &&
        networkPath != activeAwsNetworkPath) {
        const String previousPath = activeAwsNetworkPath;
        client.resetNetworkSession();
        activeAwsNetworkPath = networkPath;
        connectedObservedSinceMs = 0;
        freshLivePublished = false;
        Serial.printf(
            "AWS IoT: network path changed %s -> %s; TLS and retry reset\n",
            previousPath.isEmpty() ? "none" : previousPath.c_str(),
            networkPath.c_str());
    }
    client.loop(runtime(), networkReady);
    const bool otaPriorityBefore = c6RemoteOtaPriorityPending();
    c6RemoteOtaLoop(client, client.connected());
    if (otaPriorityBefore || c6RemoteOtaPriorityPending()) {
        refreshStatusSnapshot();
        return;
    }
    if (client.connected()) {
        if (!connectedObservedSinceMs) connectedObservedSinceMs = millis();
        const String activeIp = c6NetworkIp();
        if (!activeIp.isEmpty() && activeIp != lastPublishedIp &&
            (!lastIpPublishAttemptMs ||
             millis() - lastIpPublishAttemptMs >= IP_PUBLISH_RETRY_MS)) {
            lastIpPublishAttemptMs = millis();
            if (client.publish("system/ip_address", activeIp, true)) {
                lastPublishedIp = activeIp;
                Serial.println("AWS IoT: retained IP updated to " + activeIp);
            }
        }
    } else {
        connectedObservedSinceMs = 0;
        freshLivePublished = false;
    }
    const uint32_t cadenceGeneration = c6TelemetryCadenceEventGeneration();
    const uint32_t intervalMs =
        c6TelemetryCadenceIntervalMs(c6Config.publishIntervalMs);
    const bool eventPending = cadenceGeneration != lastCadenceEventGeneration;
    const bool boardNetworkPending = boardNetworkCloudDue();
#if defined(MOT_OBD_INA226) || (defined(MOT_INA226_TEST) && defined(MOT_INA226_AWS))
    const uint32_t obdGeneration = c6Ina226PublishGeneration();
    const bool obdPending = obdGeneration != lastObdPublishGeneration;
#else
    constexpr bool obdPending = false;
#endif
    if (client.connected() &&
        (!freshLivePublished || eventPending || boardNetworkPending || obdPending ||
         millis() - lastPublishMs >= intervalMs)) {
        lastPublishMs = millis();
        const bool published = publishTelemetry();
        freshLivePublished = published || freshLivePublished;
        if (published) {
            lastCadenceEventGeneration = cadenceGeneration;
#if defined(MOT_OBD_INA226) || (defined(MOT_INA226_TEST) && defined(MOT_INA226_AWS))
            lastObdPublishGeneration = obdGeneration;
#endif
        }
    }
    c6OfflineCacheLoop(client, client.connected(), freshLivePublished);
    c6JourneyBackfillLoop(client, client.connected(), freshLivePublished);
    c6ChargeBackfillLoop(client, client.connected(), freshLivePublished);
    c6RangeProfileLoop(client, client.connected());
    refreshStatusSnapshot();
}

void c6AwsPrepareNetwork()
{
    if (!c6Config.motCloudEnabled || !c6NetworkTransportReady()) {
        endpointPrepared = false;
        preparedNetworkPath = "";
        client.clearEndpointResolution();
        return;
    }
    const String networkPath = networkPathIdentity();
    if (endpointPrepared && preparedNetworkPath == networkPath &&
        client.endpointResolutionReady()) return;
    if (preparedNetworkPath != networkPath ||
        !client.endpointResolutionReady()) {
        client.clearEndpointResolution();
    }
    endpointPrepared = false;
    if (client.resolveEndpointOnLoopTask()) {
        preparedNetworkPath = networkPath;
        endpointPrepared = true;
        Serial.printf("AWS IoT: endpoint resolved address=%s path=%s\n",
                      client.resolvedEndpointAddress().c_str(),
                      networkPath.c_str());
    }
}

void c6AwsDisconnect() { client.disconnect(); refreshStatusSnapshot(); }

String c6AwsStatus()
{
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    char value[sizeof(statusSnapshot)] = {};
    portENTER_CRITICAL(&statusSnapshotMux);
    strlcpy(value, statusSnapshot, sizeof(value));
    portEXIT_CRITICAL(&statusSnapshotMux);
    return String(value);
#else
    return buildAwsStatus();
#endif
}
bool c6AwsConnected()
{
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    return connectedSnapshot;
#else
    return client.connected();
#endif
}
bool c6AwsRecentlyHealthy()
{
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    return recentlyHealthySnapshot;
#else
    return successfulPublishSeen &&
        millis() - lastSuccessfulPublishMs <= AWS_RECENTLY_HEALTHY_MS;
#endif
}
bool c6AwsAllowsAbrp()
{
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    return allowsAbrpSnapshot;
#else
    return !c6Config.motCloudEnabled || !client.enabled() || client.connected();
#endif
}
bool c6AwsReadyForTlsPause()
{
#if defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)
    return readyForTlsPauseSnapshot;
#else
    if (!c6Config.motCloudEnabled || !client.enabled()) return true;
    return client.connected() && connectedObservedSinceMs != 0 &&
        millis() - connectedObservedSinceMs >= AWS_TLS_PAUSE_STABLE_MS &&
        successfulPublishSeen &&
        millis() - lastSuccessfulPublishMs <= AWS_RECENTLY_HEALTHY_MS;
#endif
}

#else
void c6AwsSetup() { Serial.println("AWS IoT: not included in this build"); }
void c6AwsLoop() {}
void c6AwsPrepareNetwork() {}
void c6AwsDisconnect() {}
String c6AwsStatus() { return "not included in this build"; }
bool c6AwsConnected() { return true; }
bool c6AwsRecentlyHealthy() { return true; }
bool c6AwsAllowsAbrp() { return true; }
bool c6AwsReadyForTlsPause() { return true; }
#endif
