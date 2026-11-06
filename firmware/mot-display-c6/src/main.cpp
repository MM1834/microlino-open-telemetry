#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Preferences.h>
#include <cmath>

#include "mot_data_source.h"
#include "mot_ble_client.h"
#include "mot_gesture.h"
#include "telemetry/telemetry.h"
#include "dualeye_fun_assets.h"

namespace {

constexpr int kLcdDc = 19;
constexpr int kLcdCs = 10;
constexpr int kLcdSck = 11;
constexpr int kLcdMosi = 21;
constexpr int kLcdReset = 20;
constexpr int kLcdBacklight = 7;
constexpr char kFirmwareVersion[] = "MOT-DISPLAY-1.2.0-RC16";
constexpr char kFirmwareTarget[] = "waveshare-esp32-c6-lcd-128";

constexpr int kScreenSize = 240;
constexpr int kCenter = kScreenSize / 2;
constexpr uint32_t kFrameIntervalMs = 200;
constexpr uint32_t kPairingResetNoticeMs = 2000;
constexpr uint32_t kPairingConfirmationWindowMs = 10000;
constexpr uint32_t kPageReturnMs = 15000;
constexpr uint32_t kStatusPageReturnMs = 30000;
constexpr uint32_t kOrientationSampleDelayMs = 600;
constexpr uint32_t kOrientationSampleDurationMs = 1000;
constexpr uint32_t kStartupImageMs = 1000;
constexpr int32_t kOrientationMinimumPlanarRaw = 2800;
constexpr int32_t kOrientationMaximumFaceRaw = 2200;
constexpr float kOrientationMinimumDominance = 1.35F;
constexpr float kOrientationMaximumStdDevRaw = 260.0F;

constexpr uint16_t kBackground = RGB565_BLACK;
constexpr uint16_t kForeground = RGB565_WHITE;
constexpr uint16_t kMuted = 0x7BEF;
constexpr uint16_t kTrack = 0x18E3;
constexpr uint16_t kConsumption = 0xFBE0;
constexpr uint16_t kRegen = 0x07F3;
constexpr uint16_t kCharging = 0x051F;
constexpr uint16_t kWarning = 0xFFE0;
constexpr uint16_t kAlarm = 0xF800;

Arduino_DataBus *bus = new Arduino_HWSPI(kLcdDc, kLcdCs, kLcdSck, kLcdMosi);
Arduino_GFX *panel = new Arduino_GC9A01(bus, kLcdReset, 0, true);
Arduino_Canvas *canvas = new Arduino_Canvas(kScreenSize, kScreenSize, panel);
Arduino_GFX *graphics = canvas;
Preferences uiPreferences;

struct StartupOrientationState {
  uint32_t startedMs = 0;
  uint32_t lastSequence = 0;
  uint16_t samples = 0;
  int64_t sumX = 0;
  int64_t sumY = 0;
  int64_t sumZ = 0;
  int64_t sumX2 = 0;
  int64_t sumY2 = 0;
  int64_t sumZ2 = 0;
  bool complete = false;
};

StartupOrientationState startupOrientation;
uint8_t displayRotation = 0;

enum class FlowState : uint8_t {
  Ready,
  Consumption,
  Regeneration,
  Charging,
};

struct MotDisplaySample {
  float powerKw;
  uint8_t socPercent;
  uint16_t rangeToTargetKm;
  uint8_t targetSocPercent;
  FlowState state;
  bool powerValid;
  bool socValid;
  bool rangeValid;
};

enum class DisplayPage : uint8_t {
  Power, Battery, Journey, Position, Charging, VehicleBoard, SoftwareVersions,
  AdapterStatus, MotImage
};
DisplayPage activePage = DisplayPage::Power;
bool chargingHome = false;
uint32_t lastPageSelectionMs = 0;
uint32_t pairingResetNoticeUntilMs = 0;
bool pairingConfirmationPending = false;
uint32_t pairingConfirmationUntilMs = 0;
MotGestureEvent pairingConfirmationDirection = MotGestureEvent::None;
uint32_t startupSplashStartedMs = 0;
uint8_t startupSplashPhase = 0;
bool startupSplashActive = true;

float sampleStdDev(int64_t sum, int64_t sumSquares, uint16_t count) {
  if (count < 2) return INFINITY;
  const float mean = static_cast<float>(sum) / count;
  const float variance = max(0.0F,
      static_cast<float>(sumSquares) / count - mean * mean);
  return sqrtf(variance);
}

void applyDisplayRotation(uint8_t rotation, bool persist) {
  rotation &= 0x03U;
  if (rotation == displayRotation && !persist) return;
  displayRotation = rotation;
  canvas->setRotation(displayRotation);
  graphics->fillScreen(kBackground);
  canvas->flush();
  if (persist) uiPreferences.putUChar("rotation", displayRotation);
  Serial.printf("Display orientation: %u degrees%s\n",
                static_cast<unsigned>(displayRotation) * 90U,
                persist ? " (saved)" : " (restored)");
}

void sampleStartupOrientation(uint32_t nowMs) {
  if (startupOrientation.complete || !motGestureAvailable()) return;
  const uint32_t ageMs = nowMs - startupOrientation.startedMs;
  if (ageMs < kOrientationSampleDelayMs) return;

  MotGravitySample gravity{};
  if (motGestureLatestGravity(gravity) &&
      gravity.sequence != startupOrientation.lastSequence) {
    startupOrientation.lastSequence = gravity.sequence;
    ++startupOrientation.samples;
    startupOrientation.sumX += gravity.x;
    startupOrientation.sumY += gravity.y;
    startupOrientation.sumZ += gravity.z;
    startupOrientation.sumX2 += static_cast<int32_t>(gravity.x) * gravity.x;
    startupOrientation.sumY2 += static_cast<int32_t>(gravity.y) * gravity.y;
    startupOrientation.sumZ2 += static_cast<int32_t>(gravity.z) * gravity.z;
  }

  if (ageMs < kOrientationSampleDelayMs + kOrientationSampleDurationMs) return;
  startupOrientation.complete = true;
  if (startupOrientation.samples < 25) {
    Serial.printf("Display orientation: retained, only %u IMU samples\n",
                  startupOrientation.samples);
    return;
  }

  const float meanX = static_cast<float>(startupOrientation.sumX) /
      startupOrientation.samples;
  const float meanY = static_cast<float>(startupOrientation.sumY) /
      startupOrientation.samples;
  const float meanZ = static_cast<float>(startupOrientation.sumZ) /
      startupOrientation.samples;
  const float absX = fabsf(meanX);
  const float absY = fabsf(meanY);
  const float planar = sqrtf(meanX * meanX + meanY * meanY);
  const float stdX = sampleStdDev(startupOrientation.sumX,
      startupOrientation.sumX2, startupOrientation.samples);
  const float stdY = sampleStdDev(startupOrientation.sumY,
      startupOrientation.sumY2, startupOrientation.samples);
  const float stdZ = sampleStdDev(startupOrientation.sumZ,
      startupOrientation.sumZ2, startupOrientation.samples);
  const float dominant = max(absX, absY);
  const float secondary = min(absX, absY);
  const bool upright = planar >= kOrientationMinimumPlanarRaw &&
      fabsf(meanZ) <= kOrientationMaximumFaceRaw;
  const bool cardinal = secondary < 1.0F ||
      dominant / secondary >= kOrientationMinimumDominance;
  const bool stable = max(max(stdX, stdY), stdZ) <=
      kOrientationMaximumStdDevRaw;

  Serial.printf("Display orientation sample: n=%u xyz=%.0f/%.0f/%.0f "
                "std=%.0f/%.0f/%.0f\n",
                startupOrientation.samples, meanX, meanY, meanZ,
                stdX, stdY, stdZ);
  if (!upright || !cardinal || !stable) {
    Serial.printf("Display orientation: retained (%s%s%s)\n",
                  upright ? "" : "flat ", cardinal ? "" : "diagonal ",
                  stable ? "" : "moving");
    return;
  }

  // Calibrated on the Waveshare C6 1.28-B: USB down is +X, a clockwise
  // quarter-turn (USB left) is -Y. Canvas rotation is the counter-rotation
  // required to keep the UI upright in that physical mounting orientation.
  uint8_t detectedRotation = 0;
  if (absX >= absY) detectedRotation = meanX >= 0.0F ? 0 : 2;
  else detectedRotation = meanY >= 0.0F ? 1 : 3;
  applyDisplayRotation(detectedRotation, detectedRotation != displayRotation);
}

void printCentered(const String &text, int16_t y, uint8_t size, uint16_t color) {
  graphics->setTextSize(size);
  graphics->setTextColor(color, kBackground);
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  graphics->getTextBounds(text, 0, y, &x1, &y1, &width, &height);
  graphics->setCursor((kScreenSize - static_cast<int>(width)) / 2, y);
  graphics->print(text);
}

void printCenteredInHalf(const String &text, bool rightHalf, int16_t y,
                         uint8_t size, uint16_t color) {
  graphics->setTextSize(size);
  graphics->setTextColor(color, kBackground);
  int16_t x1 = 0;
  int16_t y1 = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  graphics->getTextBounds(text, 0, y, &x1, &y1, &width, &height);
  const int16_t center = rightHalf ? 180 : 60;
  graphics->setCursor(center - static_cast<int16_t>(width) / 2, y);
  graphics->print(text);
}

uint16_t stateColor(FlowState state) {
  switch (state) {
    case FlowState::Consumption:
      return kConsumption;
    case FlowState::Regeneration:
      return kRegen;
    case FlowState::Charging:
      return kCharging;
    case FlowState::Ready:
    default:
      return kMuted;
  }
}

const char *stateLabel(FlowState state) {
  switch (state) {
    case FlowState::Consumption:
      return "VERBRAUCH";
    case FlowState::Regeneration:
      return "REKUPERATION";
    case FlowState::Charging:
      return "LADEN";
    case FlowState::Ready:
    default:
      return "BEREIT";
  }
}

void drawRing(float magnitudeKw, uint16_t color) {
  constexpr int kSegments = 45;
  constexpr float kStartDegrees = 135.0F;
  constexpr float kSweepDegrees = 270.0F;
  constexpr float kMaximumKw = 25.0F;
  const int activeSegments = static_cast<int>(roundf(
      constrain(magnitudeKw, 0.0F, kMaximumKw) / kMaximumKw * kSegments));

  for (int index = 0; index < kSegments; ++index) {
    const float degrees = kStartDegrees +
        (kSweepDegrees * static_cast<float>(index) / static_cast<float>(kSegments - 1));
    const float radians = degrees * PI / 180.0F;
    const int16_t xOuter = kCenter + static_cast<int16_t>(cosf(radians) * 113.0F);
    const int16_t yOuter = kCenter + static_cast<int16_t>(sinf(radians) * 113.0F);
    const int16_t xInner = kCenter + static_cast<int16_t>(cosf(radians) * 103.0F);
    const int16_t yInner = kCenter + static_cast<int16_t>(sinf(radians) * 103.0F);
    graphics->drawLine(xInner, yInner, xOuter, yOuter,
                       index < activeSegments ? color : kTrack);
    graphics->drawLine(xInner + 1, yInner, xOuter + 1, yOuter,
                       index < activeSegments ? color : kTrack);
  }
}

void drawIndicators(const MotDisplayBle::DrivingStatusV1 &driving) {
  if (!(driving.flags & MotDisplayBle::kIndicatorStateValid)) return;
  if (driving.flags & MotDisplayBle::kLeftIndicatorActive) {
    graphics->fillTriangle(19, 108, 37, 96, 37, 120, kConsumption);
    graphics->fillRect(36, 103, 15, 11, kConsumption);
  }
  if (driving.flags & MotDisplayBle::kRightIndicatorActive) {
    graphics->fillTriangle(221, 108, 203, 96, 203, 120, kConsumption);
    graphics->fillRect(189, 103, 15, 11, kConsumption);
  }
}

void drawParkingBrake(const MotDisplayBle::DrivingStatusV1 &driving) {
  if (!(driving.flags & MotDisplayBle::kSafetyStateValid) ||
      !(driving.flags & MotDisplayBle::kParkingBrakeActive)) return;
  graphics->drawCircle(57, 51, 13, kAlarm);
  graphics->drawCircle(57, 51, 12, kAlarm);
  graphics->setTextSize(2);
  graphics->setTextColor(kAlarm, kBackground);
  graphics->setCursor(51, 44);
  graphics->print("P");
}

void drawDrivingCandidates(const MotDisplayBle::DrivingStatusV1 &driving) {
  if (!(driving.flags & MotDisplayBle::kCandidateStatesValid)) return;
  const uint8_t gearState = static_cast<uint8_t>(
      (driving.flags & MotDisplayBle::kGearStateMask) >> MotDisplayBle::kGearStateShift);
  if (gearState != MotDisplayBle::kGearUnknown) {
    const char gear = gearState == MotDisplayBle::kGearDrive ? 'D' :
        gearState == MotDisplayBle::kGearReverse ? 'R' : 'N';
    graphics->setTextSize(3);
    graphics->setTextColor(kForeground, kBackground);
    graphics->setCursor(174, 44);
    graphics->print(gear);
  }
  const uint8_t lightState = static_cast<uint8_t>(
      (driving.flags & MotDisplayBle::kLightStateMask) >> MotDisplayBle::kLightStateShift);
  if (lightState != MotDisplayBle::kLightOff) {
    graphics->setTextSize(1);
    graphics->setTextColor(kWarning, kBackground);
    graphics->setCursor(24, 82);
    graphics->print(lightState == MotDisplayBle::kLightBit1 ? "LICHT 0" :
                    lightState == MotDisplayBle::kLightBit2 ? "LICHT 2" : "LICHT 0+2");
  }
  const uint8_t driveMode = static_cast<uint8_t>(
      (driving.flags & MotDisplayBle::kDriveModeMask) >> MotDisplayBle::kDriveModeShift);
  if (driveMode == MotDisplayBle::kDriveModeSport ||
      driveMode == MotDisplayBle::kDriveModeEco) {
    printCentered(driveMode == MotDisplayBle::kDriveModeSport ? "SPORT" : "ECO", 207, 1,
                  driveMode == MotDisplayBle::kDriveModeSport ? kConsumption : kRegen);
  }
}

bool drawWarnings(const MotDisplayBle::DrivingStatusV1 &driving) {
  if (!(driving.flags & MotDisplayBle::kSafetyStateValid)) return false;
  const uint16_t warningFlags = MotDisplayBle::kWarning90Active |
      MotDisplayBle::kWarningHblAhActive | MotDisplayBle::kDrivetrainWarningYellow;
  if (!(driving.flags & warningFlags)) return false;
  int16_t y = 158;
  if (driving.flags & MotDisplayBle::kWarning90Active) {
    printCentered("! WARNUNG 90", y, 1, kWarning);
    y += 18;
  }
  if (driving.flags & MotDisplayBle::kWarningHblAhActive) {
    printCentered("! HBL / AH", y, 1, kWarning);
    y += 18;
  }
  if (driving.flags & MotDisplayBle::kDrivetrainWarningYellow) {
    printCentered("! ANTRIEB GELB", y, 1, kWarning);
  }
  return true;
}

void render(const MotDisplaySample &sample) {
  MotDisplayBle::DrivingStatusV1 driving{};
  uint32_t drivingAgeMs = 0;
  const bool drivingFresh = motDataSourceLatestDriving(driving, drivingAgeMs);
  const bool speedValid = drivingFresh &&
      (driving.flags & MotDisplayBle::kDrivingSpeedValid);
  const uint16_t accent = sample.powerValid ? stateColor(sample.state) : kMuted;
  graphics->fillScreen(kBackground);
  drawRing(fabsf(sample.powerKw), accent);
  if (drivingFresh) {
    drawIndicators(driving);
    drawParkingBrake(driving);
  }
  if (drivingFresh) drawDrivingCandidates(driving);

  printCentered(sample.socValid ? "SOC " + String(sample.socPercent) + "%" : "SOC --", 25, 2,
                kForeground);

  // Keep the BLE contract canonical (energy into the battery is negative), but
  // present charger output as a positive magnitude. Driving regeneration keeps
  // its negative sign so it remains distinct from traction consumption.
  const float displayedPowerKw = sample.state == FlowState::Charging
      ? fabsf(sample.powerKw) : sample.powerKw;
  char power[16];
  if (sample.powerValid) snprintf(power, sizeof(power), "%+.1f", displayedPowerKw);
  else strlcpy(power, "--.-", sizeof(power));
  const String speed = speedValid
      ? String(static_cast<unsigned>(lroundf(driving.speedDeciKmh / 10.0F))) : "--";
  printCentered(speed, 53, 5, speedValid ? kForeground : kMuted);
  printCentered("km/h", 96, 2, speedValid ? kForeground : kMuted);
  printCentered(String(power) + " kW", 128, 2, accent);

  if (!(drivingFresh && drawWarnings(driving))) {
    const String range = sample.rangeValid && sample.rangeToTargetKm < UINT16_MAX
        ? String(sample.rangeToTargetKm) + " km bis " + String(sample.targetSocPercent) + "%"
        : "-- km bis --%";
    printCentered(range, 158, 1, kForeground);
    const String footer = sample.powerValid ? stateLabel(sample.state) : motDataSourceStatus();
    // Long BLE states such as "SUCHE GEKOPPELTES MOT" exceed the round
    // 240-pixel viewport at size 2. Keep the normal driving labels prominent,
    // but fit diagnostic connection text without clipping the circular edge.
    printCentered(footer, 184, footer.length() > 16 ? 1 : 2, accent);
  }
  canvas->flush();
}

String boundedName(const char *value, const char *fallback) {
  if (!value || !value[0]) return fallback;
  String name(value);
  if (name.length() > 14) name = name.substring(0, 14);
  return name;
}

void renderAdapterStatus() {
  if (motDataSourceStandalone()) {
    graphics->fillScreen(kBackground);
    graphics->drawCircle(kCenter, kCenter, 113, kRegen);
    graphics->drawCircle(kCenter, kCenter, 112, kRegen);
    printCentered("STANDALONE CAN", 27, 2, kForeground);
    printCentered(motDataSourceStatus(), 62, 2,
                  motDataSourceCanFrames() ? kRegen : kMuted);
    printCentered("FRAMES", 96, 1, kMuted);
    printCentered(String(motDataSourceCanFrames()), 113, 2, kForeground);
    const bool freshDisplay = telemetry.display.valid &&
        millis() - telemetry.display.lastUpdateMs <= 2500U;
    printCentered(freshDisplay && isfinite(telemetry.display.odometerKm)
                      ? "ODO " + String(telemetry.display.odometerKm, 0) + " km"
                      : "ODO -- km", 150, 2, freshDisplay ? kForeground : kMuted);
    printCentered("BLE DEAKTIVIERT", 180, 1, kMuted);
    printCentered("NEUSTART = QUELLE PRUEFEN", 211, 1, kMuted);
    canvas->flush();
    return;
  }
  MotDisplayBle::StatusV1 status{};
  uint32_t ageMs = 0;
  const bool valid = motDataSourceLatestStatus(status, ageMs);
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, valid ? kCharging : kTrack);
  graphics->drawCircle(kCenter, kCenter, 112, valid ? kCharging : kTrack);
  printCentered("MOT STATUS", 25, 2, kForeground);
  if (!valid) {
    printCentered("WARTE AUF", 91, 2, kMuted);
    printCentered("STATUSDATEN", 116, 2, kMuted);
    const String bleStatus = motDataSourceStatus();
    const uint8_t bleStatusSize = bleStatus.length() > 16 ? 1 : 2;
    printCentered(bleStatus, bleStatusSize == 1 ? 180 : 174, bleStatusSize, kMuted);
    printCentered(motGestureAvailable() ? "3s DREHEN = KOPPELN" : "IMU NICHT BEREIT",
                  211, 1, kMuted);
    canvas->flush();
    return;
  }

