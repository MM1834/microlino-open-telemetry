#pragma once

#include <stddef.h>
#include <stdint.h>

namespace MotDisplayBle {

constexpr char kServiceUuid[] = "91bad492-b950-4226-aa2b-4ede9fa42f59";
constexpr char kTelemetryUuid[] = "cba1d466-344c-4be3-ab3f-189f80dd7518";
constexpr char kStatusUuid[] = "d8f3f4c2-7795-4c3d-9e71-33f4f6c0b112";
constexpr char kCapabilitiesUuid[] = "66c17b7e-21e4-4bc2-9d4d-bf6ff52c4d01";
constexpr char kExtendedTelemetryUuid[] = "e417d275-18c1-4bc5-8f8e-4c864f6061d1";
constexpr char kDrivingStatusUuid[] = "6f6572db-4ee8-4e8b-91cb-356e86f97d3a";
constexpr char kPresentationConfigUuid[] = "39a4f29d-9605-4c6d-889f-2093de91ab45";
constexpr char kChargeSummaryUuid[] = "8c8e019a-62cb-4df0-a58f-1f978ee52bd4";
constexpr char kJourneyAltitudeUuid[] = "45fac8dc-71be-489b-810b-e6f7fbfe6047";
constexpr char kLocationUuid[] = "a55c1d2c-344e-426b-b3fc-1caa926806a6";
constexpr char kVehicleBoardNetworkUuid[] = "6dc72e5f-33f2-4b28-9415-49a24972380e";
constexpr char kVehicleBoardTemperatureUuid[] = "36f75ce8-5c7a-4c65-9ea4-98d78b0136e4";
constexpr char kVehicleIna226VoltageUuid[] = "36f75ce8-5c7a-4c65-9ea4-98d78b0136e5";
constexpr char kVehicleIna226StartVoltageUuid[] = "36f75ce8-5c7a-4c65-9ea4-98d78b0136e6";
constexpr char kSoftwareVersionsUuid[] = "35a63ac8-914e-4c12-b9ba-bef1507a98d4";
// Optional encrypted read of the adapter's running firmware identifier.
constexpr char kAdapterFirmwareVersionUuid[] = "9a550cf2-73a9-4961-a330-c3c099793746";
constexpr size_t kAdapterFirmwareVersionBytes = 64;
constexpr char kRangeEstimateUuid[] = "14be2682-45b7-4c25-ae90-0df76a3ab9b1";
constexpr char kOtaManifestUuid[] = "123d3a83-9d7d-49ee-9de8-35e0a30f9781";
constexpr char kOtaControlUuid[] = "7fc33f40-9f34-4da6-bbf8-c7ec67a6112a";
constexpr char kOtaDataUuid[] = "e8927a22-a207-4ba2-b7c8-96f711345cf2";
constexpr char kOtaDataV2Uuid[] = "4f8d1c58-92a7-4c53-b86c-b4bf06fcf20a";
constexpr char kOtaSignedManifestV2Uuid[] = "927b8178-3ac4-49d1-a53d-3a668dd42af4";
constexpr char kOtaPrivateWifiV1Uuid[] = "df65e891-b1d7-49a7-97c9-522f5f2abc45";
constexpr char kDisplayIdentityUuid[] = "b611d9d4-f2a7-4c48-9cc8-bcb89f79e125";
constexpr uint16_t kMagic = 0x4D54;  // "MT" on the wire, little endian.
constexpr uint8_t kProtocolVersion = 1;
constexpr uint8_t kCapabilitiesVersion = 1;

enum ScreenFlags : uint8_t {
    kPowerScreen = 1U << 0,
    kAdapterStatusScreen = 1U << 1,
    kSoftwareVersionsScreen = 1U << 2,
};

enum FeatureFlags : uint16_t {
    kTelemetryV1Feature = 1U << 0,
    kStatusV1Feature = 1U << 1,
    kBondedEncryptionFeature = 1U << 2,
    kExtendedTelemetryV1Feature = 1U << 3,
    kDrivingStatusV1Feature = 1U << 4,
    kPresentationConfigV1Feature = 1U << 5,
    kChargeSummaryV1Feature = 1U << 6,
    kJourneyAltitudeV1Feature = 1U << 7,
    kVehicleBoardNetworkV1Feature = 1U << 8,
    kSoftwareVersionsV1Feature = 1U << 9,
    kDisplayOtaV1Feature = 1U << 10,
    kDisplayIdentityV1Feature = 1U << 11,
    kDisplayOtaV2Feature = 1U << 12,
    kLocationV1Feature = 1U << 13,
    kRangeEstimateV1Feature = 1U << 14,
    kDisplayOtaSignedManifestV2Feature = 1U << 15,
};

enum RangeEstimateFlags : uint8_t {
    kRangeEstimateValid = 1U << 0,
    kRangeEstimateCloudProfile = 1U << 1,
};

constexpr size_t kOtaTargetBytes = 40;
constexpr size_t kOtaVersionBytes = 48;
constexpr size_t kOtaManifestVersionBytes = 40;
constexpr size_t kDisplayIdentityTargetBytes = 48;
constexpr size_t kOtaSha256Bytes = 32;
constexpr size_t kOtaSigningKeyIdBytes = 32;
constexpr size_t kOtaSignatureBytes = 80;
constexpr size_t kOtaWifiSsidBytes = 33;
constexpr size_t kOtaWifiPasswordBytes = 33;
constexpr size_t kOtaWifiTokenBytes = 33;
// The S3 display uses the Bluedroid client whose characteristic read helper
// does not assemble long reads. Keep the complete record within the negotiated
// 128-byte MTU (124-byte value) instead of relying on stack-specific behavior.
constexpr size_t kOtaChunkBytes = 112;
// OTA-v2 remains a pull/read protocol but uses one complete long GATT value
// inside the negotiated 517-byte MTU. This preserves per-record CRC and exact
// offset checking while removing roughly three quarters of the round trips.
// Keep the complete encrypted record below the physical 247-byte PDU boundary.
// Larger 412/492-byte reads negotiated MTU 517 successfully but their payload
// was corrupted during S3 Bluedroid <-> C6 NimBLE fragmentation.
constexpr size_t kOtaV2ChunkBytes = 224;

enum OtaControlCommand : uint8_t {
    kOtaReadChunk = 1,
    kOtaAbort = 2,
    kOtaReadChunkV2 = 3,
    kOtaReadPrivateWifiGrant = 4,
};

enum OtaManifestFlags : uint8_t {
    kOtaManifestAvailable = 1U << 0,
    kOtaExplicitDisplayStartRequired = 1U << 1,
};

enum OtaChunkFlags : uint8_t {
    kOtaChunkLast = 1U << 0,
};

enum VehicleBoardNetworkFlags : uint16_t {
    kTyreFrontLeftValid = 1U << 0,
    kTyreFrontRightValid = 1U << 1,
    kTyreRearLeftValid = 1U << 2,
    kTyreRearRightValid = 1U << 3,
    kBoardVoltageValid = 1U << 4,
    kBoardVoltageBoundsValid = 1U << 5,
    kBoardVoltageHistoryValid = 1U << 6,
    kBoardVoltageLowWarning = 1U << 7,
    kBoardVoltageLowAlarm = 1U << 8,
    kBoardVoltageHighWarning = 1U << 9,
    kBoardVoltageHighAlarm = 1U << 10,
    kTyreFrontLeftStale = 1U << 11,
    kTyreFrontRightStale = 1U << 12,
    kTyreRearLeftStale = 1U << 13,
    kTyreRearRightStale = 1U << 14,
    kBoardVoltageStale = 1U << 15,
};

constexpr uint16_t kGelLowAlarmCentiV = 1180;
constexpr uint16_t kGelLowWarningCentiV = 1220;
constexpr uint16_t kGelHighWarningCentiV = 1420;
constexpr uint16_t kGelHighAlarmCentiV = 1440;

// Qualified display thresholds. Pressure is transported as whole gauge kPa.
// 170 kPa is red; 200 kPa remains normal; values above 200 kPa are amber.
constexpr uint16_t kTyreLowAlarmKpa = 170;
constexpr uint16_t kTyreLowWarningKpa = 170;
constexpr uint16_t kTyreHighWarningKpa = 200;
constexpr uint16_t kTyreHighAlarmKpa = UINT16_MAX;

constexpr size_t kBoardVoltageHistorySamples = 12;

enum JourneyAltitudeFlags : uint8_t {
    kJourneyAltitudeValid = 1U << 0,
    kJourneyElevationGainValid = 1U << 1,
};

enum LocationFlags : uint8_t {
    kLocationFixValid = 1U << 0,
    kLocationAltitudeValid = 1U << 1,
};

enum ChargeSummaryFlags : uint8_t {
    kChargeSummaryValid = 1U << 0,
    kChargeSummarySocValid = 1U << 1,
    kChargeSummaryEnergyValid = 1U << 2,
    kChargeSummaryDurationValid = 1U << 3,
};

enum PresentationLanguage : uint8_t {
    kLanguageGerman = 0,
    kLanguageEnglish = 1,
    kLanguageFrench = 2,
    kLanguageItalian = 3,
};

enum PresentationUnitSystem : uint8_t {
    kUnitsMetric = 0,
    kUnitsUk = 1,
};

enum DrivingFlags : uint16_t {
    kDrivingSpeedValid = 1U << 0,
    kIndicatorStateValid = 1U << 1,
    kLeftIndicatorActive = 1U << 2,
    kRightIndicatorActive = 1U << 3,
    kSafetyStateValid = 1U << 4,
    kParkingBrakeActive = 1U << 5,
    kWarning90Active = 1U << 6,
    kWarningHblAhActive = 1U << 7,
    kDrivetrainWarningYellow = 1U << 8,
    // Compact additive states in the formerly unused upper flag bits. Zero is
    // unknown so older adapters remain fail-closed on newer displays.
    kGearStateBit0 = 1U << 9,
    kGearStateBit1 = 1U << 10,
    kLightStateBit0 = 1U << 11,
    kLightStateBit1 = 1U << 12,
    kDriveModeBit0 = 1U << 13,
    kDriveModeBit1 = 1U << 14,
    kCandidateStatesValid = 1U << 15,
};

constexpr uint8_t kGearStateShift = 9;
constexpr uint16_t kGearStateMask = 0x3U << kGearStateShift;
constexpr uint8_t kLightStateShift = 11;
constexpr uint16_t kLightStateMask = 0x3U << kLightStateShift;
constexpr uint8_t kDriveModeShift = 13;
constexpr uint16_t kDriveModeMask = 0x3U << kDriveModeShift;

enum CompactGearState : uint8_t {
    kGearNeutral = 0,
    kGearDrive = 1,
    kGearReverse = 2,
    kGearUnknown = 3,
};

enum CompactLightState : uint8_t {
    kLightOff = 0,
    kLightBit1 = 1,
    kLightBit2 = 2,
    kLightBits1And2 = 3,
};

enum CompactDriveMode : uint8_t {
    kDriveModeNormal = 0,
    kDriveModeEco = 1,
    kDriveModeSport = 2,
    kDriveModeConflict = 3,
};

enum ExtendedFlags : uint16_t {
    kBatteryValuesValid = 1U << 0,
    kSohValid = 1U << 1,
    kCellDeltaValid = 1U << 2,
    kJourneyValid = 1U << 3,
    kJourneyConsumptionValid = 1U << 4,
    kRegenPeakValid = 1U << 5,
    kChargeValid = 1U << 6,
    kChargeEnergyValid = 1U << 7,
    kChargeTargetValid = 1U << 8,
    kChargeRemainingValid = 1U << 9,
};

enum Flags : uint8_t {
    kDataValid = 1U << 0,
    kSocValid = 1U << 1,
    kRangeValid = 1U << 2,
    kCharging = 1U << 3,
    kRegenerating = 1U << 4,
    kConsuming = 1U << 5,
};

enum StatusFlags : uint8_t {
    kWifi1Configured = 1U << 0,
    kWifi2Configured = 1U << 1,
    kNetworkOnline = 1U << 2,
    kWifi1Active = 1U << 3,
    kWifi2Active = 1U << 4,
    kAwsEnabled = 1U << 5,
    kAwsConnected = 1U << 6,
    kAwsCredentialsReady = 1U << 7,
};

enum StatusFlags2 : uint8_t {
    kAccessPointActive = 1U << 0,
    // A telemetry publish completed within the adapter's bounded health window.
    // This is additive: older displays ignore the previously unused bit.
    kAwsRecentlyHealthy = 1U << 1,
};

#pragma pack(push, 1)
struct TelemetryV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    int16_t powerDeciKw;
    uint8_t socPercent;
    uint8_t targetSocPercent;
    int16_t rangeToTargetKm;
    uint16_t sourceAgeMs;
    uint16_t crc16;
};

