#include "c6_display_ble.h"
#include "c6_ina226.h"

#ifdef MOT_DISPLAY_BLE

#include <BLEAdvertising.h>
#include <BLECharacteristic.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEService.h>
#include <BLESecurity.h>
#include <cmath>
#ifdef MOT_REMOTE_DISPLAY_OTA
#include <LittleFS.h>
#include <mbedtls/base64.h>
#endif

#include "display/mot_display_ble_protocol.h"
#include "c6_aws.h"
#include "c6_charge_journal.h"
#include "c6_display_wifi_ota.h"
#include "c6_bm2_diag.h"
#include "c6_config.h"
#include "c6_gps.h"
#include "c6_journey_energy.h"
#include "c6_network.h"
#include "c6_range_profile.h"
#include "c6_tpms.h"
#include "system/device_id.h"
#include "system/version.h"
#include "telemetry/telemetry.h"
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
#include "generated/mot_display_ota_bundle.h"
#endif

#if defined(MOT_DISPLAY_BLE_OTA_BUNDLE) || defined(MOT_REMOTE_DISPLAY_OTA)
#define MOT_DISPLAY_BLE_OTA_SERVER 1
#endif

namespace {
constexpr uint32_t kPublishIntervalMs = 200;
constexpr uint32_t kSubscriptionSettleMs = 1500;
constexpr uint32_t kPowerFreshMs = 2500;
constexpr uint32_t kDisplayFreshMs = 5000;
constexpr float kFlowThresholdW = 200.0F;

BLECharacteristic *telemetryCharacteristic = nullptr;
BLECharacteristic *statusCharacteristic = nullptr;
BLECharacteristic *capabilitiesCharacteristic = nullptr;
BLECharacteristic *extendedTelemetryCharacteristic = nullptr;
BLECharacteristic *drivingStatusCharacteristic = nullptr;
BLECharacteristic *presentationConfigCharacteristic = nullptr;
BLECharacteristic *chargeSummaryCharacteristic = nullptr;
BLECharacteristic *journeyAltitudeCharacteristic = nullptr;
BLECharacteristic *locationCharacteristic = nullptr;
BLECharacteristic *vehicleBoardNetworkCharacteristic = nullptr;
BLECharacteristic *vehicleBoardTemperatureCharacteristic = nullptr;
#if defined(MOT_OBD_INA226) || defined(MOT_INA226_TEST)
BLECharacteristic *vehicleIna226VoltageCharacteristic = nullptr;
#endif
BLECharacteristic *softwareVersionsCharacteristic = nullptr;
BLECharacteristic *rangeEstimateCharacteristic = nullptr;
BLECharacteristic *otaManifestCharacteristic = nullptr;
BLECharacteristic *otaControlCharacteristic = nullptr;
BLECharacteristic *otaDataCharacteristic = nullptr;
BLECharacteristic *otaDataV2Characteristic = nullptr;
BLECharacteristic *otaSignedManifestV2Characteristic = nullptr;
BLECharacteristic *otaPrivateWifiCharacteristic = nullptr;
BLECharacteristic *displayIdentityCharacteristic = nullptr;
bool clientConnected = false;
uint16_t sequence = 0;
uint32_t lastPublishMs = 0;
uint32_t notifications = 0;
uint32_t statusNotifications = 0;
uint32_t lastStatusPublishMs = 0;
volatile uint32_t notificationResumeMs = 0;
volatile uint32_t drivingNotificationResumeMs = 0;
uint16_t statusSequence = 0;
uint16_t extendedSequence = 0;
uint16_t drivingSequence = 0;
uint16_t journeyAltitudeSequence = 0;
uint16_t locationSequence = 0;
uint16_t vehicleBoardNetworkSequence = 0;
uint16_t vehicleBoardTemperatureSequence = 0;
uint16_t softwareVersionsSequence = 0;
uint16_t rangeEstimateSequence = 0;
MotDisplayBle::PresentationConfigV1 pendingPresentationConfig{};
volatile bool presentationConfigPending = false;
portMUX_TYPE displayIdentityMux = portMUX_INITIALIZER_UNLOCKED;
C6DisplayIdentitySnapshot displayIdentity;
bool displaySimulationEnabled = false;
uint16_t displaySimulationSpeedDeciKmh = 0;
uint32_t displaySimulationUntilMs = 0;
uint32_t displaySimulationStartedMs = 0;
enum class DisplaySimulationMode : uint8_t { Speed, Drive, DynamicDrive, Charge, Cycle };
DisplaySimulationMode displaySimulationMode = DisplaySimulationMode::Speed;

const char *displaySimulationModeName()
{
    switch (displaySimulationMode) {
    case DisplaySimulationMode::Drive: return "drive";
    case DisplaySimulationMode::DynamicDrive: return "dynamic-drive";
    case DisplaySimulationMode::Charge: return "charge";
    case DisplaySimulationMode::Cycle: return "cycle";
    default: return "speed";
    }
}

bool displaySimulationCharging(uint32_t nowMs)
{
    if (displaySimulationMode == DisplaySimulationMode::Charge) return true;
    if (displaySimulationMode != DisplaySimulationMode::Cycle) return false;
    return ((nowMs - displaySimulationStartedMs) / 45000U) % 2U == 1U;
}

bool displaySimulationActive(uint32_t nowMs)
{
    if (displaySimulationEnabled &&
        static_cast<int32_t>(nowMs - displaySimulationUntilMs) >= 0) {
        displaySimulationEnabled = false;
    }
    return displaySimulationEnabled;
}

class SubscriptionCallbacks final : public BLECharacteristicCallbacks {
#if defined(CONFIG_NIMBLE_ENABLED)
    void onSubscribe(BLECharacteristic *, ble_gap_conn_desc *, uint16_t subValue) override
    {
        if (subValue > 0) {
            // PRE39 uses the Bluedroid client.  Its registerForNotify() first
            // enables the CCCD and only then completes the local registration.
            // Starting the 5 Hz stream inside that narrow window can starve the
            // completion event.  Restart the quiet period for every required
            // subscription; the last one is the OTA manifest.
            notificationResumeMs = millis() + kSubscriptionSettleMs;
        }
    }
#endif
};

class DrivingSubscriptionCallbacks final : public BLECharacteristicCallbacks {
#if defined(CONFIG_NIMBLE_ENABLED)
    void onSubscribe(BLECharacteristic *, ble_gap_conn_desc *, uint16_t subValue) override
    {
        drivingNotificationResumeMs = (subValue & 1U)
            ? millis() + kSubscriptionSettleMs : 0;
    }
#endif
};

bool notificationsSettled(uint32_t nowMs)
{
    const uint32_t resumeMs = notificationResumeMs;
    return resumeMs != 0 && static_cast<int32_t>(nowMs - resumeMs) >= 0;
}

class DisplayIdentityCallbacks final : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *characteristic) override
    {
        const String value = characteristic->getValue();
        if (value.length() != sizeof(MotDisplayBle::DisplayIdentityV1)) return;
        MotDisplayBle::DisplayIdentityV1 packet{};
        memcpy(&packet, value.c_str(), sizeof(packet));
        if (!MotDisplayBle::valid(packet)) {
            Serial.println("Display BLE: invalid display identity rejected");
            return;
        }
        portENTER_CRITICAL(&displayIdentityMux);
        displayIdentity.valid = true;
        strlcpy(displayIdentity.target, packet.target, sizeof(displayIdentity.target));
        strlcpy(displayIdentity.firmwareVersion, packet.firmwareVersion,
                sizeof(displayIdentity.firmwareVersion));
        portEXIT_CRITICAL(&displayIdentityMux);
        Serial.printf("Display BLE: identity %s / %s\n",
                      packet.target, packet.firmwareVersion);
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
        // A valid identity after the display has left the private AP proves
        // that the peer rebooted and BLE is operational again. Defer WiFi/AP
        // teardown to the adapter main loop so the cloud worker can reconnect
        // and report the already verified target version.
        c6DisplayWifiOtaPeerReconnected();
#endif
    }
};

#ifdef MOT_DISPLAY_BLE_OTA_SERVER
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
extern const uint8_t motDisplayOtaImageStart[] asm(
    "_binary_data_mot_display_185c_ota_bin_start");
extern const uint8_t motDisplayOtaImageEnd[] asm(
    "_binary_data_mot_display_185c_ota_bin_end");
#endif

#ifdef MOT_REMOTE_DISPLAY_OTA
String remoteOtaPath;
String remoteOtaTarget;
String remoteOtaVersion;
uint32_t remoteOtaSize = 0;
File remoteOtaFile;
MotDisplayBle::DisplayOtaSignedManifestV2 remoteSignedManifest{};
#endif

bool otaOfferAvailable()
{
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
    return kBundledDisplayOtaSize > 0;
#else
    return remoteOtaSize > 0 && !remoteOtaPath.isEmpty();
#endif
}