  const bool wifi1Configured = status.flags & MotDisplayBle::kWifi1Configured;
  const bool wifi2Configured = status.flags & MotDisplayBle::kWifi2Configured;
  const bool wifi1Active = status.flags & MotDisplayBle::kWifi1Active;
  const bool wifi2Active = status.flags & MotDisplayBle::kWifi2Active;
  const bool online = status.flags & MotDisplayBle::kNetworkOnline;
  const bool awsEnabled = status.flags & MotDisplayBle::kAwsEnabled;
  const bool awsConnected = status.flags & MotDisplayBle::kAwsConnected;
  const bool awsRecentlyHealthy = status.flags2 & MotDisplayBle::kAwsRecentlyHealthy;
  const bool awsCredentials = status.flags & MotDisplayBle::kAwsCredentialsReady;
  const bool apActive = status.flags2 & MotDisplayBle::kAccessPointActive;

  printCentered("WIFI 1  " + boundedName(status.wifi1Name, "--"), 55, 2,
                wifi1Active ? kRegen : (wifi1Configured ? kForeground : kMuted));
  printCentered(wifi1Active && online ? "AKTIV  " + String(status.wifiRssi) + " dBm" :
                (wifi1Configured ? "BEREIT, NICHT AKTIV" : "NICHT GESETZT"), 76, 1,
                wifi1Active && online ? kRegen : kMuted);
  printCentered("WIFI 2  " + boundedName(status.wifi2Name, "--"), 100, 2,
                wifi2Active ? kRegen : (wifi2Configured ? kForeground : kMuted));
  printCentered(wifi2Active && online ? "AKTIV  " + String(status.wifiRssi) + " dBm" :
                (wifi2Configured ? "BEREIT, NICHT AKTIV" : "NICHT GESETZT"), 121, 1,
                wifi2Active && online ? kRegen : kMuted);
  const bool ipAvailable = online || apActive;
  printCentered(ipAvailable ? String(apActive && !online ? "AP IP  " : "IP  ") + status.ipAddress :
                "IP  --", 143, 1, ipAvailable ? kForeground : kMuted);
  printCentered(apActive ? "SETUP-AP AKTIV" : "SETUP-AP AUS", 158, 1,
                apActive ? kConsumption : kMuted);
  printCentered("AWS CLOUD", 176, 2, kForeground);
  const char *awsLabel = !awsEnabled ? "AUS" : !online ? "KEIN NETZ" :
      awsConnected ? "VERBUNDEN" : awsRecentlyHealthy ? "ZULETZT OK" :
      awsCredentials ? "GETRENNT" : "NICHT KONFIG.";
  printCentered(awsLabel, 197, 1,
                (awsConnected || awsRecentlyHealthy) ? kRegen :
                (awsEnabled ? kConsumption : kMuted));
  printCentered(motGestureAvailable() ? "3s DREHEN = KOPPELN" : "IMU NICHT BEREIT",
                213, 1, kMuted);
  canvas->flush();
}