struct StatusV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    int8_t wifiRssi;
    uint8_t flags2;
    char wifi1Name[17];
    char wifi2Name[17];
    char ipAddress[16];
    uint16_t crc16;
};

// Additive release contract: this record advertises compatible protocol and
// feature ranges. TelemetryV1 and StatusV1 remain byte-for-byte stable.
struct CapabilitiesV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t protocolMin;
    uint8_t protocolMax;
    uint8_t screenFlags;
    uint16_t featureFlags;
    uint16_t crc16;
};

struct ExtendedTelemetryV1 {
    uint16_t magic;
    uint8_t version;
    uint16_t flags;
    uint16_t sequence;
    uint16_t sohHundredths;
    uint16_t packVoltageDeciV;
    int16_t packCurrentDeciA;
    uint16_t cellDeltaMv;
    uint16_t journeyDistanceDeciKm;
    uint16_t journeyDurationMinutes;
    int16_t journeyConsumptionDeciKwhPer100Km;
    uint16_t regenPeakDeciKw;
    uint16_t chargePowerDeciKw;
    uint16_t chargeEnergyWh;
    uint8_t chargeTargetSocPercent;
    uint16_t chargeRemainingMinutes;
    uint16_t crc16;
};

struct DrivingStatusV1 {
    uint16_t magic;
    uint8_t version;
    uint16_t flags;
    uint16_t sequence;
    uint16_t speedDeciKmh;
    uint8_t warning90Code;
    uint16_t sourceAgeMs;
    uint16_t crc16;
};