uint32_t otaOfferSize()
{
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
    return kBundledDisplayOtaSize;
#else
    return remoteOtaSize;
#endif
}

const char *otaOfferTarget()
{
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
    return kBundledDisplayOtaTarget;
#else
    return remoteOtaTarget.c_str();
#endif
}

const char *otaOfferVersion()
{
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
    return kBundledDisplayOtaVersion;
#else
    return remoteOtaVersion.c_str();
#endif
}

bool readOtaOffer(uint32_t offset, uint8_t *destination, size_t length)
{
    if (!otaOfferAvailable() || !destination ||
        offset > otaOfferSize() || length > otaOfferSize() - offset)
        return false;
#ifdef MOT_DISPLAY_BLE_OTA_BUNDLE
    memcpy(destination, motDisplayOtaImageStart + offset, length);
    return true;
#else
    if (!remoteOtaFile || !remoteOtaFile.seek(offset, SeekSet)) return false;
    const size_t read = remoteOtaFile.read(destination, length);
    return read == length;
#endif
}

MotDisplayBle::DisplayOtaManifestV1 makeOtaManifest()
{
    MotDisplayBle::DisplayOtaManifestV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    if (!otaOfferAvailable()) {
        MotDisplayBle::seal(packet);
        return packet;
    }
    packet.flags = MotDisplayBle::kOtaManifestAvailable |
        MotDisplayBle::kOtaExplicitDisplayStartRequired;
    packet.targetHash = MotDisplayBle::displayTargetHash(otaOfferTarget());
    packet.firmwareVersionHash =
        MotDisplayBle::displayTargetHash(otaOfferVersion());
    packet.imageSize = otaOfferSize();
    packet.chunkSize = MotDisplayBle::kOtaChunkBytes;
    MotDisplayBle::seal(packet);
    return packet;
}

class OtaControlCallbacks final : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *characteristic) override
    {
        const String value = characteristic->getValue();
        if (value.length() != sizeof(MotDisplayBle::DisplayOtaControlV1)) {
            Serial.printf("Display OTA control: invalid bytes=%u expected=%u\n",
                          static_cast<unsigned>(value.length()),
                          static_cast<unsigned>(sizeof(MotDisplayBle::DisplayOtaControlV1)));
            return;
        }
        MotDisplayBle::DisplayOtaControlV1 request{};
        memcpy(&request, value.c_str(), sizeof(request));
        Serial.printf("Display OTA control: command=%u offset=%lu requested=%u valid=%s offer=%s size=%lu\n",
                      static_cast<unsigned>(request.command),
                      static_cast<unsigned long>(request.offset),
                      static_cast<unsigned>(request.requestedLength),
                      MotDisplayBle::valid(request) ? "yes" : "no",
                      otaOfferAvailable() ? "yes" : "no",
                      static_cast<unsigned long>(otaOfferSize()));
        if (!MotDisplayBle::valid(request) || request.requestedLength == 0 ||
            !otaOfferAvailable() || request.offset >= otaOfferSize()) {
            Serial.println("Display OTA control: rejected common validation");
            return;
        }
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
        if (request.command == MotDisplayBle::kOtaReadPrivateWifiGrant) {
            if (request.offset != 0 ||
                request.requestedLength != sizeof(MotDisplayBle::DisplayOtaPrivateWifiV1)) {
                Serial.println("Display WiFi OTA: rejected malformed grant request");
                return;
            }
            if (!c6DisplayWifiOtaActive() &&
                !c6DisplayWifiOtaRequest(remoteOtaPath.c_str(), remoteOtaSize)) {
                Serial.println("Display WiFi OTA: private session request failed");
                return;
            }
            if (!c6DisplayWifiOtaGrantReady()) return;
            otaDataV2Characteristic->setValue(
                static_cast<const uint8_t *>(c6DisplayWifiOtaGrantData()),
                c6DisplayWifiOtaGrantSize());
            Serial.printf("Display WiFi OTA: grant prepared bytes=%u image=%lu\n",
                          static_cast<unsigned>(c6DisplayWifiOtaGrantSize()),
                          static_cast<unsigned long>(remoteOtaSize));
            return;
        }
#endif
        const uint16_t length = static_cast<uint16_t>(min<size_t>(
            request.requestedLength, otaOfferSize() - request.offset));
        if (request.command == MotDisplayBle::kOtaReadChunkV2) {
            if (request.requestedLength > MotDisplayBle::kOtaV2ChunkBytes) return;
            MotDisplayBle::DisplayOtaChunkV2 chunk{};
            chunk.magic = MotDisplayBle::kMagic;
            chunk.version = MotDisplayBle::kProtocolVersion;
            chunk.offset = request.offset;
            chunk.length = length;
            if (!readOtaOffer(request.offset, chunk.data, length)) return;
            if (request.offset + length == otaOfferSize())
                chunk.flags |= MotDisplayBle::kOtaChunkLast;
            MotDisplayBle::seal(chunk);
            otaDataV2Characteristic->setValue(
                reinterpret_cast<uint8_t *>(&chunk), sizeof(chunk));
            return;
        }
        if (request.command != MotDisplayBle::kOtaReadChunk ||
            request.requestedLength > MotDisplayBle::kOtaChunkBytes) return;
        MotDisplayBle::DisplayOtaChunkV1 chunk{};
        chunk.magic = MotDisplayBle::kMagic;
        chunk.version = MotDisplayBle::kProtocolVersion;
        chunk.offset = request.offset;
        chunk.length = length;
        if (!readOtaOffer(request.offset, chunk.data, length)) return;
        if (request.offset + length == otaOfferSize())
            chunk.flags |= MotDisplayBle::kOtaChunkLast;
        MotDisplayBle::seal(chunk);
        otaDataCharacteristic->setValue(reinterpret_cast<uint8_t *>(&chunk), sizeof(chunk));
    }
};

#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
class OtaPrivateWifiCallbacks final : public BLECharacteristicCallbacks {
    void onRead(BLECharacteristic *characteristic) override
    {
        if (!otaOfferAvailable()) return;
        if (!c6DisplayWifiOtaActive()) {
            c6DisplayWifiOtaRequest(remoteOtaPath.c_str(), remoteOtaSize);
        }
        if (c6DisplayWifiOtaGrantReady()) {
            characteristic->setValue(
                static_cast<const uint8_t *>(c6DisplayWifiOtaGrantData()),
                c6DisplayWifiOtaGrantSize());
            Serial.printf("Display WiFi OTA: grant read bytes=%u image=%lu\n",
                          static_cast<unsigned>(c6DisplayWifiOtaGrantSize()),
                          static_cast<unsigned long>(remoteOtaSize));
        }
    }
};
#endif
#endif