bool latestExtended(MotDisplayBle::ExtendedTelemetryV1 &packet) {
  uint32_t ageMs = 0;
  return motDataSourceLatestExtended(packet, ageMs);
}

void renderBattery() {
  MotDisplayBle::ExtendedTelemetryV1 packet{};
  const bool valid = latestExtended(packet);
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, valid ? kRegen : kTrack);
  graphics->drawCircle(kCenter, kCenter, 112, valid ? kRegen : kTrack);
  printCentered("TRAKTIONSBATTERIE", 27, 1, kForeground);
  const bool battery = valid && (packet.flags & MotDisplayBle::kBatteryValuesValid);
  const bool soh = valid && (packet.flags & MotDisplayBle::kSohValid);
  const bool delta = valid && (packet.flags & MotDisplayBle::kCellDeltaValid);
  printCentered(soh ? "SOH " + String(packet.sohHundredths / 100.0f, 1) + "%" : "SOH --", 55, 2,
                soh ? kRegen : kMuted);
  printCentered(battery ? "PACK " + String(packet.packVoltageDeciV / 10.0f, 1) + " V" : "PACK -- V",
                91, 2, battery ? kForeground : kMuted);
  printCentered(battery ? "STROM " + String(packet.packCurrentDeciA / 10.0f, 1) + " A" : "STROM -- A",
                124, 2, battery ? kForeground : kMuted);
  printCentered(delta ? "ZELLDIFFERENZ" : "ZELLDIFFERENZ --", 159, 1, delta ? kForeground : kMuted);
  printCentered(delta ? String(packet.cellDeltaMv) + " mV" : "-- mV", 177, 2,
                delta ? kConsumption : kMuted);
  printCentered("DREHEN = SEITE", 211, 1, kMuted);
  canvas->flush();
}