// Persistent presentation preference shared between one adapter and its bonded
// display. Values remain presentation-only; vehicle data stays canonical metric.
struct PresentationConfigV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t language;
    uint8_t unitSystem;
    uint8_t reserved;
    uint16_t revision;
    uint16_t crc16;
};

// Additive, adapter-owned snapshot of the last stably completed charge. It is
// independent from the live ExtendedTelemetryV1 charging fields and survives
// display replacement or restart.
struct ChargeSummaryV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    uint8_t startSocPercent;
    uint8_t endSocPercent;
    uint16_t durationMinutes;
    uint32_t energyChargedWh;
    uint16_t crc16;
};

// Additive live journey elevation record. Altitude is the adapter's accepted
// moving GNSS value; ascent/descent use bounded 30-second samples.
struct JourneyAltitudeV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    int16_t altitudeMeters;
    uint16_t ascentMeters;
    uint16_t descentMeters;
    uint16_t sourceAgeMs;
    uint16_t crc16;
};

// Additive low-rate GNSS snapshot. Coordinates use signed microdegrees to avoid
// floating-point wire formats and preserve approximately 0.11 m resolution.
struct LocationV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    int32_t latitudeMicrodegrees;
    int32_t longitudeMicrodegrees;
    int16_t altitudeMeters;
    uint16_t sourceAgeMs;
    uint16_t crc16;
};