MotDisplayBle::PresentationConfigV1 makePresentationConfig()
{
    MotDisplayBle::PresentationConfigV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.language = c6Config.displayLanguage;
    packet.unitSystem = c6Config.displayUnitSystem;
    packet.revision = c6Config.displayConfigRevision;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::ChargeSummaryV1 makeChargeSummary()
{
    MotDisplayBle::ChargeSummaryV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    const C6ChargeDisplaySnapshot charge = c6ChargeDisplaySnapshot();
    packet.sequence = charge.completedSequence;
    if (charge.completedValid) packet.flags |= MotDisplayBle::kChargeSummaryValid;
    if (charge.completedSocValid) {
        packet.flags |= MotDisplayBle::kChargeSummarySocValid;
        packet.startSocPercent = charge.completedStartSocPercent;
        packet.endSocPercent = charge.completedEndSocPercent;
    }
    if (charge.completedEnergyValid) {
        packet.flags |= MotDisplayBle::kChargeSummaryEnergyValid;
        packet.energyChargedWh = charge.completedEnergyChargedWh;
    }
    if (charge.completedDurationValid) {
        packet.flags |= MotDisplayBle::kChargeSummaryDurationValid;
        packet.durationMinutes = charge.completedDurationMinutes;
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::JourneyAltitudeV1 makeJourneyAltitude()
{
    MotDisplayBle::JourneyAltitudeV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++journeyAltitudeSequence;
    packet.sourceAgeMs = UINT16_MAX;
    const C6JourneyDisplaySnapshot journey = c6JourneyDisplaySnapshot();
    if (journey.active && journey.altitudeValid) {
        packet.flags |= MotDisplayBle::kJourneyAltitudeValid;
        packet.altitudeMeters = journey.altitudeMeters;
        packet.sourceAgeMs = static_cast<uint16_t>(min<uint32_t>(
            journey.altitudeAgeMs, UINT16_MAX));
        if (journey.elevationGainValid) {
            packet.flags |= MotDisplayBle::kJourneyElevationGainValid;
            packet.ascentMeters = journey.ascentMeters;
            packet.descentMeters = journey.descentMeters;
        }
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::LocationV1 makeLocation()
{
    MotDisplayBle::LocationV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++locationSequence;
    packet.sourceAgeMs = UINT16_MAX;
    if (c6GpsValid()) {
        packet.flags |= MotDisplayBle::kLocationFixValid;
        packet.latitudeMicrodegrees = static_cast<int32_t>(
            lround(c6GpsLatitude() * 1000000.0));
        packet.longitudeMicrodegrees = static_cast<int32_t>(
            lround(c6GpsLongitude() * 1000000.0));
        packet.sourceAgeMs = static_cast<uint16_t>(min<uint32_t>(
            c6GpsLocationAgeMs(), UINT16_MAX));
    }
    if (c6GpsAltitudeValid()) {
        packet.flags |= MotDisplayBle::kLocationAltitudeValid;
        packet.altitudeMeters = static_cast<int16_t>(constrain(
            lround(c6GpsAltitudeMeters()), static_cast<long>(INT16_MIN),
            static_cast<long>(INT16_MAX)));
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::VehicleBoardNetworkV1 makeVehicleBoardNetwork()
{
    MotDisplayBle::VehicleBoardNetworkV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++vehicleBoardNetworkSequence;
    packet.sourceAgeSeconds = UINT16_MAX;
    const C6TpmsSnapshot tyreSource = c6TpmsSnapshot();
    static constexpr uint16_t tyreFlags[] = {
        MotDisplayBle::kTyreFrontLeftValid, MotDisplayBle::kTyreFrontRightValid,
        MotDisplayBle::kTyreRearLeftValid, MotDisplayBle::kTyreRearRightValid,
    };
    static constexpr uint16_t tyreStaleFlags[] = {
        MotDisplayBle::kTyreFrontLeftStale, MotDisplayBle::kTyreFrontRightStale,
        MotDisplayBle::kTyreRearLeftStale, MotDisplayBle::kTyreRearRightStale,
    };
    for (size_t index = 0; index < 4; ++index) {
        if (!tyreSource.wheels[index].valid) continue;
        packet.flags |= tyreFlags[index];
        if (tyreSource.wheels[index].stale) packet.flags |= tyreStaleFlags[index];
        packet.tyrePressureKpa[index] = tyreSource.wheels[index].pressureKpa;
    }
    const C6BoardNetworkDisplaySnapshot source = c6Bm2DiagDisplaySnapshot();
    if (source.voltageValid) {
        packet.flags |= MotDisplayBle::kBoardVoltageValid;
        if (source.voltageStale) packet.flags |= MotDisplayBle::kBoardVoltageStale;
        packet.voltageCentiV = source.voltageCentiV;
        packet.sourceAgeSeconds = source.sourceAgeSeconds;
        if (!source.voltageStale && source.voltageCentiV < MotDisplayBle::kGelLowAlarmCentiV)
            packet.flags |= MotDisplayBle::kBoardVoltageLowAlarm;
        else if (!source.voltageStale && source.voltageCentiV < MotDisplayBle::kGelLowWarningCentiV)
            packet.flags |= MotDisplayBle::kBoardVoltageLowWarning;
        else if (!source.voltageStale && source.voltageCentiV > MotDisplayBle::kGelHighAlarmCentiV)
            packet.flags |= MotDisplayBle::kBoardVoltageHighAlarm;
        else if (!source.voltageStale && source.voltageCentiV > MotDisplayBle::kGelHighWarningCentiV)
            packet.flags |= MotDisplayBle::kBoardVoltageHighWarning;
    }
    if (source.boundsValid) {
        packet.flags |= MotDisplayBle::kBoardVoltageBoundsValid;
        packet.minimumCentiV = source.minimumCentiV;
        packet.maximumCentiV = source.maximumCentiV;
    }
    if (source.historyValid) {
        packet.flags |= MotDisplayBle::kBoardVoltageHistoryValid;
        packet.historyCount = min<uint8_t>(source.historyCount,
            MotDisplayBle::kBoardVoltageHistorySamples);
        packet.historyCadenceMinutes = source.historyCadenceMinutes;
        memcpy(packet.historyCentiV, source.historyCentiV,
               packet.historyCount * sizeof(packet.historyCentiV[0]));
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::VehicleBoardTemperatureV1 makeVehicleBoardTemperature()
{
    MotDisplayBle::VehicleBoardTemperatureV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++vehicleBoardTemperatureSequence;
    packet.sourceAgeSeconds = UINT16_MAX;
    const C6BoardNetworkDisplaySnapshot source = c6Bm2DiagDisplaySnapshot();
    if (source.temperatureValid) {
        packet.flags = MotDisplayBle::kBoardTemperatureValid |
            MotDisplayBle::kBoardTemperatureBm6;
        if (source.temperatureStale)
            packet.flags |= MotDisplayBle::kBoardTemperatureStale;
        packet.temperatureDeciC = source.temperatureDeciC;
        packet.sourceAgeSeconds = source.sourceAgeSeconds;
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::SoftwareVersionsV1 makeSoftwareVersions()
{
    MotDisplayBle::SoftwareVersionsV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++softwareVersionsSequence;
    if (telemetry.vehicleSoftware.vcuValid) {
        packet.flags |= MotDisplayBle::kVcuSoftwareVersionValid;
        packet.vcuMajor = telemetry.vehicleSoftware.vcuMajor;
        packet.vcuMinor = telemetry.vehicleSoftware.vcuMinor;
        packet.vcuBuild = telemetry.vehicleSoftware.vcuBuild;
    }
    if (telemetry.vehicleSoftware.ipcValid) {
        packet.flags |= MotDisplayBle::kIpcSoftwareVersionValid |
            MotDisplayBle::kIpcSoftwareVersionCandidate;
        packet.ipcMajor = telemetry.vehicleSoftware.ipcMajor;
        packet.ipcMinor = telemetry.vehicleSoftware.ipcMinor;
        packet.ipcPatch = telemetry.vehicleSoftware.ipcPatch;
    }
    if (telemetry.vehicleSoftware.bduValid) {
        packet.flags |= MotDisplayBle::kBduSoftwareVersionValid |
            MotDisplayBle::kBduSoftwareVersionCandidate;
        packet.bduMajor = telemetry.vehicleSoftware.bduMajor;
        packet.bduMinor = telemetry.vehicleSoftware.bduMinor;
        packet.bduPatch = telemetry.vehicleSoftware.bduPatch;
    }
    MotDisplayBle::seal(packet);
    return packet;
}

class PresentationConfigCallbacks final : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *characteristic) override
    {
        const String value = characteristic->getValue();
        if (value.length() != sizeof(MotDisplayBle::PresentationConfigV1)) return;
        MotDisplayBle::PresentationConfigV1 packet{};
        memcpy(&packet, value.c_str(), sizeof(packet));
        if (!MotDisplayBle::valid(packet)) {
            Serial.println("Display BLE: invalid presentation config rejected");
            return;
        }
        pendingPresentationConfig = packet;
        presentationConfigPending = true;
    }
};

class ServerCallbacks final : public BLEServerCallbacks {
    void onConnect(BLEServer *) override
    {
        clientConnected = true;
        notificationResumeMs = 0;
        drivingNotificationResumeMs = 0;
        Serial.println("Display BLE: client connected");
    }

    void onDisconnect(BLEServer *) override
    {
        clientConnected = false;
        notificationResumeMs = 0;
        drivingNotificationResumeMs = 0;
        BLEDevice::startAdvertising();
        Serial.println("Display BLE: client disconnected; advertising resumed");
    }
};

uint16_t boundedAge(uint32_t timestampMs, uint32_t nowMs)
{
    const uint32_t age = nowMs - timestampMs;
    return static_cast<uint16_t>(min<uint32_t>(age, UINT16_MAX));
}

MotDisplayBle::TelemetryV1 makePacket(uint32_t nowMs)
{
    MotDisplayBle::TelemetryV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++sequence;
    packet.targetSocPercent = 0;
    packet.rangeToTargetKm = -1;
    packet.sourceAgeMs = UINT16_MAX;

    if (displaySimulationActive(nowMs)) {
        const bool charging = displaySimulationCharging(nowMs);
        const uint32_t elapsedSeconds = (nowMs - displaySimulationStartedMs) / 1000U;
        packet.socPercent = charging
            ? static_cast<uint8_t>(min<uint32_t>(92U, 48U + (elapsedSeconds % 45U)))
            : 80;
        const bool dynamicRegen = displaySimulationMode == DisplaySimulationMode::DynamicDrive &&
            ((elapsedSeconds / 8U) % 3U == 2U);
        packet.powerDeciKw = charging ? 36 : dynamicRegen ? -42 :
            (displaySimulationMode == DisplaySimulationMode::Speed ? 1 :
             displaySimulationMode == DisplaySimulationMode::DynamicDrive
                 ? static_cast<int16_t>(55 + (elapsedSeconds % 8U) * 12U) : 84);
        packet.rangeToTargetKm = charging ? 68 : 112;
        packet.sourceAgeMs = 0;
        packet.flags = MotDisplayBle::kDataValid | MotDisplayBle::kSocValid |
            MotDisplayBle::kRangeValid |
            (charging ? MotDisplayBle::kCharging : dynamicRegen
                ? MotDisplayBle::kRegenerating : MotDisplayBle::kConsuming);
        MotDisplayBle::seal(packet);
        return packet;
    }

    const bool powerFresh = telemetry.bms.packCurrentValid &&
        nowMs - telemetry.bms.packCurrentLastUpdateMs <= kPowerFreshMs &&
        isfinite(telemetry.bms.vehiclePowerW);
    if (powerFresh) {
        const float boundedDeciKw = constrain(telemetry.bms.vehiclePowerW / 100.0F,
                                              -32768.0F, 32767.0F);
        packet.powerDeciKw = static_cast<int16_t>(lroundf(boundedDeciKw));
        packet.sourceAgeMs = boundedAge(telemetry.bms.packCurrentLastUpdateMs, nowMs);
        packet.flags |= MotDisplayBle::kDataValid;
        if (telemetryIsCharging()) packet.flags |= MotDisplayBle::kCharging;
        else if (telemetry.bms.vehiclePowerW < -kFlowThresholdW) packet.flags |= MotDisplayBle::kRegenerating;
        else if (telemetry.bms.vehiclePowerW > kFlowThresholdW) packet.flags |= MotDisplayBle::kConsuming;
    }

    const bool displayFresh = telemetry.display.valid &&
        nowMs - telemetry.display.lastUpdateMs <= kDisplayFreshMs;
    if (displayFresh && isfinite(telemetry.display.soc) &&
        telemetry.display.soc >= 0.0F && telemetry.display.soc <= 100.0F) {
        packet.socPercent = static_cast<uint8_t>(lroundf(telemetry.display.soc));
        packet.flags |= MotDisplayBle::kSocValid;
        if (telemetry.display.estimatedRangeKm >= 0 && telemetry.display.estimatedRangeKm <= INT16_MAX) {
            packet.rangeToTargetKm = static_cast<int16_t>(telemetry.display.estimatedRangeKm);
            packet.flags |= MotDisplayBle::kRangeValid;
        }
    } else if (telemetry.bms.packStatusValid &&
               nowMs - telemetry.bms.packStatusLastUpdateMs <= kDisplayFreshMs &&
               isfinite(telemetry.bms.socPercent) &&
               telemetry.bms.socPercent >= 0.0F && telemetry.bms.socPercent <= 100.0F) {
        packet.socPercent = static_cast<uint8_t>(lroundf(telemetry.bms.socPercent));
        packet.flags |= MotDisplayBle::kSocValid;
    } else if (telemetry.bms.pioneerSocValid &&
               nowMs - telemetry.bms.pioneerSocLastUpdateMs <= kDisplayFreshMs &&
               isfinite(telemetry.bms.socDisplay) &&
               telemetry.bms.socDisplay >= 0.0F && telemetry.bms.socDisplay <= 100.0F) {
        // Pioneer V1 carries the cockpit-correlated SOC in 0x48D byte 7.
        // Its generic 0x18D SOC byte is fixed at 100 on observed vehicles and
        // is deliberately rejected by the standard-CAN decoder.
        packet.socPercent = static_cast<uint8_t>(lroundf(telemetry.bms.socDisplay));
        packet.flags |= MotDisplayBle::kSocValid;
    }

    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::ExtendedTelemetryV1 makeExtendedPacket(uint32_t nowMs)
{
    MotDisplayBle::ExtendedTelemetryV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++extendedSequence;
    if (displaySimulationActive(nowMs)) {
        const bool charging = displaySimulationCharging(nowMs);
        const uint32_t elapsedSeconds = (nowMs - displaySimulationStartedMs) / 1000U;
        packet.flags = MotDisplayBle::kBatteryValuesValid | MotDisplayBle::kSohValid |
            MotDisplayBle::kCellDeltaValid | MotDisplayBle::kJourneyValid |
            MotDisplayBle::kJourneyConsumptionValid | MotDisplayBle::kRegenPeakValid;
        packet.sohHundredths = 9650;
        packet.packVoltageDeciV = charging ? 574 : 538;
        packet.packCurrentDeciA = charging ? 67 : 156;
        packet.cellDeltaMv = 9;
        packet.journeyDistanceDeciKm = static_cast<uint16_t>(86U + (elapsedSeconds % 80U));
        packet.journeyDurationMinutes = 18;
        packet.journeyConsumptionDeciKwhPer100Km = 91;
        packet.regenPeakDeciKw = 48;
        if (charging) {
            packet.flags |= MotDisplayBle::kChargeValid |
                MotDisplayBle::kChargeEnergyValid | MotDisplayBle::kChargeTargetValid |
                MotDisplayBle::kChargeRemainingValid;
            packet.chargePowerDeciKw = 36;
            packet.chargeEnergyWh = static_cast<uint16_t>(1800U + (elapsedSeconds % 45U) * 90U);
            packet.chargeTargetSocPercent = 90;
            packet.chargeRemainingMinutes = static_cast<uint16_t>(max<int32_t>(1, 42 - (elapsedSeconds % 42U)));
        }
        MotDisplayBle::seal(packet);
        return packet;
    }
    const bool packFresh = telemetry.bms.packStatusValid &&
        nowMs - telemetry.bms.packStatusLastUpdateMs <= kDisplayFreshMs;
    const bool currentFresh = telemetry.bms.packCurrentValid &&
        nowMs - telemetry.bms.packCurrentLastUpdateMs <= kPowerFreshMs;
    if (packFresh && currentFresh && isfinite(telemetry.bms.packCurrentA)) {
        packet.flags |= MotDisplayBle::kBatteryValuesValid;
        packet.packVoltageDeciV = static_cast<uint16_t>(constrain(
            lroundf(telemetry.bms.packVoltageMv / 100.0f), 0L, 65535L));
        packet.packCurrentDeciA = static_cast<int16_t>(constrain(
            lroundf(telemetry.bms.packCurrentA * 10.0f), -32768L, 32767L));
    }
    if (telemetry.bms.sohValid && packFresh && isfinite(telemetry.bms.sohPercent)) {
        packet.flags |= MotDisplayBle::kSohValid;
        packet.sohHundredths = static_cast<uint16_t>(constrain(
            lroundf(telemetry.bms.sohPercent * 100.0f), 0L, 10000L));
    }
    if (telemetry.bms.cellVoltagesValid &&
        nowMs - telemetry.bms.cellVoltagesLastUpdateMs <= kDisplayFreshMs) {
        packet.flags |= MotDisplayBle::kCellDeltaValid;
        packet.cellDeltaMv = telemetry.bms.cellVoltageDeltaMv;
    }
    const C6JourneyDisplaySnapshot journey = c6JourneyDisplaySnapshot();
    if (journey.active && journey.distanceValid) {
        packet.flags |= MotDisplayBle::kJourneyValid;
        packet.journeyDistanceDeciKm = static_cast<uint16_t>(constrain(
            lroundf(journey.distanceKm * 10.0f), 0L, 65535L));
        packet.journeyDurationMinutes = static_cast<uint16_t>(min<uint32_t>(
            journey.durationSeconds / 60U, UINT16_MAX));
        if (journey.consumptionValid) {
            packet.flags |= MotDisplayBle::kJourneyConsumptionValid;
            packet.journeyConsumptionDeciKwhPer100Km = static_cast<int16_t>(constrain(
                lroundf(journey.netKwhPer100Km * 10.0f), -32768L, 32767L));
        }
        if (journey.regenPeakW > 0) {
            packet.flags |= MotDisplayBle::kRegenPeakValid;
            packet.regenPeakDeciKw = static_cast<uint16_t>(journey.regenPeakW / 100U);
        }
    }
    const C6ChargeDisplaySnapshot charge = c6ChargeDisplaySnapshot();
    if (telemetryIsCharging() && currentFresh && isfinite(telemetry.bms.vehiclePowerW)) {
        packet.flags |= MotDisplayBle::kChargeValid;
        packet.chargePowerDeciKw = static_cast<uint16_t>(constrain(
            lroundf(fabsf(telemetry.bms.vehiclePowerW) / 100.0f), 0L, 65535L));
    }
    if (charge.active && charge.energyValid) {
        packet.flags |= MotDisplayBle::kChargeEnergyValid;
        packet.chargeEnergyWh = static_cast<uint16_t>(min<uint32_t>(charge.energyChargedWh, UINT16_MAX));
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::DrivingStatusV1 makeDrivingPacket(uint32_t nowMs)
{
    MotDisplayBle::DrivingStatusV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++drivingSequence;
    packet.sourceAgeMs = UINT16_MAX;
    if (displaySimulationActive(nowMs)) {
        packet.flags = MotDisplayBle::kDrivingSpeedValid;
        if (displaySimulationCharging(nowMs)) packet.speedDeciKmh = 0;
        else if (displaySimulationMode == DisplaySimulationMode::Speed)
            packet.speedDeciKmh = displaySimulationSpeedDeciKmh;
        else if (displaySimulationMode == DisplaySimulationMode::Cycle)
            packet.speedDeciKmh = static_cast<uint16_t>(300U +
                ((nowMs - displaySimulationStartedMs) / 500U) % 500U);
        else if (displaySimulationMode == DisplaySimulationMode::DynamicDrive)
            packet.speedDeciKmh = static_cast<uint16_t>(380U +
                ((nowMs - displaySimulationStartedMs) / 700U) % 340U);
        else packet.speedDeciKmh = 520;
        packet.sourceAgeMs = 0;
        MotDisplayBle::seal(packet);
        return packet;
    }
    const bool displayFresh = telemetry.display.valid &&
        nowMs - telemetry.display.lastUpdateMs <= kDisplayFreshMs;
    if (displayFresh && isfinite(telemetry.display.speedKmh) &&
        telemetry.display.speedKmh >= 0.0F && telemetry.display.speedKmh <= 250.0F) {
        packet.flags |= MotDisplayBle::kDrivingSpeedValid;
        packet.speedDeciKmh = static_cast<uint16_t>(lroundf(telemetry.display.speedKmh * 10.0F));
        packet.sourceAgeMs = boundedAge(telemetry.display.lastUpdateMs, nowMs);
    }
    const bool indicatorsFresh = telemetry.display.indicatorStateValid &&
        nowMs - telemetry.display.indicatorLastUpdateMs <= kDisplayFreshMs;
    if (indicatorsFresh) {
        packet.flags |= MotDisplayBle::kIndicatorStateValid;
        if (telemetry.display.leftIndicatorActive)
            packet.flags |= MotDisplayBle::kLeftIndicatorActive;
        if (telemetry.display.rightIndicatorActive)
            packet.flags |= MotDisplayBle::kRightIndicatorActive;
        packet.sourceAgeMs = min<uint16_t>(
            packet.sourceAgeMs, boundedAge(telemetry.display.indicatorLastUpdateMs, nowMs));
    }
    const bool safetyFresh = telemetry.display.safetyStateValid &&
        nowMs - telemetry.display.safetyLastUpdateMs <= kDisplayFreshMs;
    if (safetyFresh) {
        packet.flags |= MotDisplayBle::kSafetyStateValid;
        if (telemetry.display.parkingBrakeActive)
            packet.flags |= MotDisplayBle::kParkingBrakeActive;
        if (telemetry.display.warning90Code != 0U) {
            packet.flags |= MotDisplayBle::kWarning90Active;
            packet.warning90Code = telemetry.display.warning90Code;
        }
        if (telemetry.display.warningHblAhActive)
            packet.flags |= MotDisplayBle::kWarningHblAhActive;
        if (telemetry.display.drivetrainWarningYellow)
            packet.flags |= MotDisplayBle::kDrivetrainWarningYellow;
        packet.sourceAgeMs = min<uint16_t>(
            packet.sourceAgeMs, boundedAge(telemetry.display.safetyLastUpdateMs, nowMs));
    }
    const bool candidatesFresh = telemetry.display.candidateStateLastUpdateMs != 0U &&
        nowMs - telemetry.display.candidateStateLastUpdateMs <= kDisplayFreshMs;
    if (candidatesFresh) {
        packet.flags |= MotDisplayBle::kCandidateStatesValid;
        if (telemetry.display.gearStateValid && telemetry.display.gearState <= 2U) {
            const uint16_t gear = static_cast<uint16_t>(telemetry.display.gearState);
            packet.flags |= gear << MotDisplayBle::kGearStateShift;
        } else {
            packet.flags |= static_cast<uint16_t>(MotDisplayBle::kGearUnknown)
                << MotDisplayBle::kGearStateShift;
        }
        if (telemetry.display.lightStateValid) {
            const uint16_t light =
                (telemetry.display.positionLightActive ? 1U : 0U) |
                (telemetry.display.lowBeamActive ? 2U : 0U);
            packet.flags |= light << MotDisplayBle::kLightStateShift;
        }
        if (telemetry.display.driveModeStateValid) {
            const uint16_t mode =
                (telemetry.display.ecoModeActive ? 1U : 0U) |
                (telemetry.display.sportModeActive ? 2U : 0U);
            packet.flags |= mode << MotDisplayBle::kDriveModeShift;
        }
        packet.sourceAgeMs = min<uint16_t>(
            packet.sourceAgeMs,
            boundedAge(telemetry.display.candidateStateLastUpdateMs, nowMs));
    }
    MotDisplayBle::seal(packet);
    return packet;
}

void copyBounded(char *destination, size_t capacity, const String &source)
{
    if (!destination || !capacity) return;
    strlcpy(destination, source.c_str(), capacity);
}

MotDisplayBle::StatusV1 makeStatusPacket()
{
    MotDisplayBle::StatusV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++statusSequence;
    packet.wifiRssi = static_cast<int8_t>(constrain(c6NetworkRssi(), -127, 0));
    if (c6NetworkHomeConfigured()) packet.flags |= MotDisplayBle::kWifi1Configured;
    if (c6NetworkMobileConfigured()) packet.flags |= MotDisplayBle::kWifi2Configured;
    if (c6NetworkOnline()) packet.flags |= MotDisplayBle::kNetworkOnline;
    const String activeProfile = c6NetworkProfileName();
    if (activeProfile == "home") packet.flags |= MotDisplayBle::kWifi1Active;
    if (activeProfile == "mobile") packet.flags |= MotDisplayBle::kWifi2Active;
    if (c6Config.motCloudEnabled) packet.flags |= MotDisplayBle::kAwsEnabled;
    if (c6AwsConnected()) packet.flags |= MotDisplayBle::kAwsConnected;
    if (c6NetworkApActive()) packet.flags2 |= MotDisplayBle::kAccessPointActive;
    if (c6AwsRecentlyHealthy()) packet.flags2 |= MotDisplayBle::kAwsRecentlyHealthy;
    if (c6AwsStatus().indexOf("credentials=yes") >= 0) {
        packet.flags |= MotDisplayBle::kAwsCredentialsReady;
    }
    copyBounded(packet.wifi1Name, sizeof(packet.wifi1Name), c6Config.wifiSsid);
    copyBounded(packet.wifi2Name, sizeof(packet.wifi2Name), c6Config.wifi2Ssid);
    const String activeIp = c6NetworkOnline() ? c6NetworkIp() :
        c6NetworkApActive() ? c6NetworkApIp() : String();
    copyBounded(packet.ipAddress, sizeof(packet.ipAddress), activeIp);
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::RangeEstimateV1 makeRangeEstimate()
{
    MotDisplayBle::RangeEstimateV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++rangeEstimateSequence;
    const C6RangeEstimateSnapshot snapshot = c6RangeProfileSnapshot();
    if (snapshot.valid) {
        packet.flags |= MotDisplayBle::kRangeEstimateValid;
        if (snapshot.cloudProfile)
            packet.flags |= MotDisplayBle::kRangeEstimateCloudProfile;
        packet.rangeToTargetKm = snapshot.rangeToTargetKm;
        packet.targetSocPercent = snapshot.targetSocPercent;
        packet.confidencePercent = snapshot.confidencePercent;
        packet.profileAgeSeconds = snapshot.profileAgeSeconds;
    }
    MotDisplayBle::seal(packet);
    return packet;
}
}  // namespace

void c6DisplayBleSetup()
{
    // Setup is also used after a bounded shared BLE-stack recovery. Do not
    // retain a connection flag belonging to the deleted server instance.
    clientConnected = false;
    notificationResumeMs = 0;
    drivingNotificationResumeMs = 0;
    String name = "MOT-" + motDeviceId();
    if (name.length() > 24) name = name.substring(0, 24);
    BLEDevice::init(name.c_str());
    BLEDevice::setMTU(517);
    BLESecurity *security = new BLESecurity();
    security->setCapability(ESP_IO_CAP_NONE);
    security->setAuthenticationMode(true, false, true);
    BLEServer *server = BLEDevice::createServer();
    server->setCallbacks(new ServerCallbacks());
    // The additive characteristics and their CCCDs exceed the Arduino BLE
    // default service allocation. Keep explicit headroom so every display can
    // discover the complete encrypted GATT service.
    BLEService *service = server->createService(
        BLEUUID(String(MotDisplayBle::kServiceUuid)), 80);
    telemetryCharacteristic = service->createCharacteristic(
        MotDisplayBle::kTelemetryUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    statusCharacteristic = service->createCharacteristic(
        MotDisplayBle::kStatusUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    capabilitiesCharacteristic = service->createCharacteristic(
        MotDisplayBle::kCapabilitiesUuid, BLECharacteristic::PROPERTY_READ);
    extendedTelemetryCharacteristic = service->createCharacteristic(
        MotDisplayBle::kExtendedTelemetryUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    drivingStatusCharacteristic = service->createCharacteristic(
        MotDisplayBle::kDrivingStatusUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    presentationConfigCharacteristic = service->createCharacteristic(
        MotDisplayBle::kPresentationConfigUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE |
            BLECharacteristic::PROPERTY_NOTIFY);
    chargeSummaryCharacteristic = service->createCharacteristic(
        MotDisplayBle::kChargeSummaryUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    journeyAltitudeCharacteristic = service->createCharacteristic(
        MotDisplayBle::kJourneyAltitudeUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    locationCharacteristic = service->createCharacteristic(
        MotDisplayBle::kLocationUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    vehicleBoardNetworkCharacteristic = service->createCharacteristic(
        MotDisplayBle::kVehicleBoardNetworkUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    vehicleBoardTemperatureCharacteristic = service->createCharacteristic(
        MotDisplayBle::kVehicleBoardTemperatureUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    softwareVersionsCharacteristic = service->createCharacteristic(
        MotDisplayBle::kSoftwareVersionsUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    auto *adapterVersionCharacteristic = service->createCharacteristic(
        MotDisplayBle::kAdapterFirmwareVersionUuid, BLECharacteristic::PROPERTY_READ);
    adapterVersionCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    static_assert(sizeof(MOT_VERSION) <= MotDisplayBle::kAdapterFirmwareVersionBytes,
                  "Adapter firmware identifier exceeds the display BLE limit");
    adapterVersionCharacteristic->setValue(MOT_VERSION);
    rangeEstimateCharacteristic = service->createCharacteristic(
        MotDisplayBle::kRangeEstimateUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    displayIdentityCharacteristic = service->createCharacteristic(
        MotDisplayBle::kDisplayIdentityUuid, BLECharacteristic::PROPERTY_WRITE);
#ifdef MOT_DISPLAY_BLE_OTA_SERVER
    otaManifestCharacteristic = service->createCharacteristic(
        MotDisplayBle::kOtaManifestUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    otaControlCharacteristic = service->createCharacteristic(
        MotDisplayBle::kOtaControlUuid, BLECharacteristic::PROPERTY_WRITE);
    otaDataCharacteristic = service->createCharacteristic(
        MotDisplayBle::kOtaDataUuid, BLECharacteristic::PROPERTY_READ);
    otaDataV2Characteristic = service->createCharacteristic(
        MotDisplayBle::kOtaDataV2Uuid, BLECharacteristic::PROPERTY_READ);
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
    otaPrivateWifiCharacteristic = service->createCharacteristic(
        MotDisplayBle::kOtaPrivateWifiV1Uuid, BLECharacteristic::PROPERTY_READ);
#endif
#ifdef MOT_REMOTE_DISPLAY_OTA
    otaSignedManifestV2Characteristic = service->createCharacteristic(
        MotDisplayBle::kOtaSignedManifestV2Uuid,
        BLECharacteristic::PROPERTY_READ);
#endif
#endif
    telemetryCharacteristic->setCallbacks(new SubscriptionCallbacks());
    drivingStatusCharacteristic->setCallbacks(new DrivingSubscriptionCallbacks());
    statusCharacteristic->setCallbacks(new SubscriptionCallbacks());
#ifdef MOT_DISPLAY_BLE_OTA_SERVER
    otaManifestCharacteristic->setCallbacks(new SubscriptionCallbacks());
#endif
    telemetryCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    statusCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    capabilitiesCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    extendedTelemetryCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    drivingStatusCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    presentationConfigCharacteristic->setAccessPermissions(
        ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED);
    chargeSummaryCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    journeyAltitudeCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    locationCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    vehicleBoardNetworkCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    vehicleBoardTemperatureCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
#if defined(MOT_OBD_INA226) || defined(MOT_INA226_TEST)
    vehicleIna226VoltageCharacteristic = service->createCharacteristic(
        MotDisplayBle::kVehicleIna226VoltageUuid, BLECharacteristic::PROPERTY_READ);
    vehicleIna226VoltageCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    uint8_t unavailable[2] = {};
    vehicleIna226VoltageCharacteristic->setValue(unavailable, sizeof(unavailable));
    auto *startVoltage = service->createCharacteristic(
        MotDisplayBle::kVehicleIna226StartVoltageUuid, BLECharacteristic::PROPERTY_READ);
    startVoltage->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    const uint16_t startMv = c6Ina226StartMillivolts();
    uint8_t startData[] = {uint8_t(startMv), uint8_t(startMv >> 8),
                          uint8_t(startMv && startMv < kObdStartLowMillivolts)};
    startVoltage->setValue(startData, sizeof(startData));
#endif
    softwareVersionsCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    rangeEstimateCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    displayIdentityCharacteristic->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
    displayIdentityCharacteristic->setCallbacks(new DisplayIdentityCallbacks());
#ifdef MOT_DISPLAY_BLE_OTA_SERVER
    otaManifestCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    otaControlCharacteristic->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
    otaDataCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    otaDataV2Characteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
    otaPrivateWifiCharacteristic->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    otaPrivateWifiCharacteristic->setCallbacks(new OtaPrivateWifiCallbacks());
#endif
#ifdef MOT_REMOTE_DISPLAY_OTA
    otaSignedManifestV2Characteristic->setAccessPermissions(
        ESP_GATT_PERM_READ_ENCRYPTED);
#endif
    otaControlCharacteristic->setCallbacks(new OtaControlCallbacks());
#endif
    presentationConfigCharacteristic->setCallbacks(new PresentationConfigCallbacks());
    MotDisplayBle::TelemetryV1 initial = makePacket(millis());
    telemetryCharacteristic->setValue(reinterpret_cast<uint8_t *>(&initial), sizeof(initial));
    MotDisplayBle::StatusV1 initialStatus = makeStatusPacket();
    statusCharacteristic->setValue(reinterpret_cast<uint8_t *>(&initialStatus), sizeof(initialStatus));
    MotDisplayBle::CapabilitiesV1 capabilities{};
    capabilities.magic = MotDisplayBle::kMagic;
    capabilities.version = MotDisplayBle::kCapabilitiesVersion;
    capabilities.protocolMin = MotDisplayBle::kProtocolVersion;
    capabilities.protocolMax = MotDisplayBle::kProtocolVersion;
    capabilities.screenFlags = MotDisplayBle::kPowerScreen |
        MotDisplayBle::kAdapterStatusScreen | MotDisplayBle::kSoftwareVersionsScreen;
    capabilities.featureFlags = MotDisplayBle::kTelemetryV1Feature |
        MotDisplayBle::kStatusV1Feature | MotDisplayBle::kBondedEncryptionFeature |
        MotDisplayBle::kExtendedTelemetryV1Feature | MotDisplayBle::kDrivingStatusV1Feature |
        MotDisplayBle::kPresentationConfigV1Feature | MotDisplayBle::kChargeSummaryV1Feature |
        MotDisplayBle::kJourneyAltitudeV1Feature |
        MotDisplayBle::kLocationV1Feature |
        MotDisplayBle::kVehicleBoardNetworkV1Feature |
        MotDisplayBle::kSoftwareVersionsV1Feature |
        MotDisplayBle::kRangeEstimateV1Feature |
        MotDisplayBle::kDisplayIdentityV1Feature;
#ifdef MOT_DISPLAY_BLE_OTA_SERVER
    capabilities.featureFlags |= MotDisplayBle::kDisplayOtaV1Feature |
        MotDisplayBle::kDisplayOtaV2Feature;
#endif
#ifdef MOT_REMOTE_DISPLAY_OTA
    capabilities.featureFlags |= MotDisplayBle::kDisplayOtaSignedManifestV2Feature;
#endif
    MotDisplayBle::seal(capabilities);
    capabilitiesCharacteristic->setValue(reinterpret_cast<uint8_t *>(&capabilities),
                                         sizeof(capabilities));
    MotDisplayBle::ExtendedTelemetryV1 initialExtended = makeExtendedPacket(millis());
    extendedTelemetryCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialExtended), sizeof(initialExtended));
    MotDisplayBle::DrivingStatusV1 initialDriving = makeDrivingPacket(millis());
    drivingStatusCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialDriving), sizeof(initialDriving));
    MotDisplayBle::PresentationConfigV1 initialPresentation = makePresentationConfig();
    presentationConfigCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialPresentation), sizeof(initialPresentation));
    MotDisplayBle::ChargeSummaryV1 initialChargeSummary = makeChargeSummary();
    chargeSummaryCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialChargeSummary), sizeof(initialChargeSummary));
    MotDisplayBle::JourneyAltitudeV1 initialJourneyAltitude = makeJourneyAltitude();
    journeyAltitudeCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialJourneyAltitude), sizeof(initialJourneyAltitude));
    MotDisplayBle::LocationV1 initialLocation = makeLocation();
    locationCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialLocation), sizeof(initialLocation));
    MotDisplayBle::VehicleBoardNetworkV1 initialVehicleBoardNetwork = makeVehicleBoardNetwork();
    vehicleBoardNetworkCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialVehicleBoardNetwork),
        sizeof(initialVehicleBoardNetwork));
    MotDisplayBle::VehicleBoardTemperatureV1 initialVehicleBoardTemperature =
        makeVehicleBoardTemperature();
    vehicleBoardTemperatureCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialVehicleBoardTemperature),
        sizeof(initialVehicleBoardTemperature));
    MotDisplayBle::SoftwareVersionsV1 initialSoftwareVersions = makeSoftwareVersions();
    softwareVersionsCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialSoftwareVersions),
        sizeof(initialSoftwareVersions));
    MotDisplayBle::RangeEstimateV1 initialRangeEstimate = makeRangeEstimate();
    rangeEstimateCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&initialRangeEstimate),
        sizeof(initialRangeEstimate));
#ifdef MOT_DISPLAY_BLE_OTA_SERVER
    MotDisplayBle::DisplayOtaManifestV1 otaManifest = makeOtaManifest();
    otaManifestCharacteristic->setValue(reinterpret_cast<uint8_t *>(&otaManifest),
                                        sizeof(otaManifest));
    MotDisplayBle::DisplayOtaChunkV1 emptyChunk{};
    otaDataCharacteristic->setValue(reinterpret_cast<uint8_t *>(&emptyChunk),
                                    sizeof(emptyChunk));
    MotDisplayBle::DisplayOtaChunkV2 emptyChunkV2{};
    otaDataV2Characteristic->setValue(reinterpret_cast<uint8_t *>(&emptyChunkV2),
                                      sizeof(emptyChunkV2));
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
    MotDisplayBle::DisplayOtaPrivateWifiV1 emptyWifiGrant{};
    otaPrivateWifiCharacteristic->setValue(
        reinterpret_cast<uint8_t *>(&emptyWifiGrant), sizeof(emptyWifiGrant));
#endif
#ifdef MOT_REMOTE_DISPLAY_OTA
    otaSignedManifestV2Characteristic->setValue(
        reinterpret_cast<uint8_t *>(&remoteSignedManifest),
        sizeof(remoteSignedManifest));
#endif
#endif
    service->start();

    BLEAdvertising *advertising = BLEDevice::getAdvertising();
    advertising->addServiceUUID(MotDisplayBle::kServiceUuid);
    advertising->setScanResponse(true);
    BLEDevice::startAdvertising();
    Serial.printf("Display BLE: advertising as %s, protocol v%u\n",
                  name.c_str(), MotDisplayBle::kProtocolVersion);
}

void c6DisplayBleLoop()
{
    if (!telemetryCharacteristic) return;
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
    if (c6DisplayWifiOtaExclusiveMode()) return;
#endif
    const uint32_t nowMs = millis();
    if (presentationConfigPending) {
        presentationConfigPending = false;
        const uint16_t nextRevision = c6Config.displayConfigRevision == UINT16_MAX
            ? 1U : static_cast<uint16_t>(c6Config.displayConfigRevision + 1U);
        if (c6ConfigSetDisplayPresentation(pendingPresentationConfig.language,
                                           pendingPresentationConfig.unitSystem,
                                           nextRevision)) {
            MotDisplayBle::PresentationConfigV1 applied = makePresentationConfig();
            presentationConfigCharacteristic->setValue(
                reinterpret_cast<uint8_t *>(&applied), sizeof(applied));
            if (clientConnected) presentationConfigCharacteristic->notify();
            Serial.printf("Display BLE: presentation config language=%u units=%u revision=%u\n",
                          applied.language, applied.unitSystem, applied.revision);
        }
    }
    if (nowMs - lastPublishMs < kPublishIntervalMs) return;
    lastPublishMs = nowMs;

    MotDisplayBle::TelemetryV1 packet = makePacket(nowMs);
    telemetryCharacteristic->setValue(reinterpret_cast<uint8_t *>(&packet), sizeof(packet));
    MotDisplayBle::ExtendedTelemetryV1 extended = makeExtendedPacket(nowMs);
    extendedTelemetryCharacteristic->setValue(reinterpret_cast<uint8_t *>(&extended),
                                               sizeof(extended));
    MotDisplayBle::DrivingStatusV1 driving = makeDrivingPacket(nowMs);
    drivingStatusCharacteristic->setValue(reinterpret_cast<uint8_t *>(&driving),
                                           sizeof(driving));
    if (clientConnected && notificationsSettled(nowMs)) {
        telemetryCharacteristic->notify();
        ++notifications;
        extendedTelemetryCharacteristic->notify();
    }
    const uint32_t drivingResumeMs = drivingNotificationResumeMs;
    if (clientConnected && ((drivingResumeMs && static_cast<int32_t>(nowMs - drivingResumeMs) >= 0) ||
                            (!drivingResumeMs && notificationsSettled(nowMs)))) {
        drivingStatusCharacteristic->notify();
    }
    if (nowMs - lastStatusPublishMs >= 1000U) {
        lastStatusPublishMs = nowMs;
        MotDisplayBle::StatusV1 status = makeStatusPacket();
        statusCharacteristic->setValue(reinterpret_cast<uint8_t *>(&status), sizeof(status));
        MotDisplayBle::ChargeSummaryV1 chargeSummary = makeChargeSummary();
        chargeSummaryCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&chargeSummary), sizeof(chargeSummary));
        MotDisplayBle::JourneyAltitudeV1 journeyAltitude = makeJourneyAltitude();
        journeyAltitudeCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&journeyAltitude), sizeof(journeyAltitude));
        MotDisplayBle::LocationV1 location = makeLocation();
        locationCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&location), sizeof(location));
        MotDisplayBle::VehicleBoardNetworkV1 vehicleBoardNetwork = makeVehicleBoardNetwork();
        vehicleBoardNetworkCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&vehicleBoardNetwork), sizeof(vehicleBoardNetwork));
        MotDisplayBle::VehicleBoardTemperatureV1 vehicleBoardTemperature =
            makeVehicleBoardTemperature();