String durationText(uint16_t minutes) {
  if (minutes < 60) return String(minutes) + " min";
  return String(minutes / 60) + "h " + String(minutes % 60) + "min";
}

void renderJourney() {
  MotDisplayBle::ExtendedTelemetryV1 packet{};
  const bool valid = latestExtended(packet);
  const bool journey = valid && (packet.flags & MotDisplayBle::kJourneyValid);
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, journey ? kConsumption : kTrack);
  graphics->drawCircle(kCenter, kCenter, 112, journey ? kConsumption : kTrack);
  printCentered("AKTUELLE FAHRT", 27, 1, kForeground);
  printCentered(journey ? String(packet.journeyDistanceDeciKm / 10.0f, 1) + " km" : "-- km",
                55, 3, journey ? kForeground : kMuted);
  printCentered(journey ? durationText(packet.journeyDurationMinutes) : "-- min", 96, 2,
                journey ? kForeground : kMuted);
  const bool consumption = journey && (packet.flags & MotDisplayBle::kJourneyConsumptionValid);
  printCentered(consumption ? String(packet.journeyConsumptionDeciKwhPer100Km / 10.0f, 1) + " kWh/100" : "-- kWh/100",
                130, 2, consumption ? kConsumption : kMuted);
  const bool peak = journey && (packet.flags & MotDisplayBle::kRegenPeakValid);
  printCentered("REKU MAX", 165, 1, peak ? kRegen : kMuted);
  printCentered(peak ? String(packet.regenPeakDeciKw / 10.0f, 1) + " kW" : "-- kW", 182, 2,
                peak ? kRegen : kMuted);
  printCentered("DREHEN = SEITE", 211, 1, kMuted);
  canvas->flush();
}

