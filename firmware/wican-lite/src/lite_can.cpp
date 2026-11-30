#include "lite_can.h"

#include "driver/gpio.h"
#include "driver/twai.h"
#include "can/can_types.h"
#include "decoders/decoder_standard_can_v1_pioneer.h"
#include "decoders/decoder_standard_can_v2.h"
#include "telemetry/telemetry.h"
#include "lite_config.h"

namespace {
uint32_t frames = 0;
uint32_t errors = 0;
uint32_t formatRejected = 0;
uint32_t nonAllowlisted = 0;
bool started = false;
uint32_t errorWindowStartedMs = 0;
uint8_t recentErrors = 0;
bool monitorEnabled = false;
constexpr uint8_t V1_IDENTIFIER_COUNT = 4;
constexpr uint8_t V2_IDENTIFIER_OFFSET = V1_IDENTIFIER_COUNT;
constexpr uint8_t IDENTIFIER_COUNT = 9;
constexpr uint32_t IDENTIFIERS[IDENTIFIER_COUNT] = {
    0x18D, 0x48D, 0x4AD, 0x700, 0x1B0, 0x1B1, 0x2BA, 0x60D, 0x610
};
uint32_t lastMonitorMs[IDENTIFIER_COUNT] = {};
uint32_t identifierFrames[IDENTIFIER_COUNT] = {};
uint32_t identifierLastMs[IDENTIFIER_COUNT] = {};
uint8_t identifierLastData[IDENTIFIER_COUNT][8] = {};

bool allowedIdentifier(uint32_t id)
{
    if (liteConfig.canProfile == LiteCanProfile::V2)
        return id == 0x1B0 || id == 0x1B1 || id == 0x2BA ||
               id == 0x60D || id == 0x610;
    return id == 0x18D || id == 0x48D || id == 0x4AD || id == 0x700;
}

int monitorSlot(uint32_t id)
{
    for (uint8_t i = 0; i < IDENTIFIER_COUNT; ++i)
        if (IDENTIFIERS[i] == id) return i;
    return -1;
}

void printMonitoredFrame(const twai_message_t &message)
{
    const int slot = monitorSlot(message.identifier);
    if (!monitorEnabled || slot < 0 || millis() - lastMonitorMs[slot] < 1000) return;
    lastMonitorMs[slot] = millis();
    Serial.printf("CAN %03lX", static_cast<unsigned long>(message.identifier));
    for (uint8_t i = 0; i < 8; ++i) Serial.printf(" %02X", message.data[i]);
    if (message.identifier == 0x18D) {
        Serial.printf(" decoded=pack:%s,current:%s,status:0x%02X,soc:%u,plugged:%s,charging:%s",
                      telemetry.bms.packStatusValid ? "valid" : "rejected",
                      telemetry.bms.packCurrentValid ? "valid" : "rejected",
                      telemetry.bms.statusByte, message.data[7],
                      telemetry.bms.plugged ? "yes" : "no",
                      telemetryIsCharging() ? "yes" : "no");
    } else if (message.identifier == 0x48D) {
        Serial.printf(" decoded=soc-internal:%.0f,soc-display:%.0f",
                      telemetry.bms.socInternal, telemetry.bms.socDisplay);
    } else if (message.identifier == 0x4AD) {
        Serial.printf(" decoded=cells:%s,A:%u,B:%u,delta:%u",
                      telemetry.bms.cellVoltagesValid ? "valid" : "rejected",
                      telemetry.bms.cellVoltageAMv, telemetry.bms.cellVoltageBMv,
                      telemetry.bms.cellVoltageDeltaMv);
    } else if (message.identifier == 0x700) {
        Serial.printf(" decoded=vcu-software:%s:%u.%u.%u",
                      telemetry.vehicleSoftware.vcuValid ? "valid" : "unavailable",
                      telemetry.vehicleSoftware.vcuMajor,
                      telemetry.vehicleSoftware.vcuMinor,
                      telemetry.vehicleSoftware.vcuBuild);
    } else if (message.identifier == 0x1B0) {
        Serial.printf(" decoded=pack:%s,voltage_mv:%lu,cells:%s,min:%u,max:%u,delta:%u",
                      telemetry.bms.packStatusValid ? "valid" : "rejected",
                      static_cast<unsigned long>(telemetry.bms.packVoltageMv),
                      telemetry.bms.cellVoltagesValid ? "valid" : "rejected",
                      telemetry.bms.minCellVoltageMv, telemetry.bms.maxCellVoltageMv,
                      telemetry.bms.cellVoltageDeltaMv);
    } else if (message.identifier == 0x1B1) {
        Serial.printf(" decoded=soc:%s:%.2f,soh:%s:%.2f",
                      telemetry.bms.standardSocValid ? "valid" : "rejected",
                      telemetry.bms.socPercent,
                      telemetry.bms.sohValid ? "valid" : "rejected",
                      telemetry.bms.sohPercent);
    } else if (message.identifier == 0x2BA) {
        Serial.printf(" decoded=current:%s,raw:%d,A:%.1f,vehicle_w:%.0f",
                      telemetry.bms.packCurrentValid ? "valid" : "rejected",
                      telemetry.bms.packCurrentRaw, telemetry.bms.packCurrentA,
                      telemetry.bms.vehiclePowerW);
    } else if (message.identifier == 0x60D || message.identifier == 0x610) {
        Serial.printf(" decoded=status:0x%02X,plugged:%s,charging:%s",
                      telemetry.bms.statusByte,
                      telemetry.bms.plugged ? "yes" : "no",
                      telemetryIsCharging() ? "yes" : "no");
    }
    Serial.println();
}

void printIdentifierDiagnostic(uint8_t slot, uint32_t identifier)
{
    Serial.printf("CAN DIAG id=0x%03lX frames=%lu age_ms=",
                  static_cast<unsigned long>(identifier),
                  static_cast<unsigned long>(identifierFrames[slot]));
    if (identifierFrames[slot] == 0) Serial.print("never raw=--");
    else {
        Serial.printf("%lu raw=", static_cast<unsigned long>(millis() - identifierLastMs[slot]));
        for (uint8_t i = 0; i < 8; ++i) {
            if (i) Serial.print(':');
            Serial.printf("%02X", identifierLastData[slot][i]);
        }
    }
    Serial.println();
}
}