#if defined(MOT_OBD_INA226) || defined(MOT_INA226_TEST)
        const uint16_t vehicleMv = c6Ina226VehicleMillivolts();
        uint8_t vehicleVoltage[] = {uint8_t(vehicleMv), uint8_t(vehicleMv >> 8)};
        vehicleIna226VoltageCharacteristic->setValue(vehicleVoltage, sizeof(vehicleVoltage));
#endif
        vehicleBoardTemperatureCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&vehicleBoardTemperature),
            sizeof(vehicleBoardTemperature));
        MotDisplayBle::RangeEstimateV1 rangeEstimate = makeRangeEstimate();
        rangeEstimateCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&rangeEstimate), sizeof(rangeEstimate));
        // Polling displays read this value without subscribing to notifications.
        MotDisplayBle::SoftwareVersionsV1 softwareVersions = makeSoftwareVersions();
        softwareVersionsCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&softwareVersions), sizeof(softwareVersions));
        if (clientConnected && notificationsSettled(nowMs)) {
            statusCharacteristic->notify();
            chargeSummaryCharacteristic->notify();
            journeyAltitudeCharacteristic->notify();
            locationCharacteristic->notify();
            vehicleBoardNetworkCharacteristic->notify();
            vehicleBoardTemperatureCharacteristic->notify();
            rangeEstimateCharacteristic->notify();
            softwareVersionsCharacteristic->notify();
#ifdef MOT_DISPLAY_BLE_OTA_SERVER
            MotDisplayBle::DisplayOtaManifestV1 otaManifest = makeOtaManifest();
            otaManifestCharacteristic->setValue(
                reinterpret_cast<uint8_t *>(&otaManifest), sizeof(otaManifest));
            otaManifestCharacteristic->notify();
#endif
            ++statusNotifications;
        }
    }
}