void renderPosition() {
  MotDisplayBle::LocationV1 location{};
  MotDisplayBle::JourneyAltitudeV1 journey{};
  uint32_t locationAge = 0;
  uint32_t journeyAge = 0;
  const bool haveLocation = motBleClientLatestLocation(location, locationAge);
  const bool fix = haveLocation && (location.flags & MotDisplayBle::kLocationFixValid);
  const bool altitude = haveLocation && (location.flags & MotDisplayBle::kLocationAltitudeValid);
  const bool elevation = motBleClientLatestJourneyAltitude(journey, journeyAge) &&
      (journey.flags & MotDisplayBle::kJourneyElevationGainValid);
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, fix ? kCharging : kTrack);
  graphics->drawCircle(kCenter, kCenter, 112, fix ? kCharging : kTrack);
  printCentered("POSITION", 27, 2, kForeground);
  printCentered(altitude ? "HOEHE " + String(location.altitudeMeters) + " m" : "HOEHE -- m",
                61, 2, altitude ? kForeground : kMuted);
  printCentered(elevation ? "+" + String(journey.ascentMeters) + " / -" +
                String(journey.descentMeters) + " m" : "+-- / --- m", 91, 1,
                elevation ? kRegen : kMuted);
  printCentered(fix ? "LAT " + String(location.latitudeMicrodegrees / 1000000.0, 5) : "LAT --",
                126, 1, fix ? kForeground : kMuted);
  printCentered(fix ? "LON " + String(location.longitudeMicrodegrees / 1000000.0, 5) : "LON --",
                149, 1, fix ? kForeground : kMuted);
  printCentered(fix ? "GPS FIX" : "GPS --", 181, 2, fix ? kRegen : kMuted);
  printCentered("DREHEN = SEITE", 211, 1, kMuted);
  canvas->flush();
}

void renderCharging(const MotDisplaySample &sample) {
  if (motDataSourceStandalone()) {
    graphics->fillScreen(kBackground);
    graphics->drawCircle(kCenter, kCenter, 113, kCharging);
    graphics->drawCircle(kCenter, kCenter, 112, kCharging);
    printCentered("LADEN", 35, 2, kForeground);
    graphics->drawRect(48, 72, 144, 22, kCharging);
    graphics->fillRect(53, 77, 134, 12, kCharging);
    printCentered("LADEVORGANG", 111, 2, kCharging);
    printCentered(sample.socValid ? "SOC " + String(sample.socPercent) + "%" : "SOC --%",
                  147, 3, sample.socValid ? kForeground : kMuted);
    printCentered("DREHEN = SEITE", 211, 1, kMuted);
    canvas->flush();
    return;
  }
  MotDisplayBle::ExtendedTelemetryV1 packet{};
  const bool valid = latestExtended(packet);
  const bool charging = valid && (packet.flags & MotDisplayBle::kChargeValid);
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, charging ? kCharging : kTrack);
  graphics->drawCircle(kCenter, kCenter, 112, charging ? kCharging : kTrack);
  printCentered("LADEN", 27, 2, kForeground);
  printCentered(charging ? String(packet.chargePowerDeciKw / 10.0f, 1) + " kW" : "-- kW",
                59, 3, charging ? kCharging : kMuted);
  printCentered(sample.socValid ? "SOC " + String(sample.socPercent) + "%" : "SOC --%",
                96, 2, sample.socValid ? kForeground : kMuted);
  const bool target = valid && (packet.flags & MotDisplayBle::kChargeTargetValid);
  printCentered(target ? "ZIEL " + String(packet.chargeTargetSocPercent) + "%" : "ZIEL --%",
                122, 2, target ? kForeground : kMuted);
  const bool remaining = valid && (packet.flags & MotDisplayBle::kChargeRemainingValid);
  printCentered(remaining ? "RESTZEIT " + durationText(packet.chargeRemainingMinutes)
                          : "RESTZEIT --",
                148, 1, remaining ? kForeground : kMuted);
  const bool energy = valid && (packet.flags & MotDisplayBle::kChargeEnergyValid);
  printCentered("GELADEN", 169, 1, energy ? kForeground : kMuted);
  printCentered(energy ? String(packet.chargeEnergyWh / 1000.0f, 2) + " kWh" : "-- kWh",
                186, 2, energy ? kRegen : kMuted);
  printCentered("DREHEN = SEITE", 215, 1, kMuted);
  canvas->flush();
}

uint16_t tyrePressureColor(const MotDisplayBle::VehicleBoardNetworkV1 &packet,
                           uint16_t flag, uint8_t index) {
  if (!(packet.flags & flag)) return kMuted;
  const uint16_t value = packet.tyrePressureKpa[index];
  if (value <= MotDisplayBle::kTyreLowAlarmKpa) return kAlarm;
  if (value > MotDisplayBle::kTyreHighWarningKpa) return kWarning;
  return kRegen;
}

