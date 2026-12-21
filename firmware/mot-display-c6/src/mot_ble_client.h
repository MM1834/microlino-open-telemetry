#pragma once

#include <stdint.h>

uint16_t motBleClientVehicleMillivolts();
uint16_t motBleClientStartMillivolts(bool &low);
uint16_t motBleClientStartInfoMillivolts(bool &low, bool &stale);

#include <Arduino.h>

#include "display/mot_display_ble_protocol.h"

void motBleClientSetup();
// Resume a private-WiFi display OTA before panel/UI/BLE initialization.
// Returns false when no valid restart handoff is pending. A valid handoff is
// completed synchronously and restarts the ESP, so the true return is only a
// defensive fallback.
bool motBleClientResumePrivateWifiOtaIfPending();
void motBleClientSetIdentity(const char *target, const char *firmwareVersion);
void motBleClientLoop();
#ifdef MOT_DISPLAY_SD_EXPORT
enum class MotSdExportState { Idle, Writing, Saved, NoCard, NoArchive, Full, Failed };
void motBleClientStartSdExport();
void motBleClientSetAutoSdExport(bool enabled);
void motBleClientProbeSdAtStartup();
bool motBleClientSdExportFaultVisible();
MotSdExportState motBleClientSdExportState();
#endif
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
enum class MotEventMarkState {
    Idle, Pending, Accepted, NotArmed, Unavailable, TimedOut,
    SettingApplied, SettingFailed
};
void motBleClientMarkEvent();
void motBleClientSetRecorderEnabled(bool enabled);
bool motBleClientRecorderSetting(bool &enabled);
const char *motBleClientRecorderIntervalLabel();
void motBleClientCycleRecorderInterval();
void motBleClientCycleRecorderMode();
#ifdef MOT_DISPLAY_S3_185C
enum class MotRecorderLink { Disconnected, Unsupported, Available };
MotRecorderLink motBleClientRecorderLink();
#endif
MotEventMarkState motBleClientEventMarkState();
MotDisplayBle::EventRecorderPhase motBleClientRecorderPhase();
#endif
bool motBleClientLatest(MotDisplayBle::TelemetryV1 &packet, uint32_t &receivedAgeMs);
bool motBleClientLatestStatus(MotDisplayBle::StatusV1 &packet, uint32_t &receivedAgeMs);
bool motBleClientLatestExtended(MotDisplayBle::ExtendedTelemetryV1 &packet, uint32_t &receivedAgeMs);
bool motBleClientLatestDriving(MotDisplayBle::DrivingStatusV1 &packet, uint32_t &receivedAgeMs);
bool motBleClientLatestChargeSummary(MotDisplayBle::ChargeSummaryV1 &packet,
                                     uint32_t &receivedAgeMs);
bool motBleClientLatestJourneyAltitude(MotDisplayBle::JourneyAltitudeV1 &packet,
                                       uint32_t &receivedAgeMs);
bool motBleClientLatestLocation(MotDisplayBle::LocationV1 &packet,
                                uint32_t &receivedAgeMs);
bool motBleClientLatestVehicleBoardNetwork(MotDisplayBle::VehicleBoardNetworkV1 &packet,
                                           uint32_t &receivedAgeMs);
bool motBleClientLatestVehicleBoardTemperature(MotDisplayBle::VehicleBoardTemperatureV1 &packet,
                                               uint32_t &receivedAgeMs);
bool motBleClientLatestSoftwareVersions(MotDisplayBle::SoftwareVersionsV1 &packet,
                                       uint32_t &receivedAgeMs);
String motBleClientAdapterFirmwareVersion();
bool motBleClientLatestRangeEstimate(MotDisplayBle::RangeEstimateV1 &packet,
                                     uint32_t &receivedAgeMs);
bool motBleClientLatestPresentationConfig(MotDisplayBle::PresentationConfigV1 &packet,
                                          uint32_t &receivedAgeMs);
bool motBleClientWritePresentationConfig(uint8_t language, uint8_t unitSystem);
bool motBleClientOtaAvailable(const char *target, const char *currentVersion,
                              String *offeredVersion = nullptr);
bool motBleClientStartOta(const char *target, const char *currentVersion);
bool motBleClientOtaRunning();
uint8_t motBleClientOtaProgress();
const char *motBleClientOtaStatus();
const char *motBleClientStatus();
bool motBleClientIsBound();
void motBleClientForgetPairing();