void c6DisplayBleResumeAdvertising()
{
    if (!telemetryCharacteristic || clientConnected) return;
    BLEDevice::startAdvertising();
    Serial.println("Display BLE: advertising resumed after local scan");
}

String c6DisplayBleStatusJson()
{
    const bool simulation = displaySimulationActive(millis());
    return String("{\"enabled\":true,\"connected\":") +
        (clientConnected ? "true" : "false") +
        ",\"sequence\":" + String(sequence) +
        ",\"notifications\":" + String(notifications) +
        ",\"statusNotifications\":" + String(statusNotifications) +
        ",\"simulationActive\":" + (simulation ? "true" : "false") +
        ",\"simulationSpeedKmh\":" +
        String(simulation ? displaySimulationSpeedDeciKmh / 10.0F : 0.0F, 1) + "}";
}

bool c6DisplayBleSetSimulation(uint16_t speedDeciKmh, uint32_t durationMs)
{
    if (speedDeciKmh > 2500U || durationMs == 0U || durationMs > 900000U)
        return false;
    displaySimulationSpeedDeciKmh = speedDeciKmh;
    displaySimulationMode = DisplaySimulationMode::Speed;
    displaySimulationStartedMs = millis();
    displaySimulationUntilMs = millis() + durationMs;
    displaySimulationEnabled = true;
    Serial.printf("Display BLE: local simulation %.1f km/h for %lu seconds\n",
                  speedDeciKmh / 10.0F,
                  static_cast<unsigned long>(durationMs / 1000U));
    return true;
}