void renderVehicleBoard() {
  MotDisplayBle::VehicleBoardNetworkV1 packet{};
  uint32_t ageMs = 0;
  const bool fresh = motDataSourceLatestVehicleBoardNetwork(packet, ageMs);
  auto pressure = [&](uint16_t flag, uint8_t index) -> String {
    static constexpr uint16_t staleFlags[] = {
        MotDisplayBle::kTyreFrontLeftStale, MotDisplayBle::kTyreFrontRightStale,
        MotDisplayBle::kTyreRearLeftStale, MotDisplayBle::kTyreRearRightStale,
    };
    if (!fresh || !(packet.flags & flag)) return String("--");
    return String(packet.tyrePressureKpa[index] / 100.0f, 2) +
        ((packet.flags & staleFlags[index]) ? "*" : "");
  };
  auto pressureColor = [&](uint16_t flag, uint8_t index) -> uint16_t {
    return fresh ? tyrePressureColor(packet, flag, index) : kMuted;
  };

  bool anyTyre = false;
  bool tyreAlarm = false;
  bool tyreWarning = false;
  static constexpr uint16_t tyreFlags[] = {
      MotDisplayBle::kTyreFrontLeftValid, MotDisplayBle::kTyreFrontRightValid,
      MotDisplayBle::kTyreRearLeftValid, MotDisplayBle::kTyreRearRightValid,
  };
  for (uint8_t index = 0; index < 4; ++index) {
    if (!fresh || !(packet.flags & tyreFlags[index])) continue;
    anyTyre = true;
    tyreAlarm |= packet.tyrePressureKpa[index] <= MotDisplayBle::kTyreLowAlarmKpa;
    tyreWarning |= packet.tyrePressureKpa[index] > MotDisplayBle::kTyreHighWarningKpa;
  }

  const bool voltage = fresh && (packet.flags & MotDisplayBle::kBoardVoltageValid);
  const bool voltageStale = voltage && (packet.flags & MotDisplayBle::kBoardVoltageStale);
  const bool bounds = fresh && (packet.flags & MotDisplayBle::kBoardVoltageBoundsValid);
  const bool voltageAlarm = voltage && !voltageStale && (packet.flags &
      (MotDisplayBle::kBoardVoltageLowAlarm | MotDisplayBle::kBoardVoltageHighAlarm));
  const bool voltageWarning = voltage && !voltageStale && (packet.flags &
      (MotDisplayBle::kBoardVoltageLowWarning | MotDisplayBle::kBoardVoltageHighWarning));
  const uint16_t ringColor = (tyreAlarm || voltageAlarm) ? kAlarm
      : (tyreWarning || voltageWarning) ? kWarning
      : (anyTyre || voltage) ? kRegen : kTrack;

  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, ringColor);
  graphics->drawCircle(kCenter, kCenter, 112, ringColor);
  printCentered("REIFENDRUCK & 12 V", 25, 1, kForeground);
  printCenteredInHalf("VL " + pressure(tyreFlags[0], 0), false, 51, 1,
                      pressureColor(tyreFlags[0], 0));
  printCenteredInHalf("VR " + pressure(tyreFlags[1], 1), true, 51, 1,
                      pressureColor(tyreFlags[1], 1));
  printCenteredInHalf("HL " + pressure(tyreFlags[2], 2), false, 71, 1,
                      pressureColor(tyreFlags[2], 2));
  printCenteredInHalf("HR " + pressure(tyreFlags[3], 3), true, 71, 1,
                      pressureColor(tyreFlags[3], 3));
  const bool anyStale = fresh && (packet.flags &
      (MotDisplayBle::kTyreFrontLeftStale | MotDisplayBle::kTyreFrontRightStale |
       MotDisplayBle::kTyreRearLeftStale | MotDisplayBle::kTyreRearRightStale));
  printCentered(anyStale ? "bar  * letzter Wert" : "bar", 91, 1, kMuted);

  const uint16_t voltageColor = voltageAlarm ? kAlarm
      : voltageWarning ? kWarning : voltage ? kRegen : kMuted;
  printCentered(voltage ? String(packet.voltageCentiV / 100.0f, 2) + " V" : "-- V",
                113, 3, voltageColor);
  const String voltageState = voltageAlarm ? "12 V ALARM"
      : voltageWarning ? "12 V PRUEFEN" : voltage ? "12 V OK" : "12 V --";
  printCentered(voltageState, 145, 1, voltageColor);
  printCentered(bounds ? "MIN " + String(packet.minimumCentiV / 100.0f, 2) +
      "  MAX " + String(packet.maximumCentiV / 100.0f, 2) : "MIN --  MAX --",
      164, 1, bounds ? kForeground : kMuted);
  printCentered("DREHEN = SEITE", 211, 1, kMuted);
  canvas->flush();
}

void renderMotImage() {
  graphics->draw16bitRGBBitmap(0, 0,
      const_cast<uint16_t *>(kDualEyeMotVector), kScreenSize, kScreenSize);
  canvas->flush();
}

void renderStartupImage(const uint16_t *pixels) {
  graphics->draw16bitRGBBitmap(0, 0, const_cast<uint16_t *>(pixels),
                               kScreenSize, kScreenSize);
  canvas->flush();
}

String semanticVersion(uint8_t major, uint8_t minor, uint16_t patch) {
  return String(major) + "." + String(minor) + "." + String(patch);
}

void renderSoftwareVersions() {
  MotDisplayBle::SoftwareVersionsV1 packet{};
  uint32_t ageMs = 0;
  const bool valid = motDataSourceLatestSoftwareVersions(packet, ageMs);
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, valid ? kRegen : kTrack);
  graphics->drawCircle(kCenter, kCenter, 112, valid ? kRegen : kTrack);
  printCentered("SOFTWARE-VERSIONEN", 28, 1, kForeground);
  const bool vcu = valid && (packet.flags & MotDisplayBle::kVcuSoftwareVersionValid);
  const bool ipc = valid && (packet.flags & MotDisplayBle::kIpcSoftwareVersionValid);
  const bool bdu = valid && (packet.flags & MotDisplayBle::kBduSoftwareVersionValid);
  printCentered("VCU", 59, 1, vcu ? kForeground : kMuted);
  printCentered(vcu ? semanticVersion(packet.vcuMajor, packet.vcuMinor, packet.vcuBuild) : "--",
                76, 2, vcu ? kRegen : kMuted);
  printCentered("IPC", 111, 1, ipc ? kForeground : kMuted);
  printCentered(ipc ? semanticVersion(packet.ipcMajor, packet.ipcMinor, packet.ipcPatch) : "--",
                128, 2, ipc ? kForeground : kMuted);
  printCentered("BDU", 163, 1, bdu ? kForeground : kMuted);
  printCentered(bdu ? semanticVersion(packet.bduMajor, packet.bduMinor, packet.bduPatch) : "--",
                180, 2, bdu ? kForeground : kMuted);
  printCentered("PASSIV EMPFANGEN", 211, 1, kMuted);
  canvas->flush();
}