bool liteCanSetup()
{
    pinMode(MOT_WICAN_CAN_STANDBY_PIN, OUTPUT);
    digitalWrite(MOT_WICAN_CAN_STANDBY_PIN, LOW);

    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
        static_cast<gpio_num_t>(MOT_WICAN_CAN_TX_PIN),
        static_cast<gpio_num_t>(MOT_WICAN_CAN_RX_PIN),
        TWAI_MODE_LISTEN_ONLY);
    general.tx_queue_len = 0;
    general.rx_queue_len = 32;
    const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    if (twai_driver_install(&general, &timing, &filter) != ESP_OK) return false;
    if (twai_start() != ESP_OK) {
        twai_driver_uninstall();
        return false;
    }
    started = true;
    return true;
}

void liteCanLoop()
{
    twai_message_t message{};
    const esp_err_t result = twai_receive(&message, 0);
    if (result == ESP_ERR_TIMEOUT) return;
    if (result != ESP_OK) {
        errors++;
        const uint32_t now = millis();
        if (!errorWindowStartedMs || now - errorWindowStartedMs > 30000) {
            errorWindowStartedMs = now;
            recentErrors = 1;
        } else if (recentErrors < 255) {
            recentErrors++;
        }
        return;
    }
    frames++;
    if (message.extd || message.rtr || message.data_length_code != 8) {
        formatRejected++;
        return;
    }
    if (!allowedIdentifier(message.identifier)) {
        nonAllowlisted++;
        return;
    }

    const int slot = monitorSlot(message.identifier);
    identifierFrames[slot]++;
    identifierLastMs[slot] = millis();
    memcpy(identifierLastData[slot], message.data, 8);

    MotCanFrame frame{};
    frame.id = message.identifier;
    frame.dlc = message.data_length_code;
    frame.extended = false;
    frame.receivedMs = millis();
    memcpy(frame.data, message.data, 8);
    if (liteConfig.canProfile == LiteCanProfile::V2)
        decoderStandardCanV2HandleFrame(frame);
    else
        decoderStandardCanV1PioneerHandleFrame(frame);
    printMonitoredFrame(message);
}

void liteCanSetMonitor(bool enabled)
{
    monitorEnabled = enabled;
    for (uint8_t i = 0; i < IDENTIFIER_COUNT; ++i) lastMonitorMs[i] = 0;
}

bool liteCanMonitorEnabled() { return monitorEnabled; }