bool c6DisplayBleSetDemoSimulation(const String &mode, uint32_t durationMs)
{
    if (durationMs == 0U || durationMs > 900000U) return false;
    if (mode == "drive") displaySimulationMode = DisplaySimulationMode::Drive;
    else if (mode == "dynamic-drive") displaySimulationMode = DisplaySimulationMode::DynamicDrive;
    else if (mode == "charge") displaySimulationMode = DisplaySimulationMode::Charge;
    else if (mode == "cycle") displaySimulationMode = DisplaySimulationMode::Cycle;
    else return false;
    displaySimulationStartedMs = millis();
    displaySimulationUntilMs = displaySimulationStartedMs + durationMs;
    displaySimulationEnabled = true;
    Serial.printf("Display BLE: local %s demo for %lu seconds\n",
                  displaySimulationModeName(),
                  static_cast<unsigned long>(durationMs / 1000U));
    return true;
}

void c6DisplayBleStopSimulation()
{
    displaySimulationEnabled = false;
    displaySimulationUntilMs = 0;
    Serial.println("Display BLE: local simulation stopped");
}

String c6DisplayBleSimulationStatusJson()
{
    const uint32_t nowMs = millis();
    const bool active = displaySimulationActive(nowMs);
    const uint32_t remainingMs = active ? displaySimulationUntilMs - nowMs : 0U;
    return String("{\"active\":") + (active ? "true" : "false") +
        ",\"mode\":\"" + (active ? displaySimulationModeName() : "off") + "\"" +
        ",\"speedKmh\":" +
        String(active ? displaySimulationSpeedDeciKmh / 10.0F : 0.0F, 1) +
        ",\"remainingSeconds\":" + String(remainingMs / 1000U) + "}";
}