DisplayPage homePage() {
  return chargingHome ? DisplayPage::Charging : DisplayPage::Power;
}

DisplayPage nextPage(DisplayPage page) {
  if (chargingHome) {
    switch (page) {
      case DisplayPage::Charging: return DisplayPage::Battery;
      case DisplayPage::Battery: return DisplayPage::Journey;
      case DisplayPage::Journey: return DisplayPage::Position;
      case DisplayPage::Position: return DisplayPage::VehicleBoard;
      case DisplayPage::VehicleBoard: return DisplayPage::SoftwareVersions;
      case DisplayPage::SoftwareVersions: return DisplayPage::AdapterStatus;
      case DisplayPage::AdapterStatus: return DisplayPage::MotImage;
      case DisplayPage::MotImage: return DisplayPage::Power;
      case DisplayPage::Power: return DisplayPage::Charging;
    }
  } else {
    switch (page) {
      case DisplayPage::Power: return DisplayPage::Journey;
      case DisplayPage::Journey: return DisplayPage::Position;
      case DisplayPage::Position: return DisplayPage::Battery;
      case DisplayPage::Battery: return DisplayPage::Charging;
      case DisplayPage::Charging: return DisplayPage::VehicleBoard;
      case DisplayPage::VehicleBoard: return DisplayPage::SoftwareVersions;
      case DisplayPage::SoftwareVersions: return DisplayPage::AdapterStatus;
      case DisplayPage::AdapterStatus: return DisplayPage::MotImage;
      case DisplayPage::MotImage: return DisplayPage::Power;
    }
  }
  return homePage();
}

const char *pageName(DisplayPage page) {
  switch (page) {
    case DisplayPage::Power: return "power";
    case DisplayPage::Battery: return "battery";
    case DisplayPage::Journey: return "journey";
    case DisplayPage::Position: return "position";
    case DisplayPage::Charging: return "charging";
    case DisplayPage::VehicleBoard: return "vehicle-board";
    case DisplayPage::SoftwareVersions: return "software-versions";
    case DisplayPage::AdapterStatus: return "status";
    case DisplayPage::MotImage: return "mot-image";
  }
  return "unknown";
}

void renderPairingResetNotice() {
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, kCharging);
  graphics->drawCircle(kCenter, kCenter, 112, kCharging);
  printCentered("MOT DISPLAY", 47, 2, kForeground);
  printCentered("ZUORDNUNG", 91, 2, kCharging);
  printCentered("GELOESCHT", 116, 2, kCharging);
  printCentered("NEU KOPPELN", 157, 2, kForeground);
  printCentered("SUCHE MOT ...", 188, 1, kMuted);
  canvas->flush();
}

void renderPairingConfirmation() {
  graphics->fillScreen(kBackground);
  graphics->drawCircle(kCenter, kCenter, 113, kConsumption);
  graphics->drawCircle(kCenter, kCenter, 112, kConsumption);
  printCentered("NEU KOPPELN?", 55, 2, kForeground);
  printCentered("ZUR MITTE", 103, 2, kMuted);
  printCentered("3s GEGENRICHTUNG", 137, 2, kConsumption);
  printCentered("ABBRUCH NACH 10s", 183, 1, kMuted);
  canvas->flush();
}

MotDisplaySample liveSample() {
  MotDisplayBle::TelemetryV1 packet{};
  uint32_t receivedAgeMs = 0;
  if (!motDataSourceLatest(packet, receivedAgeMs)) {
    return MotDisplaySample{0.0F, 0, UINT16_MAX, 0, FlowState::Ready, false, false, false};
  }

  MotDisplaySample sample{};
  sample.powerKw = packet.powerDeciKw / 10.0F;
  sample.socPercent = packet.socPercent;
  sample.rangeToTargetKm = packet.rangeToTargetKm >= 0
      ? static_cast<uint16_t>(packet.rangeToTargetKm) : UINT16_MAX;
  sample.targetSocPercent = packet.targetSocPercent;
  sample.powerValid = (packet.flags & MotDisplayBle::kDataValid) != 0;
  sample.socValid = (packet.flags & MotDisplayBle::kSocValid) != 0;
  sample.rangeValid = sample.socValid && (packet.flags & MotDisplayBle::kRangeValid) != 0;
  const uint8_t flowFlags = packet.flags & (MotDisplayBle::kCharging |
      MotDisplayBle::kRegenerating | MotDisplayBle::kConsuming);
  if (flowFlags && (flowFlags & (flowFlags - 1U))) sample.powerValid = false;
  if (flowFlags == MotDisplayBle::kCharging) sample.state = FlowState::Charging;
  else if (flowFlags == MotDisplayBle::kRegenerating) sample.state = FlowState::Regeneration;
  else if (flowFlags == MotDisplayBle::kConsuming) sample.state = FlowState::Consumption;
  else sample.state = FlowState::Ready;
  return sample;
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println();
  Serial.printf("MOT Display C6 %s\n", kFirmwareVersion);
  Serial.printf("Heap before display: %u bytes\n", ESP.getFreeHeap());

  pinMode(kLcdBacklight, OUTPUT);
  digitalWrite(kLcdBacklight, LOW);

  uiPreferences.begin("mot-ui-128", false);
  displayRotation = uiPreferences.getUChar("rotation", 0) & 0x03U;
  canvas->setRotation(displayRotation);

  if (!canvas->begin(80000000UL)) {
    Serial.println("ERROR: GC9A01 initialization failed");
    return;
  }

  graphics->fillScreen(kBackground);
  canvas->flush();
  digitalWrite(kLcdBacklight, HIGH);
  Serial.printf("Display orientation: %u degrees (restored)\n",
                static_cast<unsigned>(displayRotation) * 90U);
  Serial.printf("Display ready: %dx%d, free heap: %u bytes\n",
                graphics->width(), graphics->height(), ESP.getFreeHeap());
  motBleClientSetIdentity(kFirmwareTarget, kFirmwareVersion);
  motDataSourceSetup();
  motGestureSetup();
  startupOrientation.startedMs = millis();
  startupSplashStartedMs = millis();
  Serial.printf("Data source ready: %s, free heap: %u bytes\n",
                motDataSourceStandalone() ? "standalone-can" : "ble",
                ESP.getFreeHeap());
}