// Optional board-network snapshot. Tyre pressure is canonical whole kPa and
// voltage is canonical centivolts. History is oldest to newest and deliberately
// bounded for display use; unused entries are zero.
struct VehicleBoardNetworkV1 {
    uint16_t magic;
    uint8_t version;
    uint16_t flags;
    uint16_t sequence;
    uint16_t tyrePressureKpa[4];  // front-left, front-right, rear-left, rear-right
    uint16_t voltageCentiV;
    uint16_t minimumCentiV;
    uint16_t maximumCentiV;
    uint8_t historyCount;
    uint8_t historyCadenceMinutes;
    uint16_t historyCentiV[kBoardVoltageHistorySamples];
    uint16_t sourceAgeSeconds;
    uint16_t crc16;
};

enum VehicleBoardTemperatureFlags : uint8_t {
    kBoardTemperatureValid = 1U << 0,
    kBoardTemperatureStale = 1U << 1,
    kBoardTemperatureBm6 = 1U << 2,
};

// Kept separate from VehicleBoardNetworkV1 so deployed displays that require
// its exact 51-byte layout remain compatible. Clients probe this additive
// characteristic; its absence simply means that temperature is unavailable.
struct VehicleBoardTemperatureV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    int16_t temperatureDeciC;
    uint16_t sourceAgeSeconds;
    uint16_t crc16;
};