C6DisplayIdentitySnapshot c6DisplayBleIdentitySnapshot()
{
    C6DisplayIdentitySnapshot snapshot;
    portENTER_CRITICAL(&displayIdentityMux);
    snapshot = displayIdentity;
    portEXIT_CRITICAL(&displayIdentityMux);
    snapshot.connected = clientConnected;
    return snapshot;
}

bool c6DisplayBleSetRemoteOtaOffer(
    const char *path, const char *target, const char *predecessor,
    const char *version, uint32_t size, const char *sha256Hex,
    const char *signingKeyId, const char *signatureBase64)
{
#ifdef MOT_REMOTE_DISPLAY_OTA
    if (!path || !path[0] || !target || !target[0] || !predecessor ||
        !predecessor[0] || !version || !version[0] || !sha256Hex ||
        strlen(sha256Hex) != 64 || !signingKeyId || !signingKeyId[0] ||
        !signatureBase64 || !signatureBase64[0] || size == 0 ||
        !LittleFS.begin(false))
        return false;
    if (remoteOtaFile) remoteOtaFile.close();
    remoteOtaFile = LittleFS.open(path, "r");
    const bool valid = remoteOtaFile && remoteOtaFile.size() == size;
    if (!valid && remoteOtaFile) remoteOtaFile.close();
    if (!valid) return false;
    MotDisplayBle::DisplayOtaSignedManifestV2 signedManifest{};
    signedManifest.magic = MotDisplayBle::kMagic;
    signedManifest.version = 2;
    strlcpy(signedManifest.predecessor, predecessor,
            sizeof(signedManifest.predecessor));
    strlcpy(signedManifest.firmwareVersion, version,
            sizeof(signedManifest.firmwareVersion));
    signedManifest.imageSize = size;
    for (size_t index = 0; index < sizeof(signedManifest.sha256); ++index) {
        char byteText[3] = {sha256Hex[index * 2], sha256Hex[index * 2 + 1], 0};
        char *end = nullptr;
        const unsigned long value = strtoul(byteText, &end, 16);
        if (!end || *end != '\0' || value > 0xFFU) return false;
        signedManifest.sha256[index] = static_cast<uint8_t>(value);
    }
    signedManifest.signingKeyIdHash =
        MotDisplayBle::displayTargetHash(signingKeyId);
    size_t signatureLength = 0;
    if (mbedtls_base64_decode(
            signedManifest.signature, sizeof(signedManifest.signature),
            &signatureLength,
            reinterpret_cast<const unsigned char *>(signatureBase64),
            strlen(signatureBase64)) != 0 || signatureLength < 64 ||
        signatureLength > sizeof(signedManifest.signature))
        return false;
    signedManifest.signatureLength = static_cast<uint8_t>(signatureLength);
    MotDisplayBle::seal(signedManifest);
    remoteSignedManifest = signedManifest;
    remoteOtaPath = path;
    remoteOtaTarget = target;
    remoteOtaVersion = version;
    remoteOtaSize = size;
    if (otaManifestCharacteristic) {
        MotDisplayBle::DisplayOtaManifestV1 manifest = makeOtaManifest();
        otaManifestCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&manifest), sizeof(manifest));
        if (clientConnected) otaManifestCharacteristic->notify();
    }
    if (otaSignedManifestV2Characteristic) {
        otaSignedManifestV2Characteristic->setValue(
            reinterpret_cast<uint8_t *>(&remoteSignedManifest),
            sizeof(remoteSignedManifest));
    }
    Serial.printf(
        "Display BLE: remote OTA offer target=%s version=%s size=%lu\n",
        target, version, static_cast<unsigned long>(size));
    return true;