void loop() {
  motDataSourceLoop();
  const uint32_t nowMs = millis();
  if (startupSplashActive) {
    motGesturePoll(false);
    sampleStartupOrientation(nowMs);
    const uint32_t splashAgeMs = nowMs - startupSplashStartedMs;
    const uint8_t phase = splashAgeMs < kStartupImageMs ? 1U : 2U;
    if (phase != startupSplashPhase) {
      startupSplashPhase = phase;
      renderStartupImage(phase == 1U ? kDualEyeMicrolinoPhoto : kDualEyeMotVector);
    }
    if (splashAgeMs < 2U * kStartupImageMs) {
      delay(5);
      return;
    }
    startupSplashActive = false;
  }
  const MotDisplaySample currentSample = liveSample();
  if (currentSample.powerValid) {
    const bool nowCharging = currentSample.state == FlowState::Charging;
    if (nowCharging != chargingHome) {
      chargingHome = nowCharging;
      activePage = homePage();
      lastPageSelectionMs = nowMs;
    }
  }

  if (pairingConfirmationPending &&
      static_cast<int32_t>(pairingConfirmationUntilMs - nowMs) <= 0) {
    pairingConfirmationPending = false;
    pairingConfirmationDirection = MotGestureEvent::None;
  }

  const bool pairingGestureContext = !motDataSourceStandalone() &&
      activePage == DisplayPage::AdapterStatus;
  const MotGestureEvent gesture = motGesturePoll(pairingGestureContext);
  sampleStartupOrientation(nowMs);
  const bool serviceGesture = gesture == MotGestureEvent::ServiceTiltLeft ||
      gesture == MotGestureEvent::ServiceTiltRight;
  const MotGestureEvent serviceDirection = gesture == MotGestureEvent::ServiceTiltRight
      ? MotGestureEvent::TiltRight : MotGestureEvent::TiltLeft;
  if (pairingGestureContext && !pairingConfirmationPending && serviceGesture) {
    pairingConfirmationPending = true;
    pairingConfirmationDirection = serviceDirection;
    pairingConfirmationUntilMs = nowMs + kPairingConfirmationWindowMs;
    lastPageSelectionMs = nowMs;
  } else if (pairingGestureContext && pairingConfirmationPending && serviceGesture &&
             serviceDirection != pairingConfirmationDirection) {
    pairingConfirmationPending = false;
    pairingConfirmationDirection = MotGestureEvent::None;
    motDataSourceForgetPairing();
    pairingResetNoticeUntilMs = nowMs + kPairingResetNoticeMs;
    lastPageSelectionMs = nowMs;
  } else if (gesture == MotGestureEvent::TiltRight) {
    pairingConfirmationPending = false;
    pairingConfirmationDirection = MotGestureEvent::None;
    activePage = nextPage(activePage);
    lastPageSelectionMs = nowMs;
  } else if (gesture == MotGestureEvent::TiltLeft) {
    pairingConfirmationPending = false;
    pairingConfirmationDirection = MotGestureEvent::None;
    // The order is cyclic; seven forward steps are one backward step.
    for (uint8_t step = 0; step < 7; ++step) activePage = nextPage(activePage);
    lastPageSelectionMs = nowMs;
  }

  const uint32_t pageReturnMs = activePage == DisplayPage::AdapterStatus
      ? kStatusPageReturnMs : kPageReturnMs;
  if (activePage != homePage() && nowMs - lastPageSelectionMs >= pageReturnMs) {
    pairingConfirmationPending = false;
    pairingConfirmationDirection = MotGestureEvent::None;
    activePage = homePage();
  }
  static uint32_t lastFrameMs = 0;
  if (nowMs - lastFrameMs < kFrameIntervalMs) {
    delay(5);
    return;
  }
  lastFrameMs = nowMs;
  if (static_cast<int32_t>(pairingResetNoticeUntilMs - nowMs) > 0) {
    renderPairingResetNotice();
  } else if (pairingConfirmationPending) {
    renderPairingConfirmation();
  } else if (activePage == DisplayPage::Power) render(currentSample);
  else if (activePage == DisplayPage::Battery) renderBattery();
  else if (activePage == DisplayPage::Journey) renderJourney();
  else if (activePage == DisplayPage::Position) renderPosition();
  else if (activePage == DisplayPage::Charging) renderCharging(currentSample);
  else if (activePage == DisplayPage::VehicleBoard) renderVehicleBoard();
  else if (activePage == DisplayPage::SoftwareVersions) renderSoftwareVersions();
  else if (activePage == DisplayPage::AdapterStatus) renderAdapterStatus();
  else renderMotImage();

  static uint32_t lastLogMs = 0;
  if (nowMs - lastLogMs >= 5000U) {
    lastLogMs = nowMs;
    MotDisplayBle::TelemetryV1 packet{};
    uint32_t packetAgeMs = 0;
    const bool packetFresh = motDataSourceLatest(packet, packetAgeMs);
    MotDisplayBle::StatusV1 status{};
    uint32_t statusAgeMs = 0;
    const bool statusFresh = motDataSourceLatestStatus(status, statusAgeMs);
    Serial.printf("display alive: uptime=%lus free_heap=%u source=%s packet=%s seq=%u age_ms=%lu flags=0x%02x status=%s status_seq=%u imu=%s page=%s can_frames=%lu\n",
                  nowMs / 1000U, ESP.getFreeHeap(), motDataSourceStatus(),
                  packetFresh ? "fresh" : "stale",
                  static_cast<unsigned>(packet.sequence),
                  static_cast<unsigned long>(packetAgeMs),
                  static_cast<unsigned>(packet.flags), statusFresh ? "fresh" : "stale",
                  static_cast<unsigned>(status.sequence),
                  motGestureAvailable() ? "ready" : "unavailable",
                  pageName(activePage),
                  static_cast<unsigned long>(motDataSourceCanFrames()));
  }
}
