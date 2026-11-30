#include <Arduino.h>
#include <BLEAdvertising.h>
#include <BLECharacteristic.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEService.h>
#include <BLESecurity.h>
#include <WebServer.h>
#include <WiFi.h>
#include <cmath>

#include "display/mot_display_ble_protocol.h"

#ifndef MOT_DEMO_MAX_DISPLAYS
#define MOT_DEMO_MAX_DISPLAYS 1
#endif

#ifndef MOT_DEMO_AP_SSID
#define MOT_DEMO_AP_SSID "MOT-Display-Demo"
#endif

namespace {
constexpr char kApSsid[] = MOT_DEMO_AP_SSID;
constexpr char kApPassword[] = "mot-display";
constexpr char kWebUser[] = "admin";
constexpr char kWebPassword[] = "mot-demo";
constexpr uint32_t kFastPublishMs = 200;
constexpr uint32_t kSlowPublishMs = 1000;
constexpr uint32_t kBoardPublishMs = 400;
constexpr uint8_t kMaximumDisplays = MOT_DEMO_MAX_DISPLAYS;

enum class Scene : uint8_t { Auto, Drive, Charge, Park };

WebServer web(80);
Scene scene = Scene::Auto;
uint32_t sceneStartedMs = 0;
uint8_t connectedDisplays = 0;
uint32_t lastFastPublishMs = 0;
uint32_t lastSlowPublishMs = 0;
uint32_t lastBoardPublishMs = 0;
uint16_t telemetrySequence = 0;
uint16_t statusSequence = 0;
uint16_t extendedSequence = 0;
uint16_t drivingSequence = 0;
uint16_t chargeSequence = 0;
uint16_t altitudeSequence = 0;
uint16_t locationSequence = 0;
uint16_t boardSequence = 0;
uint16_t temperatureSequence = 0;
uint16_t softwareSequence = 0;
uint16_t rangeSequence = 0;
uint16_t presentationRevision = 1;
uint8_t presentationLanguage = MotDisplayBle::kLanguageGerman;
uint8_t presentationUnits = MotDisplayBle::kUnitsMetric;

BLECharacteristic *telemetryCharacteristic = nullptr;
BLECharacteristic *statusCharacteristic = nullptr;
BLECharacteristic *extendedCharacteristic = nullptr;
BLECharacteristic *drivingCharacteristic = nullptr;
BLECharacteristic *presentationCharacteristic = nullptr;
BLECharacteristic *chargeCharacteristic = nullptr;
BLECharacteristic *altitudeCharacteristic = nullptr;
BLECharacteristic *locationCharacteristic = nullptr;
BLECharacteristic *boardCharacteristic = nullptr;
BLECharacteristic *temperatureCharacteristic = nullptr;
BLECharacteristic *softwareCharacteristic = nullptr;
BLECharacteristic *rangeCharacteristic = nullptr;
BLEServer *bleServer = nullptr;

const char *sceneName(Scene value)
{
    switch (value) {
    case Scene::Drive: return "drive";
    case Scene::Charge: return "charge";
    case Scene::Park: return "park";
    default: return "auto";
    }
}

Scene effectiveScene(uint32_t nowMs)
{
    if (scene != Scene::Auto) return scene;
    const uint32_t phaseSeconds = ((nowMs - sceneStartedMs) / 1000U) % 180U;
    if (phaseSeconds < 105U) return Scene::Drive;
    if (phaseSeconds < 165U) return Scene::Charge;
    return Scene::Park;
}

uint32_t effectiveElapsedSeconds(uint32_t nowMs)
{
    if (scene != Scene::Auto) return (nowMs - sceneStartedMs) / 1000U;
    const uint32_t phaseSeconds = ((nowMs - sceneStartedMs) / 1000U) % 180U;
    if (phaseSeconds < 105U) return phaseSeconds;
    if (phaseSeconds < 165U) return phaseSeconds - 105U;
    return phaseSeconds - 165U;
}

MotDisplayBle::TelemetryV1 makeTelemetry(uint32_t nowMs)
{
    MotDisplayBle::TelemetryV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++telemetrySequence;
    packet.sourceAgeMs = 0;
    const Scene active = effectiveScene(nowMs);
    const uint32_t elapsed = effectiveElapsedSeconds(nowMs);
    packet.flags = MotDisplayBle::kDataValid | MotDisplayBle::kSocValid |
        MotDisplayBle::kRangeValid;
    packet.targetSocPercent = active == Scene::Charge ? 90 : 20;
    if (active == Scene::Charge) {
        packet.flags |= MotDisplayBle::kCharging;
        packet.socPercent = static_cast<uint8_t>(min<uint32_t>(90U, 58U + elapsed / 3U));
        packet.powerDeciKw = -36;
        packet.rangeToTargetKm = static_cast<int16_t>(packet.socPercent * 14U / 10U);
    } else if (active == Scene::Drive) {
        packet.socPercent = static_cast<uint8_t>(82U - min<uint32_t>(22U, elapsed / 5U));
        const bool regenerating = ((elapsed / 9U) % 4U) == 3U;
        packet.flags |= regenerating ? MotDisplayBle::kRegenerating : MotDisplayBle::kConsuming;
        packet.powerDeciKw = regenerating ? -48 : static_cast<int16_t>(65 + (elapsed % 8U) * 8U);
        packet.rangeToTargetKm = static_cast<int16_t>(packet.socPercent * 14U / 10U);
    } else {
        packet.socPercent = 62;
        packet.powerDeciKw = 0;
        packet.rangeToTargetKm = 87;
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::DrivingStatusV1 makeDriving(uint32_t nowMs)
{
    MotDisplayBle::DrivingStatusV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++drivingSequence;
    packet.sourceAgeMs = 0;
    const Scene active = effectiveScene(nowMs);
    const uint32_t elapsed = effectiveElapsedSeconds(nowMs);
    packet.flags = MotDisplayBle::kDrivingSpeedValid |
        MotDisplayBle::kIndicatorStateValid | MotDisplayBle::kSafetyStateValid |
        MotDisplayBle::kCandidateStatesValid;
    if (active == Scene::Drive) {
        packet.speedDeciKmh = static_cast<uint16_t>(360U + ((elapsed * 17U) % 420U));
        packet.flags |= static_cast<uint16_t>(MotDisplayBle::kGearDrive)
            << MotDisplayBle::kGearStateShift;
        packet.flags |= static_cast<uint16_t>(MotDisplayBle::kDriveModeEco)
            << MotDisplayBle::kDriveModeShift;
        packet.flags |= static_cast<uint16_t>(MotDisplayBle::kLightBit1)
            << MotDisplayBle::kLightStateShift;
        const uint32_t indicatorPhase = elapsed % 30U;
        if (indicatorPhase >= 10U && indicatorPhase < 15U)
            packet.flags |= MotDisplayBle::kLeftIndicatorActive;
        if (indicatorPhase >= 23U && indicatorPhase < 28U)
            packet.flags |= MotDisplayBle::kRightIndicatorActive;
    } else {
        packet.speedDeciKmh = 0;
        packet.flags |= static_cast<uint16_t>(MotDisplayBle::kGearNeutral)
            << MotDisplayBle::kGearStateShift;
        if (active == Scene::Park) packet.flags |= MotDisplayBle::kParkingBrakeActive;
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::ExtendedTelemetryV1 makeExtended(uint32_t nowMs)
{
    MotDisplayBle::ExtendedTelemetryV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++extendedSequence;
    const Scene active = effectiveScene(nowMs);
    const uint32_t elapsed = effectiveElapsedSeconds(nowMs);
    packet.flags = MotDisplayBle::kBatteryValuesValid | MotDisplayBle::kSohValid |
        MotDisplayBle::kCellDeltaValid | MotDisplayBle::kJourneyValid |
        MotDisplayBle::kJourneyConsumptionValid | MotDisplayBle::kRegenPeakValid;
    packet.sohHundredths = 9650;
    packet.packVoltageDeciV = active == Scene::Charge ? 574 : 538;
    packet.packCurrentDeciA = active == Scene::Charge ? -67 : 156;
    packet.cellDeltaMv = 9;
    packet.journeyDistanceDeciKm = static_cast<uint16_t>(48U + elapsed * 2U);
    packet.journeyDurationMinutes = static_cast<uint16_t>(12U + elapsed / 60U);
    packet.journeyConsumptionDeciKwhPer100Km = 91;
    packet.regenPeakDeciKw = 48;
    if (active == Scene::Charge) {
        packet.flags |= MotDisplayBle::kChargeValid | MotDisplayBle::kChargeEnergyValid |
            MotDisplayBle::kChargeTargetValid | MotDisplayBle::kChargeRemainingValid;
        packet.chargePowerDeciKw = 36;
        packet.chargeEnergyWh = static_cast<uint16_t>(1800U + elapsed * 55U);
        packet.chargeTargetSocPercent = 90;
        packet.chargeRemainingMinutes = static_cast<uint16_t>(max<int32_t>(1, 42 - elapsed / 2));
    }
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::StatusV1 makeStatus()
{
    MotDisplayBle::StatusV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.sequence = ++statusSequence;
    packet.flags2 = MotDisplayBle::kAccessPointActive;
    packet.wifiRssi = 0;
    strlcpy(packet.wifi1Name, "Demo Hub", sizeof(packet.wifi1Name));
    strlcpy(packet.ipAddress, "192.168.4.1", sizeof(packet.ipAddress));
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::PresentationConfigV1 makePresentation()
{
    MotDisplayBle::PresentationConfigV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.language = presentationLanguage;
    packet.unitSystem = presentationUnits;
    packet.revision = presentationRevision;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::ChargeSummaryV1 makeChargeSummary()
{
    MotDisplayBle::ChargeSummaryV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kChargeSummaryValid | MotDisplayBle::kChargeSummarySocValid |
        MotDisplayBle::kChargeSummaryEnergyValid | MotDisplayBle::kChargeSummaryDurationValid;
    packet.sequence = ++chargeSequence;
    packet.startSocPercent = 28;
    packet.endSocPercent = 90;
    packet.durationMinutes = 126;
    packet.energyChargedWh = 10800;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::JourneyAltitudeV1 makeAltitude(uint32_t nowMs)
{
    MotDisplayBle::JourneyAltitudeV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kJourneyAltitudeValid |
        MotDisplayBle::kJourneyElevationGainValid;
    packet.sequence = ++altitudeSequence;
    const uint32_t elapsed = effectiveElapsedSeconds(nowMs);
    packet.altitudeMeters = static_cast<int16_t>(408 + static_cast<int32_t>(elapsed % 32U));
    packet.ascentMeters = static_cast<uint16_t>(34U + elapsed / 6U);
    packet.descentMeters = static_cast<uint16_t>(18U + elapsed / 9U);
    packet.sourceAgeMs = 0;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::LocationV1 makeLocation(uint32_t nowMs)
{
    MotDisplayBle::LocationV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kLocationFixValid | MotDisplayBle::kLocationAltitudeValid;
    packet.sequence = ++locationSequence;
    const int32_t step = static_cast<int32_t>(effectiveElapsedSeconds(nowMs) % 100U);
    packet.latitudeMicrodegrees = 47205000 + step * 3;
    packet.longitudeMicrodegrees = 7858000 + step * 4;
    packet.altitudeMeters = static_cast<int16_t>(408 + step / 4);
    packet.sourceAgeMs = 0;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::VehicleBoardNetworkV1 makeBoard(uint32_t nowMs)
{
    MotDisplayBle::VehicleBoardNetworkV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kTyreFrontLeftValid |
        MotDisplayBle::kTyreFrontRightValid | MotDisplayBle::kTyreRearLeftValid |
        MotDisplayBle::kTyreRearRightValid | MotDisplayBle::kBoardVoltageValid |
        MotDisplayBle::kBoardVoltageBoundsValid | MotDisplayBle::kBoardVoltageHistoryValid;
    packet.sequence = ++boardSequence;
    const uint32_t elapsed = effectiveElapsedSeconds(nowMs);
    packet.tyrePressureKpa[0] = 190;
    packet.tyrePressureKpa[1] = 192;
    packet.tyrePressureKpa[2] = 188;
    packet.tyrePressureKpa[3] = (elapsed % 70U) > 52U ? 168 : 191;
    packet.voltageCentiV = effectiveScene(nowMs) == Scene::Charge ? 1376 : 1264;
    packet.minimumCentiV = 1218;
    packet.maximumCentiV = 1381;
    packet.historyCount = MotDisplayBle::kBoardVoltageHistorySamples;
    packet.historyCadenceMinutes = 2;
    for (size_t i = 0; i < MotDisplayBle::kBoardVoltageHistorySamples; ++i)
        packet.historyCentiV[i] = static_cast<uint16_t>(1220U + i * 12U + (i % 3U) * 7U);
    packet.sourceAgeSeconds = 0;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::VehicleBoardTemperatureV1 makeTemperature(uint32_t nowMs)
{
    MotDisplayBle::VehicleBoardTemperatureV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kBoardTemperatureValid | MotDisplayBle::kBoardTemperatureBm6;
    packet.sequence = ++temperatureSequence;
    packet.temperatureDeciC = static_cast<int16_t>(224 + effectiveElapsedSeconds(nowMs) % 12U);
    packet.sourceAgeSeconds = 0;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::SoftwareVersionsV1 makeSoftware()
{
    MotDisplayBle::SoftwareVersionsV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kVcuSoftwareVersionValid |
        MotDisplayBle::kIpcSoftwareVersionValid | MotDisplayBle::kBduSoftwareVersionValid;
    packet.sequence = ++softwareSequence;
    packet.vcuMajor = 2; packet.vcuMinor = 4; packet.vcuBuild = 126;
    packet.ipcMajor = 1; packet.ipcMinor = 3; packet.ipcPatch = 0;
    packet.bduMajor = 1; packet.bduMinor = 7; packet.bduPatch = 2;
    MotDisplayBle::seal(packet);
    return packet;
}

MotDisplayBle::RangeEstimateV1 makeRange(uint32_t nowMs)
{
    MotDisplayBle::RangeEstimateV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.flags = MotDisplayBle::kRangeEstimateValid |
        MotDisplayBle::kRangeEstimateCloudProfile;
    packet.sequence = ++rangeSequence;
    packet.rangeToTargetKm = effectiveScene(nowMs) == Scene::Charge ? 96 : 82;
    packet.targetSocPercent = effectiveScene(nowMs) == Scene::Charge ? 90 : 20;
    packet.confidencePercent = 88;
    packet.profileAgeSeconds = 15;
    MotDisplayBle::seal(packet);
    return packet;
}

template <typename Packet>
void publish(BLECharacteristic *characteristic, Packet &packet, bool notify)
{
    characteristic->setValue(reinterpret_cast<uint8_t *>(&packet), sizeof(packet));
    if (notify && connectedDisplays > 0)
        characteristic->notify();
}

class ServerCallbacks final : public BLEServerCallbacks {
    void onConnect(BLEServer *server) override
    {
        // Bluedroid invokes this callback before getConnectedCount() exposes
        // the new peer, so count the connection event itself.
        if (connectedDisplays < kMaximumDisplays) ++connectedDisplays;
        Serial.printf("BLE display connected (%u/%u)\n",
                      connectedDisplays, kMaximumDisplays);
        // Bluedroid stops legacy advertising after a connection. Resume it
        // explicitly until the exhibition hub has both intended displays.
        if (connectedDisplays < kMaximumDisplays) {
            delay(80);
            server->startAdvertising();
            Serial.println("BLE advertising resumed for second display");
        }
    }

    void onDisconnect(BLEServer *server) override
    {
        if (connectedDisplays > 0) --connectedDisplays;
        server->startAdvertising();
        Serial.printf("BLE display disconnected (%u/%u); advertising resumed\n",
                      connectedDisplays, kMaximumDisplays);
    }
};

class PresentationCallbacks final : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *characteristic) override
    {
        const String value = characteristic->getValue();
        if (value.length() != sizeof(MotDisplayBle::PresentationConfigV1)) return;
        MotDisplayBle::PresentationConfigV1 packet{};
        memcpy(&packet, value.c_str(), sizeof(packet));
        if (!MotDisplayBle::valid(packet) || packet.language > MotDisplayBle::kLanguageItalian ||
            packet.unitSystem > MotDisplayBle::kUnitsUk) return;
        presentationLanguage = packet.language;
        presentationUnits = packet.unitSystem;
        ++presentationRevision;
        auto applied = makePresentation();
        publish(presentationCharacteristic, applied, true);
    }
};

bool requireWebAuth()
{
    if (web.authenticate(kWebUser, kWebPassword)) return true;
    web.requestAuthentication();
    return false;
}

void setScene(Scene next)
{
    scene = next;
    sceneStartedMs = millis();
    Serial.printf("Demo scene: %s\n", sceneName(scene));
}

void handleRoot()
{
    if (!requireWebAuth()) return;
    String html = "<!doctype html><meta name='viewport' content='width=device-width'>"
        "<style>body{font:16px system-ui;max-width:42rem;margin:2rem auto;padding:0 1rem}"
        "button{font:inherit;padding:.7rem 1rem;margin:.25rem}</style>"
        "<h1>MOT Display Demo Hub</h1><p>Version " MOT_DEMO_HUB_VERSION "</p><p>Scene: <b>";
    html += sceneName(scene);
    html += "</b><br>Display: <b>";
    html += String(connectedDisplays) + "/" + String(kMaximumDisplays);
    html += "</b></p><form method='post' action='/scene'>"
        "<button name='mode' value='auto'>Automatic cycle</button>"
        "<button name='mode' value='drive'>Drive</button>"
        "<button name='mode' value='charge'>Charge</button>"
        "<button name='mode' value='park'>Park</button></form>"
        "<p>AP: ";
    html += kApSsid;
    html += " · 192.168.4.1</p>";
    web.send(200, "text/html; charset=utf-8", html);
}

void handleScene()
{
    if (!requireWebAuth()) return;
    const String mode = web.arg("mode");
    if (mode == "drive") setScene(Scene::Drive);
    else if (mode == "charge") setScene(Scene::Charge);
    else if (mode == "park") setScene(Scene::Park);
    else setScene(Scene::Auto);
    web.sendHeader("Location", "/");
    web.send(303);
}

void setupWeb()
{
    WiFi.mode(WIFI_AP);
    WiFi.softAP(kApSsid, kApPassword);
    web.on("/", HTTP_GET, handleRoot);
    web.on("/scene", HTTP_POST, handleScene);
    web.onNotFound([] { web.send(404, "text/plain", "Not found"); });
    web.begin();
    Serial.printf("AP %s ready at %s\n", kApSsid, WiFi.softAPIP().toString().c_str());
}

void setupBle()
{
    const uint64_t mac = ESP.getEfuseMac();
    char name[25];
    snprintf(name, sizeof(name), "MOT-DEMO-%04X", static_cast<unsigned>(mac & 0xFFFFU));
    BLEDevice::init(name);
    BLEDevice::setMTU(517);
    auto *security = new BLESecurity();
    security->setCapability(ESP_IO_CAP_NONE);
    security->setAuthenticationMode(true, false, true);
    bleServer = BLEDevice::createServer();
    bleServer->setCallbacks(new ServerCallbacks());
    BLEService *service = bleServer->createService(
        BLEUUID(String(MotDisplayBle::kServiceUuid)), 64);
    auto characteristic = [&](const char *uuid, uint32_t properties) {
        BLECharacteristic *result = service->createCharacteristic(uuid, properties);
        return result;
    };
    telemetryCharacteristic = characteristic(MotDisplayBle::kTelemetryUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    statusCharacteristic = characteristic(MotDisplayBle::kStatusUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    BLECharacteristic *capabilitiesCharacteristic = characteristic(
        MotDisplayBle::kCapabilitiesUuid, BLECharacteristic::PROPERTY_READ);
    extendedCharacteristic = characteristic(MotDisplayBle::kExtendedTelemetryUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    drivingCharacteristic = characteristic(MotDisplayBle::kDrivingStatusUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    presentationCharacteristic = characteristic(MotDisplayBle::kPresentationConfigUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE |
            BLECharacteristic::PROPERTY_NOTIFY);
    chargeCharacteristic = characteristic(MotDisplayBle::kChargeSummaryUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    altitudeCharacteristic = characteristic(MotDisplayBle::kJourneyAltitudeUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    locationCharacteristic = characteristic(MotDisplayBle::kLocationUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    boardCharacteristic = characteristic(MotDisplayBle::kVehicleBoardNetworkUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    temperatureCharacteristic = characteristic(MotDisplayBle::kVehicleBoardTemperatureUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    softwareCharacteristic = characteristic(MotDisplayBle::kSoftwareVersionsUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    rangeCharacteristic = characteristic(MotDisplayBle::kRangeEstimateUuid,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    BLECharacteristic *identityCharacteristic = characteristic(
        MotDisplayBle::kDisplayIdentityUuid, BLECharacteristic::PROPERTY_WRITE);

    BLECharacteristic *readCharacteristics[] = {
        telemetryCharacteristic, statusCharacteristic, capabilitiesCharacteristic,
        extendedCharacteristic, drivingCharacteristic, presentationCharacteristic,
        chargeCharacteristic, altitudeCharacteristic, locationCharacteristic,
        boardCharacteristic, temperatureCharacteristic, softwareCharacteristic,
        rangeCharacteristic,
    };
    for (auto *item : readCharacteristics)
        item->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    presentationCharacteristic->setAccessPermissions(
        ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED);
    identityCharacteristic->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
    presentationCharacteristic->setCallbacks(new PresentationCallbacks());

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
        MotDisplayBle::kJourneyAltitudeV1Feature | MotDisplayBle::kLocationV1Feature |
        MotDisplayBle::kVehicleBoardNetworkV1Feature |
        MotDisplayBle::kSoftwareVersionsV1Feature | MotDisplayBle::kRangeEstimateV1Feature |
        MotDisplayBle::kDisplayIdentityV1Feature;
    MotDisplayBle::seal(capabilities);
    capabilitiesCharacteristic->setValue(reinterpret_cast<uint8_t *>(&capabilities),
                                         sizeof(capabilities));

    const uint32_t now = millis();
    auto telemetry = makeTelemetry(now); publish(telemetryCharacteristic, telemetry, false);
    auto status = makeStatus(); publish(statusCharacteristic, status, false);
    auto extended = makeExtended(now); publish(extendedCharacteristic, extended, false);
    auto driving = makeDriving(now); publish(drivingCharacteristic, driving, false);
    auto presentation = makePresentation(); publish(presentationCharacteristic, presentation, false);
    auto charge = makeChargeSummary(); publish(chargeCharacteristic, charge, false);
    auto altitude = makeAltitude(now); publish(altitudeCharacteristic, altitude, false);
    auto location = makeLocation(now); publish(locationCharacteristic, location, false);
    auto board = makeBoard(now); publish(boardCharacteristic, board, false);
    auto temperature = makeTemperature(now); publish(temperatureCharacteristic, temperature, false);
    auto software = makeSoftware(); publish(softwareCharacteristic, software, false);
    auto range = makeRange(now); publish(rangeCharacteristic, range, false);

    service->start();
    BLEAdvertising *advertising = BLEDevice::getAdvertising();
    advertising->addServiceUUID(MotDisplayBle::kServiceUuid);
    advertising->setScanResponse(true);
    BLEDevice::startAdvertising();
    Serial.printf("BLE advertising as %s\n", name);
}

void publishDemo()
{
    const uint32_t now = millis();
    if (now - lastFastPublishMs >= kFastPublishMs) {
        lastFastPublishMs = now;
        auto telemetry = makeTelemetry(now); publish(telemetryCharacteristic, telemetry, true);
        auto driving = makeDriving(now); publish(drivingCharacteristic, driving, true);
    }
    // The displays read the optional vehicle-board record in a round-robin
    // poll. Refresh its value more often than that poll and do not emit an
    // unused notification; this avoids BLE bursts that previously delayed an
    // occasional pressure read long enough for the UI freshness gate to blink.
    if (now - lastBoardPublishMs >= kBoardPublishMs) {
        lastBoardPublishMs = now;
        auto board = makeBoard(now); publish(boardCharacteristic, board, false);
    }
    if (now - lastSlowPublishMs >= kSlowPublishMs) {
        lastSlowPublishMs = now;
        auto status = makeStatus(); publish(statusCharacteristic, status, true);
        auto extended = makeExtended(now); publish(extendedCharacteristic, extended, true);
        auto charge = makeChargeSummary(); publish(chargeCharacteristic, charge, false);
        auto altitude = makeAltitude(now); publish(altitudeCharacteristic, altitude, false);
        auto location = makeLocation(now); publish(locationCharacteristic, location, false);
        auto temperature = makeTemperature(now); publish(temperatureCharacteristic, temperature, false);
        auto software = makeSoftware(); publish(softwareCharacteristic, software, false);
        auto range = makeRange(now); publish(rangeCharacteristic, range, false);
    }
}
}  // namespace

void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.printf("\nMOT Display Demo Hub %s\n", MOT_DEMO_HUB_VERSION);
    sceneStartedMs = millis();
    setupWeb();
    setupBle();
}

void loop()
{
    web.handleClient();
    publishDemo();
    delay(2);
}