enum SoftwareVersionFlags : uint8_t {
    kVcuSoftwareVersionValid = 1U << 0,
    kIpcSoftwareVersionValid = 1U << 1,
    kBduSoftwareVersionValid = 1U << 2,
    kIpcSoftwareVersionCandidate = 1U << 3,
    kBduSoftwareVersionCandidate = 1U << 4,
};

struct SoftwareVersionsV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    uint8_t vcuMajor;
    uint8_t vcuMinor;
    uint16_t vcuBuild;
    uint8_t ipcMajor;
    uint8_t ipcMinor;
    uint8_t ipcPatch;
    uint8_t bduMajor;
    uint8_t bduMinor;
    uint8_t bduPatch;
    uint16_t crc16;
};

// Optional adapter-owned range estimate. The display never persists this
// telemetry. A fresh cloud profile is combined with the adapter's current SOC;
// absence of this record leaves TelemetryV1's local fixed-range fallback intact.
struct RangeEstimateV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    uint16_t rangeToTargetKm;
    uint8_t targetSocPercent;
    uint8_t confidencePercent;
    uint32_t profileAgeSeconds;
    uint16_t crc16;
};

// Display-owned identity, written to the bonded adapter after every encrypted
// connection. This reports the application that is actually running, not the
// image merely offered by the adapter's OTA manifest.
struct DisplayIdentityV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t reserved;
    char target[kDisplayIdentityTargetBytes];
    char firmwareVersion[kOtaVersionBytes];
    uint16_t crc16;
};

// Display-owned OTA contract. The adapter only exposes one immutable image and
// serves bytes after an encrypted, bonded display explicitly requests them.
// The display writes only its inactive OTA partition and verifies SHA-256 before
// selecting it for the next boot.
struct DisplayOtaManifestV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint32_t targetHash;
    uint32_t firmwareVersionHash;
    uint32_t imageSize;
    uint16_t chunkSize;
    uint16_t crc16;
};

// Release-authenticity record for remotely sourced display images. The display
// reconstructs MOT-REMOTE-OTA-V2 from these fields plus its compiled hardware
// profile and verifies the ECDSA signature before opening its inactive slot.
struct DisplayOtaSignedManifestV2 {
    uint16_t magic;
    uint8_t version;
    uint8_t signatureLength;
    char predecessor[kOtaVersionBytes];
    char firmwareVersion[kOtaVersionBytes];
    uint32_t imageSize;
    uint8_t sha256[kOtaSha256Bytes];
    uint32_t signingKeyIdHash;
    uint8_t signature[kOtaSignatureBytes];
    uint16_t crc16;
};

