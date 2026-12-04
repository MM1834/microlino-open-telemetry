#include "lite_aws.h"

#include <ArduinoJson.h>
#include <MotAwsIot.h>
#include <WiFi.h>
#include <math.h>
#include <time.h>
#include "telemetry/telemetry.h"
#include "system/device_id.h"
#include "lite_config.h"
#include "lite_network.h"
#include "lite_supply.h"
#include "lite_telemetry_cadence.h"
#include "lite_tls_gate.h"

namespace {
constexpr char VERSION[] = "MOT-LITE-WICAN-001-REV14";
MotAwsCredentials credentials;
MotAwsIotClient client;
uint32_t lastPublishMs = 0;
uint32_t telemetrySequence = 0;
uint32_t lastCadenceEventGeneration = 0;
bool freshLivePublished = false;

MotAwsRuntime runtime()
{
    MotAwsRuntime value;
    value.deviceId = motDeviceId();
    value.deviceName = motHostname();
    value.board = MOT_BOARD;
    value.firmwareVersion = VERSION;
    value.can1Profile = liteConfig.canProfile == LiteCanProfile::V2
        ? "standard_can_v2" : "standard_can_v1_pioneer";
    value.can2Profile = "disabled";
    value.networkMode = "WiFi STA";
    value.transport = "WiFi";
    value.ipAddress = WiFi.localIP().toString();
    value.wifiRssi = WiFi.RSSI();
    value.uptimeSec = millis() / 1000;
    return value;
}

bool publishDecoderTelemetry()
{
    JsonDocument document;
    document["version"] = 1;
    document["vehicleId"] = credentials.vehicleId;
    document["deviceId"] = motDeviceId();
    document["sequence"] = ++telemetrySequence;
    document["sampledAt"] = static_cast<uint64_t>(time(nullptr)) * 1000ULL;
    JsonObject values = document["values"].to<JsonObject>();
    if (liteConfig.canProfile == LiteCanProfile::V1 &&
        telemetry.vehicleSoftware.vcuValid) {
        values["vehicle/vcu_software_version"] =
            String(telemetry.vehicleSoftware.vcuMajor) + "." +
            String(telemetry.vehicleSoftware.vcuMinor) + "." +
            String(telemetry.vehicleSoftware.vcuBuild);
    }
    if (liteSupplyValid()) {
        values["system/supply_voltage"] =
            roundf(liteSupplyVoltage() * 100.0f) / 100.0f;
        values["system/supply_voltage_valid"] = true;
        values["system/supply_voltage_stale"] = false;
        values["system/supply_voltage_source"] = "adapter_adc";
        values["system/supply_voltage_source_age_s"] = 0;
        values["system/supply_undervoltage"] = liteSupplyUndervoltage();
    }
    if (liteConfig.canProfile == LiteCanProfile::V2 && telemetry.bms.standardSocValid)
        values["bms/standard_soc"] = roundf(telemetry.bms.socPercent * 100.0f) / 100.0f;
    else if (liteConfig.canProfile == LiteCanProfile::V1 && telemetry.bms.pioneerSocValid)
        values["bms/soc_display"] = roundf(telemetry.bms.socDisplay * 10.0f) / 10.0f;
    const bool freshStatus = telemetry.bms.statusLastUpdateMs != 0 &&
        millis() - telemetry.bms.statusLastUpdateMs <= 10000;
    const bool freshPack = telemetry.bms.packStatusValid &&
        telemetry.bms.packStatusLastUpdateMs != 0 &&
        millis() - telemetry.bms.packStatusLastUpdateMs <= 10000;
    const bool freshPower = telemetry.bms.packCurrentValid &&
        telemetry.bms.packCurrentLastUpdateMs != 0 &&
        millis() - telemetry.bms.packCurrentLastUpdateMs <= 10000;
    const bool freshCells = telemetry.bms.cellVoltagesValid &&
        telemetry.bms.cellVoltagesLastUpdateMs != 0 &&
        millis() - telemetry.bms.cellVoltagesLastUpdateMs <= 10000;
    if (freshPack) values["bms/pack_voltage"] = roundf(telemetry.bms.packVoltageMv) / 1000.0f;
    if (liteConfig.canProfile == LiteCanProfile::V1 && telemetry.bms.pioneerSocValid)
        values["bms/soc_internal"] = roundf(telemetry.bms.socInternal * 10.0f) / 10.0f;
    if (liteConfig.canProfile == LiteCanProfile::V2 && telemetry.bms.sohValid)
        values["bms/soh_percent"] = roundf(telemetry.bms.sohPercent * 100.0f) / 100.0f;
    if (freshStatus) values["charging/plugged"] = telemetry.bms.plugged;
    if (freshStatus) values["charging/is_charging"] = telemetryIsCharging();
    if (freshPower) {
        values["bms/pack_current"] = roundf(telemetry.bms.packCurrentA * 10.0f) / 10.0f;
        values["bms/pack_power_w"] = lroundf(telemetry.bms.packPowerW);
        values["bms/vehicle_power_w"] = lroundf(telemetry.bms.vehiclePowerW);
        values["bms/is_regenerating"] = telemetry.bms.isRegenerating;
        values["bms/is_discharging"] = telemetry.bms.isDischarging;
    }
    if (freshCells) {
        values["bms/cell_min_mv"] = telemetry.bms.minCellVoltageMv;
        values["bms/cell_max_mv"] = telemetry.bms.maxCellVoltageMv;
        values["bms/cell_delta_mv"] = telemetry.bms.cellVoltageDeltaMv;
    }
    if (values.size() == 0) return false;
    String payload;
    payload.reserve(1024);
    serializeJson(document, payload);
    return payload.length() <= 4096 && client.publish("telemetry/state/v1", payload, true);
}
}