void liteCanPrintDiagnostics()
{
    Serial.printf("CAN DIAG mode=listen-only bitrate=500000 profile=%s rx_total=%lu driver_errors=%lu format_rejected=%lu non_allowlisted=%lu\n",
                  liteConfigCanProfileName(),
                  static_cast<unsigned long>(frames), static_cast<unsigned long>(errors),
                  static_cast<unsigned long>(formatRejected),
                  static_cast<unsigned long>(nonAllowlisted));
    if (liteConfig.canProfile == LiteCanProfile::V2) {
        for (uint8_t slot = V2_IDENTIFIER_OFFSET; slot < IDENTIFIER_COUNT; ++slot)
            printIdentifierDiagnostic(slot, IDENTIFIERS[slot]);
    } else {
        for (uint8_t slot = 0; slot < V1_IDENTIFIER_COUNT; ++slot)
            printIdentifierDiagnostic(slot, IDENTIFIERS[slot]);
    }
    if (liteConfig.canProfile == LiteCanProfile::V1) {
        Serial.printf("CAN DIAG 0x18D pack=%s voltage_mv=%lu current=%s current_raw=%d current_a=%.1f pack_w=%.0f vehicle_w=%.0f byte7_raw=%u status=0x%02X plugged=%s charging=%s reject_pack=%lu reject_current=%lu\n",
                      telemetry.bms.packStatusValid ? "valid" : "unavailable",
                      static_cast<unsigned long>(telemetry.bms.packVoltageMv),
                      telemetry.bms.packCurrentValid ? "valid" : "unavailable",
                      telemetry.bms.packCurrentRaw, telemetry.bms.packCurrentA,
                      telemetry.bms.packPowerW, telemetry.bms.vehiclePowerW,
                      identifierLastData[0][7], telemetry.bms.statusByte,
                      telemetry.bms.plugged ? "yes" : "no",
                      telemetryIsCharging() ? "yes" : "no",
                      static_cast<unsigned long>(telemetry.bms.rejectedPackSamples),
                      static_cast<unsigned long>(telemetry.bms.rejectedCurrentSamples));
        Serial.printf("CAN DIAG 0x48D soc=%s internal=%.0f display=%.0f\n",
                      telemetry.bms.pioneerSocValid ? "valid" : "unavailable",
                      telemetry.bms.socInternal, telemetry.bms.socDisplay);
        Serial.printf("CAN DIAG 0x4AD cells=%s A_mv=%u B_mv=%u min_mv=%u max_mv=%u delta_mv=%u rejected=%lu\n",
                      telemetry.bms.cellVoltagesValid ? "valid" : "unavailable",
                      telemetry.bms.cellVoltageAMv, telemetry.bms.cellVoltageBMv,
                      telemetry.bms.minCellVoltageMv, telemetry.bms.maxCellVoltageMv,
                      telemetry.bms.cellVoltageDeltaMv,
                      static_cast<unsigned long>(telemetry.bms.rejectedCellSamples));
        Serial.printf("CAN DIAG 0x700 vcu=%s:%u.%u.%u\n",
                      telemetry.vehicleSoftware.vcuValid ? "valid" : "unavailable",
                      telemetry.vehicleSoftware.vcuMajor,
                      telemetry.vehicleSoftware.vcuMinor,
                      telemetry.vehicleSoftware.vcuBuild);
    } else {
        Serial.printf("CAN DIAG V2 soc=%s:%.2f soh=%s:%.2f status=0x%02X plugged=%s charging=%s\n",
                      telemetry.bms.standardSocValid ? "valid" : "unavailable",
                      telemetry.bms.socPercent,
                      telemetry.bms.sohValid ? "valid" : "unavailable",
                      telemetry.bms.sohPercent, telemetry.bms.statusByte,
                      telemetry.bms.plugged ? "yes" : "no",
                      telemetryIsCharging() ? "yes" : "no");
    }
    Serial.printf("CAN DIAG cloud=%s,bms/pack_voltage,bms/pack_current,bms/pack_power_w,bms/vehicle_power_w,bms/soh_percent,bms/soc_internal,bms/cell_min_mv,bms/cell_max_mv,bms/cell_delta_mv,bms/is_regenerating,bms/is_discharging,charging/plugged,charging/is_charging%s local_only=cell_A,cell_B\n",
                  liteConfig.canProfile == LiteCanProfile::V2
                      ? "bms/standard_soc" : "bms/soc_display",
                  liteConfig.canProfile == LiteCanProfile::V1
                      ? ",vehicle/vcu_software_version" : "");
}

uint32_t liteCanFrames() { return frames; }
uint32_t liteCanErrors() { return errors; }
bool liteCanAlert()
{
    if (!started) return true;
    if (!errorWindowStartedMs || millis() - errorWindowStartedMs > 30000) return false;
    return recentErrors >= 3;
}