// Ephemeral adapter-to-display data channel. This record is readable only on
// the encrypted bonded BLE link. It grants access to one already signed and
// verified local artifact; it never contains home-WiFi or portal credentials.
struct DisplayOtaPrivateWifiV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    char ssid[kOtaWifiSsidBytes];
    char password[kOtaWifiPasswordBytes];
    char token[kOtaWifiTokenBytes];
    uint8_t host[4];
    uint16_t port;
    uint32_t imageSize;
    uint32_t expiresInSeconds;
    uint16_t crc16;
};

struct DisplayOtaControlV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t command;
    uint32_t offset;
    uint16_t requestedLength;
    uint16_t crc16;
};

struct DisplayOtaChunkV1 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint32_t offset;
    uint16_t length;
    uint8_t data[kOtaChunkBytes];
    uint16_t crc16;
};

struct DisplayOtaChunkV2 {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint32_t offset;
    uint16_t length;
    uint16_t crc16;
    uint8_t data[kOtaV2ChunkBytes];
};
#pragma pack(pop)

static_assert(sizeof(TelemetryV1) == 16, "BLE display packet must remain 16 bytes");
static_assert(sizeof(StatusV1) == 60, "BLE display status packet must remain 60 bytes");
static_assert(sizeof(DisplayOtaControlV1) == 12, "BLE OTA control packet size changed");
static_assert(sizeof(DisplayOtaChunkV1) == 124, "BLE OTA chunk packet size changed");
static_assert(sizeof(DisplayOtaChunkV2) == 236, "BLE OTA-v2 chunk must fit one BLE PDU");
static_assert(sizeof(DisplayOtaSignedManifestV2) <= 236,
              "Signed OTA manifest must stay below the qualified BLE PDU boundary");
static_assert(sizeof(DisplayOtaPrivateWifiV1) <= 124,
              "Private-WiFi grant must fit the encrypted 128-byte ATT value");
static_assert(sizeof(CapabilitiesV1) == 10, "BLE capability packet must remain 10 bytes");
static_assert(sizeof(ExtendedTelemetryV1) == 32, "BLE extended packet must remain 32 bytes");
static_assert(sizeof(DrivingStatusV1) == 14, "BLE driving packet must be 14 bytes");
static_assert(sizeof(PresentationConfigV1) == 10, "BLE presentation config must be 10 bytes");
static_assert(sizeof(ChargeSummaryV1) == 16, "BLE charge summary must be 16 bytes");
static_assert(sizeof(JourneyAltitudeV1) == 16, "BLE journey altitude must be 16 bytes");
static_assert(sizeof(LocationV1) == 20, "BLE location packet must remain 20 bytes");
static_assert(sizeof(RangeEstimateV1) == 16,
              "BLE range-estimate packet must remain 16 bytes");
static_assert(sizeof(VehicleBoardNetworkV1) == 51,
              "BLE vehicle/board-network packet must remain 51 bytes");
static_assert(sizeof(VehicleBoardTemperatureV1) == 12,
              "BLE board-temperature packet must remain 12 bytes");
static_assert(sizeof(SoftwareVersionsV1) == 18,
              "BLE software-version packet must remain 18 bytes");
static_assert(sizeof(DisplayIdentityV1) == 102,
              "BLE display-identity packet must remain within the 128-byte MTU");

inline uint16_t crc16Ccitt(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFF;
    for (size_t index = 0; index < length; ++index) {
        crc ^= static_cast<uint16_t>(data[index]) << 8;
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000U) ? static_cast<uint16_t>((crc << 1) ^ 0x1021U)
                                  : static_cast<uint16_t>(crc << 1);
        }
    }
    return crc;
}