void liteAwsSetup()
{
    if (!liteConfig.motCloudEnabled) {
        Serial.println("MOT Cloud: disabled; credentials retained");
        return;
    }
    if (!motLoadAwsCredentials(credentials)) {
        Serial.println("MOT Cloud: " + credentials.message);
        return;
    }
    client.setMinimalBirth(true);
    client.begin(credentials);
}

void liteAwsLoop()
{
    if (!liteConfig.motCloudEnabled) {
        if (client.connected()) client.disconnect();
        return;
    }
    if (!liteTlsTryAcquire(LiteTlsOwner::Aws)) return;
    client.loop(runtime(), liteNetworkReady());
    if (!client.connected()) freshLivePublished = false;
    const uint32_t cadenceGeneration = liteTelemetryCadenceEventGeneration();
    const uint32_t intervalMs =
        liteTelemetryCadenceIntervalMs(liteConfig.publishIntervalMs);
    const bool eventPending = cadenceGeneration != lastCadenceEventGeneration;
    if (client.connected() &&
        (!freshLivePublished || eventPending || millis() - lastPublishMs >= intervalMs)) {
        if (publishDecoderTelemetry()) {
            lastPublishMs = millis();
            lastCadenceEventGeneration = cadenceGeneration;
            freshLivePublished = true;
        }
    }
    liteTlsRelease(LiteTlsOwner::Aws);
}

String liteAwsStatus()
{
    if (!liteConfig.motCloudEnabled) return "disabled; credentials retained";
    const MotAwsStatus &status = client.status();
    return String(status.connected ? "connected" : "disconnected") +
        " credentials=" + (status.credentialsLoaded ? "yes" : "no") +
        " publishes=" + String(status.publishCount) +
        " format=telemetry-state-v1 cadence=" + liteTelemetryCadenceMode() +
        " intervalMs=" + String(liteTelemetryCadenceIntervalMs(liteConfig.publishIntervalMs)) +
        " tls=" + (status.tlsError.isEmpty() ? "none" : status.tlsError);
}

bool liteAwsConnected() { return client.connected(); }

void liteAwsPauseForAbrp()
{
    // Closing the persistent MQTT TLS transport releases its buffers so the
    // 4-MB ESP32-C3 can perform the independent ABRP HTTPS request. The normal
    // AWS loop reconnects automatically after ABRP releases the shared gate.
    if (client.connected()) client.disconnect();
}