#else
    (void)path;
    (void)target;
    (void)predecessor;
    (void)version;
    (void)size;
    (void)sha256Hex;
    (void)signingKeyId;
    (void)signatureBase64;
    return false;
#endif
}

void c6DisplayBleClearRemoteOtaOffer()
{
#ifdef MOT_REMOTE_DISPLAY_OTA
    if (remoteOtaFile) remoteOtaFile.close();
    remoteOtaSize = 0;
    remoteOtaPath = "";
    remoteOtaTarget = "";
    remoteOtaVersion = "";
    remoteSignedManifest = {};
#ifdef MOT_REMOTE_DISPLAY_WIFI_OTA
    c6DisplayWifiOtaStop();
#endif
    if (otaManifestCharacteristic) {
        MotDisplayBle::DisplayOtaManifestV1 manifest = makeOtaManifest();
        otaManifestCharacteristic->setValue(
            reinterpret_cast<uint8_t *>(&manifest), sizeof(manifest));
        if (clientConnected) otaManifestCharacteristic->notify();
    }
    if (otaSignedManifestV2Characteristic) {
        otaSignedManifestV2Characteristic->setValue(
            reinterpret_cast<uint8_t *>(&remoteSignedManifest),
            sizeof(remoteSignedManifest));
    }
#endif
}

#else

void c6DisplayBleSetup() {}
void c6DisplayBleLoop() {}
void c6DisplayBleResumeAdvertising() {}
String c6DisplayBleStatusJson() { return "{\"enabled\":false}"; }
C6DisplayIdentitySnapshot c6DisplayBleIdentitySnapshot() { return {}; }
bool c6DisplayBleSetSimulation(uint16_t, uint32_t) { return false; }
bool c6DisplayBleSetDemoSimulation(const String &, uint32_t) { return false; }
void c6DisplayBleStopSimulation() {}
String c6DisplayBleSimulationStatusJson() { return "{\"active\":false}"; }
bool c6DisplayBleSetRemoteOtaOffer(
    const char *, const char *, const char *, const char *, uint32_t,
    const char *, const char *, const char *) { return false; }
void c6DisplayBleClearRemoteOtaOffer() {}

#endif