inline void seal(TelemetryV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(TelemetryV1, crc16));
}

inline bool valid(const TelemetryV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(TelemetryV1, crc16));
}

inline void seal(StatusV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(StatusV1, crc16));
}

inline bool valid(const StatusV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(StatusV1, crc16));
}

inline void seal(CapabilitiesV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(CapabilitiesV1, crc16));
}

inline bool valid(const CapabilitiesV1 &packet)
{
    return packet.magic == kMagic && packet.version == kCapabilitiesVersion &&
        packet.protocolMin <= kProtocolVersion && packet.protocolMax >= kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(CapabilitiesV1, crc16));
}

inline void seal(ExtendedTelemetryV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(ExtendedTelemetryV1, crc16));
}

inline bool valid(const ExtendedTelemetryV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(ExtendedTelemetryV1, crc16));
}

inline void seal(DrivingStatusV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DrivingStatusV1, crc16));
}

inline bool valid(const DrivingStatusV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DrivingStatusV1, crc16));
}

inline void seal(PresentationConfigV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(PresentationConfigV1, crc16));
}

inline bool valid(const PresentationConfigV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.language <= kLanguageItalian && packet.unitSystem <= kUnitsUk &&
        packet.reserved == 0 &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(PresentationConfigV1, crc16));
}

inline void seal(SoftwareVersionsV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(SoftwareVersionsV1, crc16));
}

inline bool valid(const SoftwareVersionsV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(SoftwareVersionsV1, crc16));
}

inline void seal(DisplayIdentityV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DisplayIdentityV1, crc16));
}

inline bool valid(const DisplayIdentityV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.reserved == 0 && packet.target[0] != '\0' &&
        packet.firmwareVersion[0] != '\0' &&
        packet.target[kDisplayIdentityTargetBytes - 1] == '\0' &&
        packet.firmwareVersion[kOtaVersionBytes - 1] == '\0' &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DisplayIdentityV1, crc16));
}

inline void seal(DisplayOtaSignedManifestV2 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DisplayOtaSignedManifestV2, crc16));
}

inline bool valid(const DisplayOtaSignedManifestV2 &packet)
{
    return packet.magic == kMagic && packet.version == 2 &&
        packet.signatureLength >= 64 &&
        packet.signatureLength <= kOtaSignatureBytes &&
        packet.predecessor[0] != '\0' &&
        packet.firmwareVersion[0] != '\0' && packet.imageSize > 0 &&
        packet.predecessor[kOtaVersionBytes - 1] == '\0' &&
        packet.firmwareVersion[kOtaVersionBytes - 1] == '\0' &&
        packet.signingKeyIdHash != 0 &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DisplayOtaSignedManifestV2, crc16));
}

inline void seal(DisplayOtaPrivateWifiV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DisplayOtaPrivateWifiV1, crc16));
}

inline bool valid(const DisplayOtaPrivateWifiV1 &packet)
{
    return packet.magic == kMagic && packet.version == 1 &&
        (packet.flags & 0x01U) != 0 && packet.ssid[0] != '\0' &&
        packet.password[0] != '\0' && packet.token[0] != '\0' &&
        packet.ssid[kOtaWifiSsidBytes - 1] == '\0' &&
        packet.password[kOtaWifiPasswordBytes - 1] == '\0' &&
        packet.token[kOtaWifiTokenBytes - 1] == '\0' &&
        packet.host[0] != 0 && packet.port != 0 && packet.imageSize > 0 &&
        packet.expiresInSeconds > 0 &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DisplayOtaPrivateWifiV1, crc16));
}

static_assert(sizeof(DisplayOtaManifestV1) == 20,
              "OTA manifest must fit the default encrypted ATT payload");

inline uint32_t displayTargetHash(const char *target)
{
    uint32_t hash = 2166136261U;
    if (!target) return 0;
    while (*target) {
        hash ^= static_cast<uint8_t>(*target++);
        hash *= 16777619U;
    }
    return hash;
}

