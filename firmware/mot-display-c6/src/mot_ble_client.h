#pragma once

#include <stdint.h>

uint16_t motBleClientVehicleMillivolts();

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