inline void seal(ChargeSummaryV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(ChargeSummaryV1, crc16));
}

inline bool valid(const ChargeSummaryV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        (!(packet.flags & kChargeSummarySocValid) ||
         (packet.startSocPercent <= 100 && packet.endSocPercent <= 100)) &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(ChargeSummaryV1, crc16));
}

inline void seal(JourneyAltitudeV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(JourneyAltitudeV1, crc16));
}

inline bool valid(const JourneyAltitudeV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(JourneyAltitudeV1, crc16));
}

inline void seal(LocationV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(LocationV1, crc16));
}

inline bool valid(const LocationV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        (!(packet.flags & kLocationFixValid) ||
         (packet.latitudeMicrodegrees >= -90000000 &&
          packet.latitudeMicrodegrees <= 90000000 &&
          packet.longitudeMicrodegrees >= -180000000 &&
          packet.longitudeMicrodegrees <= 180000000)) &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(LocationV1, crc16));
}

inline void seal(RangeEstimateV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(RangeEstimateV1, crc16));
}

inline bool valid(const RangeEstimateV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.targetSocPercent <= 50 && packet.confidencePercent <= 100 &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(RangeEstimateV1, crc16));
}

inline void seal(VehicleBoardNetworkV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(VehicleBoardNetworkV1, crc16));
}

inline bool valid(const VehicleBoardNetworkV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.historyCount <= kBoardVoltageHistorySamples &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(VehicleBoardNetworkV1, crc16));
}

inline void seal(VehicleBoardTemperatureV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(VehicleBoardTemperatureV1, crc16));
}

inline bool valid(const VehicleBoardTemperatureV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        (!(packet.flags & kBoardTemperatureValid) ||
         (packet.temperatureDeciC >= -600 && packet.temperatureDeciC <= 1000)) &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(VehicleBoardTemperatureV1, crc16));
}

inline void seal(DisplayOtaManifestV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DisplayOtaManifestV1, crc16));
}

inline bool valid(const DisplayOtaManifestV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.targetHash != 0 &&
        packet.firmwareVersionHash != 0 &&
        packet.chunkSize > 0 && packet.chunkSize <= kOtaChunkBytes &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DisplayOtaManifestV1, crc16));
}

inline void seal(DisplayOtaControlV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DisplayOtaControlV1, crc16));
}

inline bool valid(const DisplayOtaControlV1 &packet)
{
    const uint16_t maximumLength = packet.command == kOtaReadChunkV2
        ? kOtaV2ChunkBytes
        : packet.command == kOtaReadPrivateWifiGrant
            ? sizeof(DisplayOtaPrivateWifiV1)
            : kOtaChunkBytes;
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.requestedLength <= maximumLength &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DisplayOtaControlV1, crc16));
}

inline void seal(DisplayOtaChunkV1 &packet)
{
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             offsetof(DisplayOtaChunkV1, crc16));
}

inline bool valid(const DisplayOtaChunkV1 &packet)
{
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.length <= kOtaChunkBytes &&
        packet.crc16 == crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                                  offsetof(DisplayOtaChunkV1, crc16));
}

inline void seal(DisplayOtaChunkV2 &packet)
{
    packet.crc16 = 0;
    packet.crc16 = crc16Ccitt(reinterpret_cast<const uint8_t *>(&packet),
                             sizeof(DisplayOtaChunkV2));
}

inline bool valid(const DisplayOtaChunkV2 &packet)
{
    DisplayOtaChunkV2 copy = packet;
    const uint16_t receivedCrc = copy.crc16;
    copy.crc16 = 0;
    return packet.magic == kMagic && packet.version == kProtocolVersion &&
        packet.length <= kOtaV2ChunkBytes &&
        receivedCrc == crc16Ccitt(reinterpret_cast<const uint8_t *>(&copy),
                                 sizeof(DisplayOtaChunkV2));
}

}  // namespace MotDisplayBle
