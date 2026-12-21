#include <Arduino.h>
#include <ESP_I2S.h>
#include <lvgl.h>
#include <Preferences.h>
#include <Wire.h>
#include <cmath>

#include "Display_ST77916.h"
#include "I2C_Driver.h"
#include "TCA9554PWR.h"
#include "Touch_CST816.h"
#include "dualeye_fun_assets.h"
#include "mot_ble_client.h"

namespace {

#ifndef MOT_DISPLAY_FIRMWARE_VERSION
#define MOT_DISPLAY_FIRMWARE_VERSION "MOT-DISPLAY-1.85-0.4.1-PRE41"
#endif
constexpr char kFirmwareVersion[] = MOT_DISPLAY_FIRMWARE_VERSION;
constexpr char kFirmwareTarget[] = "waveshare-esp32-s3-touch-lcd-185c-v2";
constexpr uint32_t kRefreshMs = 200;
constexpr uint32_t kLongPressPairingMs = 3000;
// The touch controller can report a release one or two LVGL samples before the
// human-visible ten-second hold completes. Keep the UI promise at ten seconds,
// but accept the final 500 ms so a measured 9.95 s hold cannot fall through to
// the destructive three-second re-pair action.
constexpr uint32_t kLongPressOtaMs = 9500;
constexpr uint32_t kOrientationChangeHoldMs = 3000;
constexpr uint32_t kDrivingModeHoldMs = 5000;
constexpr uint32_t kSettingsUnlockMs = 1200;
constexpr uint32_t kPageReturnMs = 15000;
constexpr uint32_t kStatusPageReturnMs = 30000;
constexpr uint32_t kChargingDimMs = 120000;
constexpr uint8_t kNormalBacklight = 50;
constexpr uint8_t kDimBacklight = 5;
constexpr uint8_t kSideButtonPin = 0;
constexpr uint32_t kButtonDebounceMs = 35;
constexpr uint32_t kOverspeedDelayMs = 1500;
constexpr uint32_t kWarningBlinkMs = 300;
constexpr uint32_t kBeepRepeatMs = 1200;
constexpr uint32_t kAudioSampleRate = 24000;

constexpr uint32_t kBg = 0x080B0F;
constexpr uint32_t kFg = 0xF2F5F7;
constexpr uint32_t kMuted = 0x70808D;
constexpr uint32_t kTrack = 0x202A31;
constexpr uint32_t kConsumption = 0xFF9D22;
constexpr uint32_t kRegen = 0x20D9B5;
constexpr uint32_t kCharging = 0x2D8CFF;
constexpr uint32_t kWarning = 0xFFD447;
constexpr uint32_t kAlarm = 0xFF4949;

lv_display_t *display = nullptr;
lv_indev_t *touch = nullptr;
lv_obj_t *powerPage = nullptr;
lv_obj_t *statusPage = nullptr;
lv_obj_t *speedControlPage = nullptr;
lv_obj_t *batteryPage = nullptr;
lv_obj_t *journeyPage = nullptr;
lv_obj_t *chargingPage = nullptr;
lv_obj_t *settingsPage = nullptr;
lv_obj_t *motImagePage = nullptr;
lv_obj_t *startupPage = nullptr;
lv_obj_t *startupImage = nullptr;
lv_obj_t *powerArc = nullptr;
lv_obj_t *socLabel = nullptr;
lv_obj_t *speedLabel = nullptr;
lv_obj_t *powerLabel = nullptr;
lv_obj_t *rangeLabel = nullptr;
lv_obj_t *stateLabel = nullptr;
lv_obj_t *leftLabel = nullptr;
lv_obj_t *rightLabel = nullptr;
lv_obj_t *gearLabel = nullptr;
lv_obj_t *parkingLabel = nullptr;
lv_obj_t *lightLabel = nullptr;
lv_obj_t *modeLabel = nullptr;
lv_obj_t *warningLabel = nullptr;
lv_obj_t *standardAltitudeLabel = nullptr;
lv_obj_t *standardTripLabel = nullptr;
lv_obj_t *standardEfficiencyLabel = nullptr;
lv_obj_t *speedWarningRing = nullptr;
lv_obj_t *statusTitle = nullptr;
lv_obj_t *statusBody = nullptr;
lv_obj_t *statusWifi1 = nullptr;
lv_obj_t *statusWifi2 = nullptr;
lv_obj_t *statusNetwork = nullptr;
lv_obj_t *statusAws = nullptr;
lv_obj_t *statusPairingHint = nullptr;
lv_obj_t *statusOtaOverlay = nullptr;
lv_obj_t *statusOtaArc = nullptr;
lv_obj_t *statusOtaProgress = nullptr;
lv_obj_t *statusOtaMessage = nullptr;
lv_obj_t *settingsTitle = nullptr;
lv_obj_t *languageValue = nullptr;
lv_obj_t *unitsValue = nullptr;
lv_obj_t *sourceValue = nullptr;
lv_obj_t *settingsHint = nullptr;
lv_obj_t *speedControlTitle = nullptr;
lv_obj_t *speedControlLimit = nullptr;
lv_obj_t *speedControlMute = nullptr;
lv_obj_t *speedControlHint = nullptr;
lv_obj_t *batteryTitle = nullptr;
lv_obj_t *batteryBody = nullptr;
lv_obj_t *journeyTitle = nullptr;
lv_obj_t *journeyBody = nullptr;
lv_obj_t *journeyAltitude = nullptr;
lv_obj_t *positionPage = nullptr;
lv_obj_t *positionTitle = nullptr;
lv_obj_t *positionBody = nullptr;
lv_obj_t *chargingTitle = nullptr;
lv_obj_t *chargingBody = nullptr;
lv_obj_t *chargingSocArc = nullptr;
lv_obj_t *chargingPowerLabel = nullptr;
lv_obj_t *chargingSocLabel = nullptr;
lv_obj_t *chargingDetailLabel = nullptr;
lv_obj_t *settingsLockLabel = nullptr;
lv_obj_t *vehicleBoardPage = nullptr;
lv_obj_t *vehicleBoardTitle = nullptr;
lv_obj_t *vehicleBoardBody = nullptr;
lv_obj_t *softwareVersionsPage = nullptr;
lv_obj_t *softwareVersionsTitle = nullptr;
lv_obj_t *softwareVersionsBody = nullptr;
lv_obj_t *vehicleBoardChart = nullptr;
lv_chart_series_t *vehicleBoardSeries = nullptr;
enum class Page : uint8_t {
  Power, SpeedControl, Journey, Position, Battery, Charging, VehicleBoard, SoftwareVersions, Status, Settings, MotImage
};
Page currentPage = Page::Power;
uint32_t pairingResetNoticeUntilMs = 0;
bool chargingHome = false;
bool emergencyDriveMode = false;
bool settingsEditMode = false;
#ifdef MOT_DISPLAY_SD_EXPORT
constexpr uint32_t kRecorderHoldMs = 1500;
constexpr uint16_t kLanguageEndY = 126;
constexpr uint16_t kUnitsEndY = 174;
constexpr uint16_t kRecorderRowStartY = 222;
constexpr uint16_t kRecorderRowEndY = 295;
lv_obj_t *recorderSetting = nullptr;
lv_obj_t *sdSetting = nullptr;
lv_obj_t *recorderDot = nullptr;
lv_obj_t *recorderNotice = nullptr;
bool autoSdExport = false;
bool recorderTouch = false;
uint32_t recorderNoticeUntil = 0;
uint32_t recorderSettingTappedAt = 0;
#endif
uint32_t lastPageSelectionMs = 0;
uint8_t presentationLanguage = MotDisplayBle::kLanguageGerman;
uint8_t presentationUnits = MotDisplayBle::kUnitsMetric;
bool followAdapterConfig = true;
bool presentationConfigDirty = false;
uint16_t appliedAdapterRevision = 0;
bool adapterConfigApplied = false;
uint32_t lastConfigWriteMs = 0;
uint8_t speedLimitValue = 0;
bool speedWarningMuted = false;
bool speedWarningActive = false;
bool speedWarningCycleMuted = false;
uint32_t overspeedStartedMs = 0;
uint32_t lastBlinkMs = 0;
uint32_t lastBeepMs = 0;
bool warningRingVisible = false;
bool audioReady = false;
I2SClass audioI2s;
Preferences uiPreferences;
uint32_t pressedAtMs = 0;
uint16_t pressedX = 0;
uint16_t pressedY = 0;
bool touchWasPressed = false;
bool buttonWasPressed = false;
bool rawButtonWasPressed = false;
uint32_t buttonChangedMs = 0;
uint32_t buttonPressedAtMs = 0;
uint32_t lastRefreshMs = 0;
uint8_t physicalOrientation = 0;
uint8_t startupSplashPhase = 0;
uint32_t startupSplashStartedMs = 0;
bool backlightDimmed = false;
bool consumeWakeTouch = false;
bool chargingBacklightActive = false;
uint32_t chargingAwakeSinceMs = 0;

lv_color_t *drawBuffer1 = nullptr;
lv_color_t *drawBuffer2 = nullptr;
lv_color_t *rotationBuffer = nullptr;

lv_image_dsc_t microlinoPhotoDescriptor{};
lv_image_dsc_t motVectorDescriptor{};

constexpr float kKmToMiles = 0.621371192237334F;

void savePresentationPreferences() {
  uiPreferences.putUChar("language", presentationLanguage);
  uiPreferences.putUChar("units", presentationUnits);
  uiPreferences.putBool("followMot", followAdapterConfig);
  uiPreferences.putUChar("speedLimit", speedLimitValue);
  uiPreferences.putBool("speedMute", speedWarningMuted);
}

void applyDrivingModeLayout() {
  lv_obj_t *emergencyOnly[] = {
      socLabel, leftLabel, rightLabel, gearLabel, parkingLabel, lightLabel, modeLabel,
      warningLabel,
  };
  lv_obj_t *standardOnly[] = {
      standardAltitudeLabel, standardTripLabel, standardEfficiencyLabel,
  };
  for (lv_obj_t *object : emergencyOnly) {
    if (!object) continue;
    if (emergencyDriveMode) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_set_style_text_font(speedLabel, emergencyDriveMode
      ? &lv_font_montserrat_48 : &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_font(powerLabel, emergencyDriveMode
      ? &lv_font_montserrat_28 : &lv_font_montserrat_48, 0);
  lv_obj_align(speedLabel, LV_ALIGN_CENTER, 0, emergencyDriveMode ? -45 : 31);
  lv_obj_align(powerLabel, LV_ALIGN_CENTER, 0, emergencyDriveMode ? 31 : -45);
  lv_obj_set_size(speedWarningRing, emergencyDriveMode ? 166 : 154,
                  emergencyDriveMode ? 140 : 36);
  lv_obj_align(speedWarningRing, LV_ALIGN_CENTER, 0, emergencyDriveMode ? -45 : 31);
  for (lv_obj_t *object : standardOnly) {
    if (!object) continue;
    if (emergencyDriveMode) lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_align(rangeLabel, LV_ALIGN_CENTER, 0, emergencyDriveMode ? 65 : 62);
  lv_obj_align(stateLabel, LV_ALIGN_BOTTOM_MID, 0, emergencyDriveMode ? -18 : -16);
  lv_obj_align(modeLabel, LV_ALIGN_BOTTOM_MID, 0, -72);
  lv_obj_align(warningLabel, LV_ALIGN_BOTTOM_MID, 0, -43);
}

const char *languageCode() {
  static const char *codes[] = {"DEUTSCH", "ENGLISH", "FRANCAIS", "ITALIANO"};
  return codes[min<uint8_t>(presentationLanguage, 3)];
}

const char *textFor(const char *de, const char *en, const char *fr, const char *it) {
  switch (presentationLanguage) {
    case MotDisplayBle::kLanguageEnglish: return en;
    case MotDisplayBle::kLanguageFrench: return fr;
    case MotDisplayBle::kLanguageItalian: return it;
    default: return de;
  }
}

void loadPage(Page page) {
  if (page != Page::Settings) settingsEditMode = false;
  currentPage = page;
  lastPageSelectionMs = millis();
  lv_screen_load(page == Page::Power ? powerPage :
                 page == Page::SpeedControl ? speedControlPage :
                 page == Page::Journey ? journeyPage :
                 page == Page::Position ? positionPage :
                 page == Page::Battery ? batteryPage :
                 page == Page::Charging ? chargingPage :
                 page == Page::VehicleBoard ? vehicleBoardPage :
                 page == Page::SoftwareVersions ? softwareVersionsPage :
                 page == Page::Status ? statusPage :
                 page == Page::Settings ? settingsPage : motImagePage);
}

Page homePage() {
  return chargingHome ? Page::Charging : Page::Power;
}

void nextPage() {
  if (chargingHome) {
    loadPage(currentPage == Page::Charging ? Page::Battery :
             currentPage == Page::Battery ? Page::Journey :
             currentPage == Page::Journey ? Page::Position :
             currentPage == Page::Position ? Page::VehicleBoard :
             currentPage == Page::VehicleBoard ? Page::SoftwareVersions :
             currentPage == Page::SoftwareVersions ? Page::Status :
             currentPage == Page::Status ? Page::Settings :
             currentPage == Page::Settings ? Page::MotImage :
             currentPage == Page::MotImage ? Page::Power :
             currentPage == Page::Power ? Page::SpeedControl : Page::Charging);
    return;
  }
  loadPage(currentPage == Page::Power ? Page::SpeedControl :
           currentPage == Page::SpeedControl ? Page::Journey :
           currentPage == Page::Journey ? Page::Position :
           currentPage == Page::Position ? Page::Battery :
           currentPage == Page::Battery ? Page::Charging :
           currentPage == Page::Charging ? Page::VehicleBoard :
           currentPage == Page::VehicleBoard ? Page::SoftwareVersions :
           currentPage == Page::SoftwareVersions ? Page::Status :
           currentPage == Page::Status ? Page::Settings :
           currentPage == Page::Settings ? Page::MotImage : Page::Power);
}

bool codecWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(0x18);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission(true) == 0;
}

bool codecRead(uint8_t reg, uint8_t &value) {
  Wire.beginTransmission(0x18);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x18, 1) != 1) return false;
  value = Wire.read();
  return true;
}

bool initSpeedWarningAudio() {
  // ES8311 sequence for 24 kHz, 16-bit mono and 6.144 MHz MCLK. This mirrors
  // the official Waveshare V2 Arduino example while keeping the amplifier off.
  uint8_t reg = 0;
  if (!codecWrite(0x00, 0x1F)) return false;
  delay(20);
  if (!codecWrite(0x00, 0x00) || !codecWrite(0x00, 0x80) ||
      !codecWrite(0x01, 0x3F) || !codecRead(0x06, reg)) return false;
  if (!codecWrite(0x06, reg & ~0x20U) || !codecRead(0x02, reg)) return false;
  if (!codecWrite(0x02, reg & 0x07U) || !codecWrite(0x03, 0x10) ||
      !codecWrite(0x04, 0x10) || !codecWrite(0x05, 0x00) ||
      !codecRead(0x06, reg) || !codecWrite(0x06, (reg & 0xE0U) | 0x03U) ||
      !codecRead(0x07, reg) || !codecWrite(0x07, reg & 0xC0U) ||
      !codecWrite(0x08, 0xFF) || !codecRead(0x00, reg) ||
      !codecWrite(0x00, reg & 0xBFU) || !codecWrite(0x09, 0x0C) ||
      !codecWrite(0x0A, 0x0C) || !codecWrite(0x0D, 0x01) ||
      !codecWrite(0x0E, 0x02) || !codecWrite(0x12, 0x00) ||
      !codecWrite(0x13, 0x10) || !codecWrite(0x1C, 0x6A) ||
      !codecWrite(0x37, 0x08) || !codecWrite(0x32, 0x73)) return false;

  audioI2s.setPins(48, 38, 47, 39, 2);
  if (!audioI2s.begin(I2S_MODE_STD, kAudioSampleRate, I2S_DATA_BIT_WIDTH_16BIT,
                      I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) return false;
  pinMode(15, OUTPUT);
  digitalWrite(15, LOW);
  return true;
}

void playWarningBeep() {
  if (!audioReady || speedWarningMuted || speedWarningCycleMuted) return;
  constexpr size_t kSamples = kAudioSampleRate * 70U / 1000U;
  static int16_t samples[kSamples];
  constexpr float kStep = 2.0F * PI * 1100.0F / kAudioSampleRate;
  for (size_t i = 0; i < kSamples; ++i) {
    const float edge = min(1.0F, min(i / 120.0F, (kSamples - 1U - i) / 120.0F));
    samples[i] = static_cast<int16_t>(sinf(kStep * i) * 9000.0F * edge);
  }
  digitalWrite(15, HIGH);
  delay(5);  // NS4150B PA wake-up before the first I2S sample.
  audioI2s.write(reinterpret_cast<uint8_t *>(samples), sizeof(samples));
  int16_t silence[96]{};
  audioI2s.write(reinterpret_cast<uint8_t *>(silence), sizeof(silence));
  // ESP_I2S writes into a DMA queue. Keep PA_CTRL asserted until the queued
  // 70 ms warning pulse has physically reached the amplifier.
  delay(85);
  digitalWrite(15, LOW);
}

lv_obj_t *makeLabel(lv_obj_t *parent, const lv_font_t *font, uint32_t color,
                    lv_align_t align, int x, int y) {
  lv_obj_t *label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(label, align, x, y);
  return label;
}

lv_obj_t *makeChoice(lv_obj_t *parent, const char *text, int x, int y) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_set_size(box, 112, 54);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_style_radius(box, 18, 0);
  lv_obj_set_style_bg_color(box, lv_color_hex(kTrack), 0);
  lv_obj_set_style_border_color(box, lv_color_hex(kMuted), 0);
  lv_obj_set_style_border_width(box, 2, 0);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *label = makeLabel(box, &lv_font_montserrat_20, kFg, LV_ALIGN_CENTER, 0, 0);
  lv_label_set_text(label, text);
  return label;
}

void flushDisplay(lv_display_t *disp, const lv_area_t *area, uint8_t *pixels) {
  lv_area_t rotatedArea{};
  const lv_display_rotation_t rotation = lv_display_get_rotation(disp);
  if (rotation != LV_DISPLAY_ROTATION_0) {
    const int32_t width = lv_area_get_width(area);
    const int32_t height = lv_area_get_height(area);
    const lv_color_format_t format = lv_display_get_color_format(disp);
    const uint32_t widthStride = lv_draw_buf_width_to_stride(width, format);
    const uint32_t heightStride = lv_draw_buf_width_to_stride(height, format);
    lv_draw_sw_rotate(pixels, rotationBuffer, width, height, widthStride,
                      rotation == LV_DISPLAY_ROTATION_180 ? widthStride : heightStride,
                      rotation, format);
    pixels = reinterpret_cast<uint8_t *>(rotationBuffer);
    rotatedArea = *area;
    lv_display_rotate_area(disp, &rotatedArea);
    area = &rotatedArea;
  }
  LCD_addWindow(area->x1, area->y1, area->x2, area->y2,
                reinterpret_cast<uint16_t *>(pixels));
  lv_display_flush_ready(disp);
}

uint32_t lvTickMillis() {
  return millis();
}

void applyOrientation(uint8_t orientation, bool persist) {
  physicalOrientation = orientation & 0x03U;
  const uint8_t contentRotation = (4U - physicalOrientation) & 0x03U;
  lv_display_set_rotation(display, static_cast<lv_display_rotation_t>(contentRotation));
  if (persist) uiPreferences.putUChar("orientation", physicalOrientation);
  Serial.printf("1.85C: orientation=%u degrees\n",
                static_cast<unsigned>(physicalOrientation) * 90U);
}

void rotateTouchToLogical(uint16_t &x, uint16_t &y) {
  const int32_t width = lv_display_get_horizontal_resolution(display);
  const int32_t height = lv_display_get_vertical_resolution(display);
  int32_t logicalX = x;
  int32_t logicalY = y;
  const lv_display_rotation_t rotation = lv_display_get_rotation(display);
  if (rotation == LV_DISPLAY_ROTATION_180 || rotation == LV_DISPLAY_ROTATION_270) {
    logicalX = width - logicalX - 1;
    logicalY = height - logicalY - 1;
  }
  if (rotation == LV_DISPLAY_ROTATION_90 || rotation == LV_DISPLAY_ROTATION_270) {
    const int32_t originalY = logicalY;
    logicalY = logicalX;
    logicalX = height - originalY - 1;
  }
  x = static_cast<uint16_t>(logicalX);
  y = static_cast<uint16_t>(logicalY);
}

void handleNavigationAction(uint32_t durationMs) {
  if (motBleClientOtaRunning()) return;
  if (currentPage == Page::Status) {
    const bool otaAvailable = motBleClientOtaAvailable(kFirmwareTarget, kFirmwareVersion);
    if (durationMs >= kLongPressOtaMs) {
      if (!otaAvailable || !motBleClientStartOta(kFirmwareTarget, kFirmwareVersion))
        Serial.printf("Display OTA not started: %s\n", motBleClientOtaStatus());
      lastPageSelectionMs = millis();
      return;
    }
    // While an update is offered, a slightly short hold must never erase the
    // bond. The status hint advertises only the update action in this state.
    if (otaAvailable && durationMs >= kLongPressPairingMs) return;
    if (durationMs >= kLongPressPairingMs) {
      motBleClientForgetPairing();
      pairingResetNoticeUntilMs = millis() + 2500U;
      return;
    }
  }
  if (currentPage == Page::MotImage && durationMs >= kOrientationChangeHoldMs) {
    applyOrientation((physicalOrientation + 1U) & 0x03U, true);
    lastPageSelectionMs = millis();
    return;
  }
  if (currentPage == Page::Power && durationMs >= kDrivingModeHoldMs) {
    emergencyDriveMode = !emergencyDriveMode;
    uiPreferences.putBool("driveEmergency", emergencyDriveMode);
    applyDrivingModeLayout();
    lastPageSelectionMs = millis();
    return;
  }
  if (currentPage == Page::Power && speedWarningActive &&
      durationMs < kDrivingModeHoldMs) {
    if (!speedWarningMuted && !speedWarningCycleMuted) {
      speedWarningCycleMuted = true;
      lastPageSelectionMs = millis();
    } else {
      loadPage(Page::SpeedControl);
    }
    return;
  }
  if (currentPage == Page::Settings && durationMs >= kSettingsUnlockMs) {
    settingsEditMode = !settingsEditMode;
    lastPageSelectionMs = millis();
    return;
  }
  nextPage();
}

void handleSettingsTouch(uint16_t x, uint16_t y) {
#ifdef MOT_DISPLAY_SD_EXPORT
  if (y >= kRecorderRowStartY && y < kRecorderRowEndY) {
    if (x < 180) {
      recorderSettingTappedAt = millis();
      motBleClientCycleRecorderMode();
    } else {
      autoSdExport = !autoSdExport;
      uiPreferences.putBool("sdAuto", autoSdExport);
      motBleClientSetAutoSdExport(autoSdExport);
    }
    lastPageSelectionMs = millis();
    return;
  }
  constexpr uint16_t languageEnd = kLanguageEndY, unitsEnd = kUnitsEndY;
  constexpr uint16_t sourceEnd = kRecorderRowStartY;
#else
  (void)x;
  constexpr uint16_t languageEnd = 125, unitsEnd = 205, sourceEnd = 280;
#endif
  if (y < languageEnd) {
    presentationLanguage = static_cast<uint8_t>((presentationLanguage + 1U) % 4U);
    presentationConfigDirty = followAdapterConfig;
  } else if (y < unitsEnd) {
    presentationUnits = presentationUnits == MotDisplayBle::kUnitsMetric
        ? MotDisplayBle::kUnitsUk : MotDisplayBle::kUnitsMetric;
    presentationConfigDirty = followAdapterConfig;
  } else if (y < sourceEnd) {
    followAdapterConfig = !followAdapterConfig;
    presentationConfigDirty = followAdapterConfig;
  } else {
    loadPage(Page::Power);
  }
  savePresentationPreferences();
}

void handleSpeedControlTouch(uint16_t x, uint16_t y) {
  if (y < 80 || y >= 280) {
    nextPage();
    return;
  }
  if (y < 145) speedLimitValue = x < 180 ? 30 : 50;
  else if (y >= 145 && y < 210) speedLimitValue = x < 180 ? 60 : 80;
  else {
    if (x < 180) speedLimitValue = 0;
    else speedWarningMuted = !speedWarningMuted;
  }
  savePresentationPreferences();
  overspeedStartedMs = 0;
  warningRingVisible = false;
  lv_obj_add_flag(speedWarningRing, LV_OBJ_FLAG_HIDDEN);
  loadPage(Page::Power);
}

void readTouch(lv_indev_t *, lv_indev_data_t *data) {
  Touch_Read_Data();
  const bool pressed = touch_data.points != 0;
  if (pressed && backlightDimmed && !consumeWakeTouch) {
    Set_Backlight(kNormalBacklight);
    backlightDimmed = false;
    consumeWakeTouch = true;
    chargingAwakeSinceMs = millis();
  }
  if (consumeWakeTouch) {
    data->state = LV_INDEV_STATE_RELEASED;
    touchWasPressed = false;
    if (!pressed) consumeWakeTouch = false;
    touch_data.points = 0;
    touch_data.gesture = NONE;
    return;
  }
  if (pressed) {
    data->point.x = touch_data.x;
    data->point.y = touch_data.y;
    data->state = LV_INDEV_STATE_PRESSED;
    if (!touchWasPressed) {
      pressedAtMs = millis();
      if (currentPage == Page::Settings) lastPageSelectionMs = pressedAtMs;
      pressedX = touch_data.x;
      pressedY = touch_data.y;
      rotateTouchToLogical(pressedX, pressedY);
#ifdef MOT_DISPLAY_SD_EXPORT
      recorderTouch = currentPage == Page::Power &&
          pressedX >= 215 && pressedX <= 310 && pressedY >= 45 && pressedY <= 145;
#endif
      Serial.printf("Touch down: %u,%u\n", touch_data.x, touch_data.y);
    }
#ifdef MOT_DISPLAY_SD_EXPORT
    if (recorderTouch) {
      uint16_t x = touch_data.x, y = touch_data.y;
      rotateTouchToLogical(x, y);
      recorderTouch = abs(int(x) - int(pressedX)) <= 28 && abs(int(y) - int(pressedY)) <= 28;
    }
#endif
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
    if (touchWasPressed) {
      const uint32_t duration = millis() - pressedAtMs;
      Serial.printf("Touch up after %lu ms\n", static_cast<unsigned long>(duration));
      if (startupSplashPhase != 0) {
        // The one-second startup presentation is intentionally not interactive.
#ifdef MOT_DISPLAY_SD_EXPORT
      } else if (recorderTouch && currentPage == Page::Power &&
                 duration >= kRecorderHoldMs && duration < kDrivingModeHoldMs &&
                 !motBleClientOtaRunning()) {
        motBleClientMarkEvent();
#endif
      } else if (currentPage == Page::SpeedControl && duration < kLongPressPairingMs)
        handleSpeedControlTouch(pressedX, pressedY);
      else if (currentPage == Page::Settings && duration >= kSettingsUnlockMs)
        handleNavigationAction(duration);
      else if (currentPage == Page::Settings && settingsEditMode)
        handleSettingsTouch(pressedX, pressedY);
      else
        handleNavigationAction(duration);
    }
  }
  touchWasPressed = pressed;
  touch_data.points = 0;
  touch_data.gesture = NONE;
}

void pollSideButton() {
  const uint32_t now = millis();
  const bool rawPressed = digitalRead(kSideButtonPin) == LOW;
  if (rawPressed != rawButtonWasPressed) {
    rawButtonWasPressed = rawPressed;
    buttonChangedMs = now;
    return;
  }
  if (rawPressed == buttonWasPressed || now - buttonChangedMs < kButtonDebounceMs) return;
  buttonWasPressed = rawPressed;
  if (rawPressed) {
    buttonPressedAtMs = millis();
    if (currentPage == Page::Settings) lastPageSelectionMs = buttonPressedAtMs;
    Serial.println("KEY1 down");
  } else {
    const uint32_t duration = millis() - buttonPressedAtMs;
    Serial.printf("KEY1 up after %lu ms\n", static_cast<unsigned long>(duration));
    handleNavigationAction(duration);
  }
}

void pageEvent(lv_event_t *event) {
  const lv_event_code_t code = lv_event_get_code(event);
  if (code == LV_EVENT_PRESSED) {
    pressedAtMs = millis();
  } else if (code == LV_EVENT_RELEASED) {
    const uint32_t duration = millis() - pressedAtMs;
    handleNavigationAction(duration);
  }
}

void createPowerPage() {
  powerPage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(powerPage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(powerPage, 0, 0);
  lv_obj_remove_flag(powerPage, LV_OBJ_FLAG_SCROLLABLE);

  powerArc = lv_arc_create(powerPage);
  lv_obj_set_size(powerArc, 344, 344);
  lv_obj_center(powerArc);
  lv_arc_set_rotation(powerArc, 135);
  lv_arc_set_bg_angles(powerArc, 0, 270);
  lv_arc_set_range(powerArc, 0, 250);
  lv_arc_set_value(powerArc, 0);
  lv_obj_remove_style(powerArc, nullptr, LV_PART_KNOB);
  lv_obj_clear_flag(powerArc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(powerArc, 12, LV_PART_MAIN);
  lv_obj_set_style_arc_color(powerArc, lv_color_hex(kTrack), LV_PART_MAIN);
  lv_obj_set_style_arc_width(powerArc, 12, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(powerArc, true, LV_PART_INDICATOR);

  socLabel = makeLabel(powerPage, &lv_font_montserrat_24, kFg, LV_ALIGN_TOP_MID, 0, 28);
  leftLabel = makeLabel(powerPage, &lv_font_montserrat_48, kRegen, LV_ALIGN_TOP_LEFT, 35, 94);
  rightLabel = makeLabel(powerPage, &lv_font_montserrat_48, kRegen, LV_ALIGN_TOP_RIGHT, -35, 94);
  gearLabel = makeLabel(powerPage, &lv_font_montserrat_32, kFg, LV_ALIGN_TOP_RIGHT, -76, 57);
  parkingLabel = makeLabel(powerPage, &lv_font_montserrat_24, kAlarm, LV_ALIGN_TOP_LEFT, 74, 60);
  lightLabel = makeLabel(powerPage, &lv_font_montserrat_14, kWarning, LV_ALIGN_LEFT_MID, 34, -18);
  modeLabel = makeLabel(powerPage, &lv_font_montserrat_14, kConsumption, LV_ALIGN_BOTTOM_MID, 0, -31);
  speedLabel = makeLabel(powerPage, &lv_font_montserrat_48, kFg, LV_ALIGN_CENTER, 0, -45);
  speedWarningRing = lv_obj_create(powerPage);
  lv_obj_set_size(speedWarningRing, 166, 140);
  lv_obj_align(speedWarningRing, LV_ALIGN_CENTER, 0, -45);
  lv_obj_set_style_radius(speedWarningRing, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(speedWarningRing, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(speedWarningRing, 7, 0);
  lv_obj_set_style_border_color(speedWarningRing, lv_color_hex(kConsumption), 0);
  lv_obj_clear_flag(speedWarningRing, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(speedWarningRing, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(speedLabel);
  powerLabel = makeLabel(powerPage, &lv_font_montserrat_28, kMuted, LV_ALIGN_CENTER, 0, 31);
  rangeLabel = makeLabel(powerPage, &lv_font_montserrat_18, kFg, LV_ALIGN_CENTER, 0, 75);
  stateLabel = makeLabel(powerPage, &lv_font_montserrat_20, kMuted, LV_ALIGN_BOTTOM_MID, 0, -56);
  warningLabel = makeLabel(powerPage, &lv_font_montserrat_16, kWarning, LV_ALIGN_BOTTOM_MID, 0, -83);
  standardAltitudeLabel = makeLabel(powerPage, &lv_font_montserrat_14, kFg,
                                    LV_ALIGN_BOTTOM_MID, 0, -91);
  standardTripLabel = makeLabel(powerPage, &lv_font_montserrat_14, kFg,
                                LV_ALIGN_BOTTOM_MID, 0, -68);
  standardEfficiencyLabel = makeLabel(powerPage, &lv_font_montserrat_14, kMuted,
                                      LV_ALIGN_BOTTOM_MID, 0, -45);

  lv_label_set_text(socLabel, "SOC --");
  lv_label_set_text(speedLabel, "--\nkm/h");
  lv_label_set_text(powerLabel, "--.- kW");
  lv_label_set_text(rangeLabel, "-- km bis --%");
  lv_label_set_text(stateLabel, "SUCHE MOT");
  lv_label_set_text(leftLabel, "");
  lv_label_set_text(rightLabel, "");
  lv_label_set_text(gearLabel, "");
  lv_label_set_text(parkingLabel, "");
  lv_label_set_text(lightLabel, "");
  lv_label_set_text(modeLabel, "");
  lv_label_set_text(warningLabel, "");
  lv_label_set_text(standardAltitudeLabel, "HOEHE -- m");
  lv_label_set_text(standardTripLabel, "TRIP -- km");
  lv_label_set_text(standardEfficiencyLabel, "AVG --.- kWh/100");
  applyDrivingModeLayout();
}

void createSpeedControlPage() {
  speedControlPage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(speedControlPage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(speedControlPage, 0, 0);
  lv_obj_remove_flag(speedControlPage, LV_OBJ_FLAG_SCROLLABLE);
  speedControlTitle = makeLabel(speedControlPage, &lv_font_montserrat_24, kFg,
                                LV_ALIGN_TOP_MID, 0, 25);
  makeChoice(speedControlPage, "30", 55, 78);
  makeChoice(speedControlPage, "50", 193, 78);
  makeChoice(speedControlPage, "60", 55, 145);
  makeChoice(speedControlPage, "80", 193, 145);
  speedControlLimit = makeChoice(speedControlPage, "AUS", 55, 212);
  speedControlMute = makeChoice(speedControlPage, "MUTE", 193, 212);
  speedControlHint = makeLabel(speedControlPage, &lv_font_montserrat_14, kMuted,
                               LV_ALIGN_BOTTOM_MID, 0, -28);
}

void createDataPage(lv_obj_t *&page, lv_obj_t *&title, lv_obj_t *&body,
                    uint32_t accent) {
  page = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(page, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(page, 0, 0);
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_border_color(page, lv_color_hex(accent), 0);
  title = makeLabel(page, &lv_font_montserrat_20, kFg, LV_ALIGN_TOP_MID, 0, 34);
  body = makeLabel(page, &lv_font_montserrat_20, kFg, LV_ALIGN_CENTER, 0, 10);
  lv_obj_set_width(body, 304);
  lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
}

void createBatteryPage() {
  createDataPage(batteryPage, batteryTitle, batteryBody, kRegen);
}

void createJourneyPage() {
  createDataPage(journeyPage, journeyTitle, journeyBody, kConsumption);
  lv_obj_align(journeyBody, LV_ALIGN_CENTER, 0, -4);
  journeyAltitude = makeLabel(journeyPage, &lv_font_montserrat_14, kMuted,
                              LV_ALIGN_BOTTOM_MID, 0, -31);
}

void createPositionPage() {
  createDataPage(positionPage, positionTitle, positionBody, kCharging);
}

void createVehicleBoardPage() {
  createDataPage(vehicleBoardPage, vehicleBoardTitle, vehicleBoardBody, kCharging);
  lv_obj_align(vehicleBoardBody, LV_ALIGN_TOP_MID, 0, 72);
  vehicleBoardChart = lv_chart_create(vehicleBoardPage);
  lv_obj_set_size(vehicleBoardChart, 280, 82);
  // Keep the lower chart corners inside the round active area while retaining
  // clear separation from the four text lines above it.
  lv_obj_align(vehicleBoardChart, LV_ALIGN_BOTTOM_MID, 0, -55);
  lv_chart_set_type(vehicleBoardChart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(vehicleBoardChart, MotDisplayBle::kBoardVoltageHistorySamples);
  lv_chart_set_range(vehicleBoardChart, LV_CHART_AXIS_PRIMARY_Y, 1000, 1500);
  lv_obj_set_style_bg_color(vehicleBoardChart, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_color(vehicleBoardChart, lv_color_hex(kTrack), 0);
  lv_obj_set_style_line_color(vehicleBoardChart, lv_color_hex(kTrack), LV_PART_MAIN);
  vehicleBoardSeries = lv_chart_add_series(
      vehicleBoardChart, lv_color_hex(kCharging), LV_CHART_AXIS_PRIMARY_Y);
}

void createSoftwareVersionsPage() {
  createDataPage(softwareVersionsPage, softwareVersionsTitle, softwareVersionsBody, kRegen);
  lv_obj_set_style_text_font(softwareVersionsTitle, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_align(softwareVersionsTitle, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(softwareVersionsTitle, LV_ALIGN_TOP_MID, 0, 24);
  lv_obj_align(softwareVersionsBody, LV_ALIGN_CENTER, 0, 20);
  lv_obj_set_style_text_font(softwareVersionsBody, &lv_font_montserrat_18, 0);
}

void createChargingPage() {
  chargingPage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(chargingPage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(chargingPage, 0, 0);
  lv_obj_remove_flag(chargingPage, LV_OBJ_FLAG_SCROLLABLE);

  chargingSocArc = lv_arc_create(chargingPage);
  lv_obj_set_size(chargingSocArc, 344, 344);
  lv_obj_center(chargingSocArc);
  lv_arc_set_rotation(chargingSocArc, 135);
  lv_arc_set_bg_angles(chargingSocArc, 0, 270);
  lv_arc_set_range(chargingSocArc, 0, 100);
  lv_arc_set_value(chargingSocArc, 0);
  lv_obj_remove_style(chargingSocArc, nullptr, LV_PART_KNOB);
  lv_obj_clear_flag(chargingSocArc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(chargingSocArc, 15, LV_PART_MAIN);
  lv_obj_set_style_arc_color(chargingSocArc, lv_color_hex(kTrack), LV_PART_MAIN);
  lv_obj_set_style_arc_width(chargingSocArc, 15, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(chargingSocArc, true, LV_PART_INDICATOR);

  chargingTitle = makeLabel(chargingPage, &lv_font_montserrat_24, kFg,
                            LV_ALIGN_TOP_MID, 0, 31);
  chargingPowerLabel = makeLabel(chargingPage, &lv_font_montserrat_48, kRegen,
                                 LV_ALIGN_CENTER, 0, -63);
  chargingSocLabel = makeLabel(chargingPage, &lv_font_montserrat_32, kFg,
                               LV_ALIGN_CENTER, 0, 2);
  chargingDetailLabel = makeLabel(chargingPage, &lv_font_montserrat_18, kFg,
                                  LV_ALIGN_CENTER, 0, 76);
  lv_obj_set_width(chargingDetailLabel, 288);
  lv_label_set_long_mode(chargingDetailLabel, LV_LABEL_LONG_WRAP);
}

void createStatusPage() {
  statusPage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(statusPage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(statusPage, 0, 0);
  lv_obj_remove_flag(statusPage, LV_OBJ_FLAG_SCROLLABLE);
  statusTitle = makeLabel(statusPage, &lv_font_montserrat_24, kFg, LV_ALIGN_TOP_MID, 0, 49);
  statusBody = makeLabel(statusPage, &lv_font_montserrat_18, kFg, LV_ALIGN_CENTER, 0, 13);
  lv_obj_set_width(statusBody, 300);
  lv_label_set_long_mode(statusBody, LV_LABEL_LONG_WRAP);
  statusWifi1 = makeLabel(statusPage, &lv_font_montserrat_16, kFg,
                          LV_ALIGN_TOP_MID, 0, 82);
  statusWifi2 = makeLabel(statusPage, &lv_font_montserrat_16, kFg,
                          LV_ALIGN_TOP_MID, 0, 132);
  statusNetwork = makeLabel(statusPage, &lv_font_montserrat_16, kFg,
                            LV_ALIGN_TOP_MID, 0, 185);
  statusAws = makeLabel(statusPage, &lv_font_montserrat_18, kFg,
                        LV_ALIGN_TOP_MID, 0, 253);
  statusPairingHint = makeLabel(statusPage, &lv_font_montserrat_14, kMuted,
                                LV_ALIGN_BOTTOM_MID, 0, -62);
  lv_label_set_text(statusTitle, "MOT STATUS");
  lv_label_set_text(statusBody, "SUCHE MOT\n\nTippen: Fahranzeige\n3 s halten: neu koppeln");
  makeLabel(statusPage, &lv_font_montserrat_14, kMuted, LV_ALIGN_BOTTOM_MID, 0, -42);
  lv_obj_t *version = lv_obj_get_child(statusPage, -1);
  lv_label_set_text(version, kFirmwareVersion);

  statusOtaOverlay = lv_obj_create(statusPage);
  lv_obj_set_size(statusOtaOverlay, 360, 360);
  lv_obj_center(statusOtaOverlay);
  lv_obj_set_style_bg_color(statusOtaOverlay, lv_color_hex(kBg), 0);
  lv_obj_set_style_bg_opa(statusOtaOverlay, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(statusOtaOverlay, 0, 0);
  lv_obj_set_style_pad_all(statusOtaOverlay, 0, 0);
  lv_obj_remove_flag(statusOtaOverlay, LV_OBJ_FLAG_SCROLLABLE);

  statusOtaArc = lv_arc_create(statusOtaOverlay);
  lv_obj_set_size(statusOtaArc, 326, 326);
  lv_obj_center(statusOtaArc);
  lv_arc_set_rotation(statusOtaArc, 270);
  lv_arc_set_bg_angles(statusOtaArc, 0, 360);
  lv_arc_set_range(statusOtaArc, 0, 100);
  lv_arc_set_value(statusOtaArc, 0);
  lv_obj_remove_style(statusOtaArc, nullptr, LV_PART_KNOB);
  lv_obj_set_style_arc_width(statusOtaArc, 8, LV_PART_MAIN);
  lv_obj_set_style_arc_color(statusOtaArc, lv_color_hex(kTrack), LV_PART_MAIN);
  lv_obj_set_style_arc_width(statusOtaArc, 12, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(statusOtaArc, lv_color_hex(kRegen), LV_PART_INDICATOR);

  lv_obj_t *otaImage = lv_image_create(statusOtaOverlay);
  lv_image_set_src(otaImage, &motVectorDescriptor);
  lv_image_set_scale(otaImage, 210);
  lv_obj_align(otaImage, LV_ALIGN_CENTER, 0, -18);

  statusOtaMessage = makeLabel(statusOtaOverlay, &lv_font_montserrat_14, kWarning,
                               LV_ALIGN_TOP_MID, 0, 190);
  statusOtaProgress = makeLabel(statusOtaOverlay, &lv_font_montserrat_28, kFg,
                                LV_ALIGN_TOP_MID, 0, 255);
  lv_label_set_text(statusOtaProgress, "UPDATE 0%");
  lv_label_set_text(statusOtaMessage, "NICHT AUSSCHALTEN");
  lv_obj_add_flag(statusOtaOverlay, LV_OBJ_FLAG_HIDDEN);
}

void createSettingsPage() {
  settingsPage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(settingsPage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(settingsPage, 0, 0);
  lv_obj_remove_flag(settingsPage, LV_OBJ_FLAG_SCROLLABLE);
  // German, French and Italian titles approach the narrow top edge of the
  // round panel. Use the common smaller title style and move it slightly down.
  settingsTitle = makeLabel(settingsPage, &lv_font_montserrat_20, kFg,
                            LV_ALIGN_TOP_MID, 0, 30);
  settingsLockLabel = makeLabel(settingsPage, &lv_font_montserrat_14, kAlarm,
                                LV_ALIGN_TOP_MID, 0, 59);
  makeLabel(settingsPage, &lv_font_montserrat_14, kMuted, LV_ALIGN_TOP_MID, 0, 87);
  lv_obj_t *languageCaption = lv_obj_get_child(settingsPage, -1);
  languageValue = makeLabel(settingsPage, &lv_font_montserrat_20, kFg,
                            LV_ALIGN_TOP_MID, 0, 106);
  makeLabel(settingsPage, &lv_font_montserrat_14, kMuted, LV_ALIGN_TOP_MID, 0, 158);
  lv_obj_t *unitsCaption = lv_obj_get_child(settingsPage, -1);
  unitsValue = makeLabel(settingsPage, &lv_font_montserrat_20, kFg,
                         LV_ALIGN_TOP_MID, 0, 177);
  makeLabel(settingsPage, &lv_font_montserrat_14, kMuted, LV_ALIGN_TOP_MID, 0, 229);
  lv_obj_t *sourceCaption = lv_obj_get_child(settingsPage, -1);
  sourceValue = makeLabel(settingsPage, &lv_font_montserrat_20, kFg,
                          LV_ALIGN_TOP_MID, 0, 248);
  settingsHint = makeLabel(settingsPage, &lv_font_montserrat_14, kMuted,
                           LV_ALIGN_BOTTOM_MID, 0, -32);
#ifdef MOT_DISPLAY_SD_EXPORT
  lv_obj_align(languageCaption, LV_ALIGN_TOP_MID, 0, 85);
  lv_obj_align(languageValue, LV_ALIGN_TOP_MID, 0, 102);
  lv_obj_align(unitsCaption, LV_ALIGN_TOP_MID, 0, 133);
  lv_obj_align(unitsValue, LV_ALIGN_TOP_MID, 0, 150);
  lv_obj_align(sourceCaption, LV_ALIGN_TOP_MID, 0, 181);
  lv_obj_align(sourceValue, LV_ALIGN_TOP_MID, 0, 198);
  auto *recorderCaption = makeLabel(settingsPage, &lv_font_montserrat_14, kMuted,
                                    LV_ALIGN_TOP_MID, -68, 239);
  auto *sdCaption = makeLabel(settingsPage, &lv_font_montserrat_14, kMuted,
                              LV_ALIGN_TOP_MID, 68, 239);
  lv_label_set_text(recorderCaption, "RECORDER");
  lv_label_set_text(sdCaption, "SD EXPORT");
  recorderSetting = makeLabel(settingsPage, &lv_font_montserrat_14, kFg, LV_ALIGN_TOP_MID, -68, 258);
  sdSetting = makeLabel(settingsPage, &lv_font_montserrat_14, kFg, LV_ALIGN_TOP_MID, 68, 258);
  lv_obj_align(settingsHint, LV_ALIGN_TOP_MID, 0, 301);
  lv_obj_set_style_text_align(recorderSetting, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_align(sdSetting, LV_TEXT_ALIGN_CENTER, 0);
#endif
  lv_label_set_text(languageCaption, "SPRACHE");
  lv_label_set_text(unitsCaption, "EINHEITEN");
  lv_label_set_text(sourceCaption, "QUELLE");
}

void createMotImagePage() {
  motImagePage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(motImagePage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(motImagePage, 0, 0);
  lv_obj_remove_flag(motImagePage, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *image = lv_image_create(motImagePage);
  lv_image_set_src(image, &motVectorDescriptor);
  lv_image_set_scale(image, 384);  // 240 px -> 360 px
  lv_obj_align(image, LV_ALIGN_CENTER, 0, -12);

  lv_obj_t *hint = makeLabel(motImagePage, &lv_font_montserrat_14, kMuted,
                             LV_ALIGN_BOTTOM_MID, 0, -14);
  lv_label_set_text(hint, "3 s = DREHEN");
}

void createStartupPage() {
  startupPage = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(startupPage, lv_color_hex(kBg), 0);
  lv_obj_set_style_border_width(startupPage, 0, 0);
  lv_obj_remove_flag(startupPage, LV_OBJ_FLAG_SCROLLABLE);
  startupImage = lv_image_create(startupPage);
  lv_image_set_src(startupImage, &microlinoPhotoDescriptor);
  lv_image_set_scale(startupImage, 384);
  lv_obj_center(startupImage);
}

void updateSpeedControlPage() {
  lv_label_set_text(speedControlTitle,
      textFor("TEMPOLIMIT", "SPEED LIMIT", "LIMITE VITESSE", "LIMITE VELOCITA"));
  lv_label_set_text(speedControlLimit,
      textFor("AUS", "OFF", "ARRET", "SPENTO"));
  lv_label_set_text(speedControlMute, speedWarningMuted ?
      textFor("TON AN", "SOUND ON", "SON ACTIF", "SUONO ON") : "MUTE");
  lv_label_set_text_fmt(speedControlHint, "%s | %s",
      presentationUnits == MotDisplayBle::kUnitsUk ? "mph" : "km/h",
      textFor("Auswahl = zurueck", "Select = back", "Choix = retour", "Scelta = indietro"));

  const uint8_t values[] = {30, 50, 60, 80};
  for (uint32_t index = 0; index < 4; ++index) {
    lv_obj_t *box = lv_obj_get_child(speedControlPage, index + 1);
    lv_obj_set_style_border_color(box,
        lv_color_hex(speedLimitValue == values[index] ? kConsumption : kMuted), 0);
  }
  lv_obj_set_style_border_color(lv_obj_get_parent(speedControlLimit),
      lv_color_hex(speedLimitValue == 0 ? kConsumption : kMuted), 0);
  lv_obj_set_style_border_color(lv_obj_get_parent(speedControlMute),
      lv_color_hex(speedWarningMuted ? kAlarm : kMuted), 0);
}

String fixedTenths(int32_t value, bool forcePlus = false) {
  const bool negative = value < 0;
  const uint32_t magnitude = static_cast<uint32_t>(negative ? -value : value);
  String result = negative ? "-" : (forcePlus ? "+" : "");
  result += String(magnitude / 10U);
  result += ".";
  result += String(magnitude % 10U);
  return result;
}

String durationText(uint16_t minutes) {
  if (minutes < 60) return String(minutes) + " min";
  return String(minutes / 60) + "h " + String(minutes % 60) + "min";
}

bool latestExtended(MotDisplayBle::ExtendedTelemetryV1 &packet) {
  uint32_t ageMs = 0;
  return motBleClientLatestExtended(packet, ageMs);
}

void updateBatteryPage() {
  lv_label_set_text(batteryTitle,
      textFor("TRAKTIONSBATTERIE", "TRACTION BATTERY", "BATTERIE TRACTION", "BATTERIA TRAZIONE"));
  MotDisplayBle::ExtendedTelemetryV1 packet{};
  const bool valid = latestExtended(packet);
  const bool battery = valid && (packet.flags & MotDisplayBle::kBatteryValuesValid);
  const bool soh = valid && (packet.flags & MotDisplayBle::kSohValid);
  const bool delta = valid && (packet.flags & MotDisplayBle::kCellDeltaValid);
  const String sohText = soh ? fixedTenths((packet.sohHundredths + 5U) / 10U) + "%" : "--";
  const String voltage = battery ? fixedTenths(packet.packVoltageDeciV) + " V" : "-- V";
  const String current = battery ? fixedTenths(packet.packCurrentDeciA, true) + " A" : "-- A";
  const String cellDelta = delta ? String(packet.cellDeltaMv) + " mV" : "-- mV";
  const String body = "SOH  " + sohText + "\n\nPACK  " + voltage +
      "\n\n" + textFor("STROM", "CURRENT", "COURANT", "CORRENTE") + "  " + current +
      "\n\n" + textFor("ZELLDIFFERENZ", "CELL DELTA", "ECART CELLULE", "DELTA CELLE") +
      "  " + cellDelta;
  lv_label_set_text(batteryBody, body.c_str());
}

void updateVehicleBoardPage() {
  lv_label_set_text(vehicleBoardTitle,
      textFor("FAHRZEUG & 12 V", "VEHICLE & 12 V", "VEHICULE & 12 V", "VEICOLO & 12 V"));
  MotDisplayBle::VehicleBoardNetworkV1 packet{};
  uint32_t ageMs = 0;
  const bool fresh = motBleClientLatestVehicleBoardNetwork(packet, ageMs);
  MotDisplayBle::VehicleBoardTemperatureV1 temperaturePacket{};
  uint32_t temperatureAgeMs = 0;
  const bool temperatureFresh = motBleClientLatestVehicleBoardTemperature(
      temperaturePacket, temperatureAgeMs) &&
      (temperaturePacket.flags & MotDisplayBle::kBoardTemperatureValid) &&
      !(temperaturePacket.flags & MotDisplayBle::kBoardTemperatureStale);
  auto pressure = [&](uint16_t flag, uint8_t index) -> String {
    static constexpr uint16_t staleFlags[] = {
        MotDisplayBle::kTyreFrontLeftStale, MotDisplayBle::kTyreFrontRightStale,
        MotDisplayBle::kTyreRearLeftStale, MotDisplayBle::kTyreRearRightStale,
    };
    if (!fresh || !(packet.flags & flag)) return String("--");
    return String(packet.tyrePressureKpa[index] / 100.0f, 2) +
        ((packet.flags & staleFlags[index]) ? "*" : "");
  };
  auto pressureState = [&](uint16_t flag, uint8_t index) -> uint8_t {
    if (!fresh || !(packet.flags & flag)) return 0;
    const uint16_t value = packet.tyrePressureKpa[index];
    if (value <= MotDisplayBle::kTyreLowAlarmKpa) return 2;
    if (value > MotDisplayBle::kTyreHighWarningKpa) return 1;
    return 0;
  };
  const bool voltage = fresh && (packet.flags & MotDisplayBle::kBoardVoltageValid);
  const bool voltageStale = voltage && (packet.flags & MotDisplayBle::kBoardVoltageStale);
  const bool bounds = fresh && (packet.flags & MotDisplayBle::kBoardVoltageBoundsValid);
  const bool alarm = voltage && !voltageStale && (packet.flags &
      (MotDisplayBle::kBoardVoltageLowAlarm | MotDisplayBle::kBoardVoltageHighAlarm));
  const bool warning = voltage && !voltageStale && (packet.flags &
      (MotDisplayBle::kBoardVoltageLowWarning | MotDisplayBle::kBoardVoltageHighWarning));
  uint8_t tyreState = 0;
  tyreState = max(tyreState, pressureState(MotDisplayBle::kTyreFrontLeftValid, 0));
  tyreState = max(tyreState, pressureState(MotDisplayBle::kTyreFrontRightValid, 1));
  tyreState = max(tyreState, pressureState(MotDisplayBle::kTyreRearLeftValid, 2));
  tyreState = max(tyreState, pressureState(MotDisplayBle::kTyreRearRightValid, 3));
  const uint32_t voltageColor = (alarm || tyreState == 2) ? kAlarm
      : (warning || tyreState == 1) ? kWarning : kRegen;
  const String state = alarm
      ? textFor("ALARM", "ALARM", "ALARME", "ALLARME")
      : warning ? textFor("GEL PRUEFEN", "CHECK GEL", "VERIFIER GEL", "CONTROLLA GEL")
      : voltageStale ? textFor("LETZTER WERT", "LAST VALUE", "DERNIERE VALEUR", "ULTIMO VALORE")
      : voltage ? "GEL OK" : "--";
  String body = "VL " + pressure(MotDisplayBle::kTyreFrontLeftValid, 0) +
      "   VR " + pressure(MotDisplayBle::kTyreFrontRightValid, 1) + " bar\n" +
      "HL " + pressure(MotDisplayBle::kTyreRearLeftValid, 2) +
      "   HR " + pressure(MotDisplayBle::kTyreRearRightValid, 3) + " bar\n\n" +
      "BatMon " + (voltage ? String(packet.voltageCentiV / 100.0f, 2) : "--") + " V    " +
      "MIN " + (bounds ? String(packet.minimumCentiV / 100.0f, 2) : "--") + "  " +
      "MAX " + (bounds ? String(packet.maximumCentiV / 100.0f, 2) : "--") +
      "\n" + state + "   BM6 " +
      (temperatureFresh ? String(temperaturePacket.temperatureDeciC / 10.0f, 1) + " C" : "-- C") +
      ((packet.flags &
          (MotDisplayBle::kTyreFrontLeftStale | MotDisplayBle::kTyreFrontRightStale |
           MotDisplayBle::kTyreRearLeftStale | MotDisplayBle::kTyreRearRightStale))
          ? String("   * ") + textFor("LETZTER WERT", "LAST VALUE", "DERNIERE VALEUR", "ULTIMO VALORE")
          : "");
  if (const uint16_t mv = motBleClientVehicleMillivolts())
    body += String("\nOBD 12 V  ") + String(mv / 1000.0F, 2) + " V";
  bool lowStart = false;
  bool startStale = false;
  if (const uint16_t mv = motBleClientStartInfoMillivolts(lowStart, startStale))
    body += String("\n") + (startStale
          ? textFor("Letzter Start ", "Last start ", "Dernier dem. ", "Ultimo avvio ")
          : "Start ") +
        String(mv / 1000.0F, 2) + (lowStart ? " V !" : " V");
  lv_label_set_text(vehicleBoardBody, body.c_str());
  lv_obj_set_style_text_color(vehicleBoardBody, lv_color_hex(voltageColor), 0);

  const bool history = fresh && (packet.flags & MotDisplayBle::kBoardVoltageHistoryValid) &&
      packet.historyCount > 1;
  for (uint8_t index = 0; index < MotDisplayBle::kBoardVoltageHistorySamples; ++index) {
    const bool present = history && index >= MotDisplayBle::kBoardVoltageHistorySamples -
        packet.historyCount;
    const uint8_t source = present
        ? index - (MotDisplayBle::kBoardVoltageHistorySamples - packet.historyCount) : 0;
    lv_chart_set_value_by_id(vehicleBoardChart, vehicleBoardSeries, index,
        present ? packet.historyCentiV[source] : LV_CHART_POINT_NONE);
  }
  lv_chart_refresh(vehicleBoardChart);
}

void updateSoftwareVersionsPage() {
  lv_label_set_text(softwareVersionsTitle,
      textFor("SOFTWARE-\nVERSIONEN", "SOFTWARE\nVERSIONS",
              "VERSIONS\nLOGICIELLES", "VERSIONI\nSOFTWARE"));
  MotDisplayBle::SoftwareVersionsV1 packet{};
  uint32_t ageMs = 0;
  const bool fresh = motBleClientLatestSoftwareVersions(packet, ageMs);
  const auto version = [](uint8_t major, uint8_t minor, uint16_t patch) {
    return String(major) + "." + String(minor) + "." + String(patch);
  };
  const String vcu = fresh && (packet.flags & MotDisplayBle::kVcuSoftwareVersionValid)
      ? version(packet.vcuMajor, packet.vcuMinor, packet.vcuBuild) : "--";
  const String ipc = fresh && (packet.flags & MotDisplayBle::kIpcSoftwareVersionValid)
      ? version(packet.ipcMajor, packet.ipcMinor, packet.ipcPatch) : "--";
  const String bdu = fresh && (packet.flags & MotDisplayBle::kBduSoftwareVersionValid)
      ? version(packet.bduMajor, packet.bduMinor, packet.bduPatch) : "--";
  const String adapterVersion = motBleClientAdapterFirmwareVersion();
  const String body = String("ADAPTER\n") +
      (adapterVersion.length() ? adapterVersion : String("--")) +
      "\n\nVCU   " + vcu + "\nIPC   " + ipc + "\nBDU   " + bdu +
      "\n\n" + textFor("Passiv empfangen", "Received passively",
                        "Recu passivement", "Ricevuto passivamente");
  lv_label_set_text(softwareVersionsBody, body.c_str());
}

void updateJourneyPage() {
  lv_label_set_text(journeyTitle,
      textFor("AKTUELLE FAHRT", "CURRENT JOURNEY", "TRAJET ACTUEL", "VIAGGIO ATTUALE"));
  MotDisplayBle::ExtendedTelemetryV1 packet{};
  const bool valid = latestExtended(packet);
  const bool journey = valid && (packet.flags & MotDisplayBle::kJourneyValid);
  const bool consumption = journey && (packet.flags & MotDisplayBle::kJourneyConsumptionValid);
  const bool peak = journey && (packet.flags & MotDisplayBle::kRegenPeakValid);
  int32_t distanceDeci = packet.journeyDistanceDeciKm;
  if (presentationUnits == MotDisplayBle::kUnitsUk)
    distanceDeci = lroundf(distanceDeci * kKmToMiles);
  const String body = (journey ? fixedTenths(distanceDeci) : "--") + " " +
      (presentationUnits == MotDisplayBle::kUnitsUk ? "mi" : "km") + "\n\n" +
      (journey ? durationText(packet.journeyDurationMinutes) : "-- min") + "\n\n" +
      textFor("VERBRAUCH", "CONSUMPTION", "CONSOMMATION", "CONSUMO") + "  " +
      (consumption ? fixedTenths(packet.journeyConsumptionDeciKwhPer100Km) : "--") +
      " kWh/100\n\n" + textFor("REKU MAX", "REGEN MAX", "REGEN MAX", "RECUPERO MAX") +
      "  " + (peak ? fixedTenths(packet.regenPeakDeciKw) : "--") + " kW";
  lv_label_set_text(journeyBody, body.c_str());

  MotDisplayBle::JourneyAltitudeV1 altitude{};
  uint32_t altitudeAgeMs = 0;
  const bool altitudePacket = motBleClientLatestJourneyAltitude(altitude, altitudeAgeMs);
  const bool altitudeValid = altitudePacket &&
      (altitude.flags & MotDisplayBle::kJourneyAltitudeValid) &&
      altitude.sourceAgeMs <= 5000U;
  if (!altitudeValid) {
    lv_label_set_text(journeyAltitude, "");
    return;
  }
  const bool uk = presentationUnits == MotDisplayBle::kUnitsUk;
  const float altitudeScale = uk ? 3.28084f : 1.0f;
  const long shownAltitude = lroundf(altitude.altitudeMeters * altitudeScale);
  String altitudeText = textFor("HOEHE", "ALTITUDE", "ALTITUDE", "ALTITUDINE") +
      String("  ") + String(shownAltitude) + (uk ? " ft" : " m");
  if (altitude.flags & MotDisplayBle::kJourneyElevationGainValid) {
    const unsigned long ascent = static_cast<unsigned long>(
        lroundf(altitude.ascentMeters * altitudeScale));
    const unsigned long descent = static_cast<unsigned long>(
        lroundf(altitude.descentMeters * altitudeScale));
    altitudeText += "   +" + String(ascent) + " / -" + String(descent) +
        (uk ? " ft" : " m");
  }
  lv_label_set_text(journeyAltitude, altitudeText.c_str());
}

void updatePositionPage() {
  lv_label_set_text(positionTitle,
      textFor("POSITION", "POSITION", "POSITION", "POSIZIONE"));
  MotDisplayBle::LocationV1 location{};
  MotDisplayBle::JourneyAltitudeV1 journey{};
  uint32_t locationAgeMs = 0;
  uint32_t journeyAgeMs = 0;
  const bool haveLocation = motBleClientLatestLocation(location, locationAgeMs);
  const bool fix = haveLocation && (location.flags & MotDisplayBle::kLocationFixValid);
  const bool haveAltitude = haveLocation &&
      (location.flags & MotDisplayBle::kLocationAltitudeValid);
  const bool haveJourney = motBleClientLatestJourneyAltitude(journey, journeyAgeMs) &&
      (journey.flags & MotDisplayBle::kJourneyElevationGainValid);
  const bool uk = presentationUnits == MotDisplayBle::kUnitsUk;
  const float heightScale = uk ? 3.28084f : 1.0f;
  const char *heightUnit = uk ? "ft" : "m";
  String body = textFor("HOEHE", "ALTITUDE", "ALTITUDE", "ALTITUDINE") + String("  ") +
      (haveAltitude ? String(lroundf(location.altitudeMeters * heightScale)) : String("--")) +
      " " + heightUnit;
  body += "\n\n+" + String(haveJourney ? lroundf(journey.ascentMeters * heightScale) : 0) +
      " / -" + String(haveJourney ? lroundf(journey.descentMeters * heightScale) : 0) +
      " " + heightUnit;
  body += "\n\nLAT  " + (fix ? String(location.latitudeMicrodegrees / 1000000.0, 6) : String("--"));
  body += "\nLON  " + (fix ? String(location.longitudeMicrodegrees / 1000000.0, 6) : String("--"));
  body += "\n\nGPS  " + String(fix ? "FIX" : "--");
  lv_label_set_text(positionBody, body.c_str());
}

void updateChargingPage() {
  MotDisplayBle::TelemetryV1 telemetry{};
  MotDisplayBle::ExtendedTelemetryV1 packet{};
  MotDisplayBle::ChargeSummaryV1 summary{};
  uint32_t ageMs = 0;
  uint32_t summaryAgeMs = 0;
  const bool telemetryFresh = motBleClientLatest(telemetry, ageMs);
  const bool valid = latestExtended(packet);
  const bool charging = valid && (packet.flags & MotDisplayBle::kChargeValid);
  const bool target = valid && (packet.flags & MotDisplayBle::kChargeTargetValid);
  const bool remaining = valid && (packet.flags & MotDisplayBle::kChargeRemainingValid);
  const bool energy = valid && (packet.flags & MotDisplayBle::kChargeEnergyValid);
  const bool socValid = telemetryFresh && (telemetry.flags & MotDisplayBle::kSocValid);
  const uint8_t soc = socValid ? min<uint8_t>(telemetry.socPercent, 100) : 0;
  lv_arc_set_value(chargingSocArc, soc);
  const uint32_t socColor = !socValid ? kMuted : soc <= 10 ? kAlarm :
      soc < 35 ? kConsumption : soc < 80 ? kWarning : kRegen;
  lv_obj_set_style_arc_color(chargingSocArc, lv_color_hex(socColor), LV_PART_INDICATOR);

  const bool telemetryChargingPower = telemetryFresh &&
      (telemetry.flags & MotDisplayBle::kDataValid) &&
      (telemetry.flags & MotDisplayBle::kCharging);
  const bool activeCharging = charging || telemetryChargingPower;
  const bool summaryAvailable = motBleClientLatestChargeSummary(summary, summaryAgeMs) &&
      (summary.flags & MotDisplayBle::kChargeSummaryValid);

  if (!activeCharging && summaryAvailable) {
    lv_label_set_text(chargingTitle,
        textFor("LETZTE LADUNG", "LAST CHARGE", "DERNIERE CHARGE", "ULTIMA RICARICA"));
    const bool summarySocValid = summary.flags & MotDisplayBle::kChargeSummarySocValid;
    const bool summaryEnergyValid = summary.flags & MotDisplayBle::kChargeSummaryEnergyValid;
    const bool summaryDurationValid = summary.flags & MotDisplayBle::kChargeSummaryDurationValid;
    const uint8_t endSoc = summarySocValid ? min<uint8_t>(summary.endSocPercent, 100) : 0;
    lv_arc_set_value(chargingSocArc, endSoc);
    const uint32_t summarySocColor = !summarySocValid ? kMuted : endSoc <= 10 ? kAlarm :
        endSoc < 35 ? kConsumption : endSoc < 80 ? kWarning : kRegen;
    lv_obj_set_style_arc_color(chargingSocArc, lv_color_hex(summarySocColor), LV_PART_INDICATOR);

    String energyText = "-- kWh";
    if (summaryEnergyValid) {
      const uint32_t hundredthsKwh = summary.energyChargedWh / 10U;
      energyText = String(hundredthsKwh / 100U) + "." +
          (hundredthsKwh % 100U < 10U ? "0" : "") + String(hundredthsKwh % 100U) + " kWh";
    }
    lv_label_set_text(chargingPowerLabel, energyText.c_str());
    lv_obj_set_style_text_color(chargingPowerLabel, lv_color_hex(kRegen), 0);

    String socText = "SOC --%";
    if (summarySocValid) {
      socText = "SOC " + String(summary.startSocPercent) + " -> " +
          String(summary.endSocPercent) + "%";
    }
    lv_label_set_text(chargingSocLabel, socText.c_str());
    lv_obj_set_style_text_color(chargingSocLabel, lv_color_hex(summarySocColor), 0);

    const int16_t socGain = summarySocValid
        ? static_cast<int16_t>(summary.endSocPercent) - summary.startSocPercent : 0;
    const String body = textFor("SOC GEWINN", "SOC GAIN", "GAIN SOC", "AUMENTO SOC") +
        String("  ") + (summarySocValid ? String(socGain >= 0 ? "+" : "") +
        String(socGain) + "%" : "--%") + "\n\n" +
        textFor("DAUER", "DURATION", "DUREE", "DURATA") + "  " +
        (summaryDurationValid ? durationText(summary.durationMinutes) : "--") + "\n\n" +
        textFor("ABGESCHLOSSEN", "COMPLETED", "TERMINEE", "COMPLETATA");
    lv_label_set_text(chargingDetailLabel, body.c_str());
    return;
  }

  lv_label_set_text(chargingTitle,
      textFor("LADEN", "CHARGING", "CHARGE", "RICARICA"));
  const int32_t chargePowerDeciKw = charging ? packet.chargePowerDeciKw :
      (telemetryChargingPower ? abs(telemetry.powerDeciKw) : 0);
  const String powerText = activeCharging
      ? fixedTenths(chargePowerDeciKw) + " kW" : "-- kW";
  lv_label_set_text(chargingPowerLabel, powerText.c_str());
  lv_obj_set_style_text_color(chargingPowerLabel, lv_color_hex(kRegen), 0);
  const String socText = socValid ? "SOC " + String(soc) + "%" : "SOC --%";
  lv_label_set_text(chargingSocLabel, socText.c_str());
  lv_obj_set_style_text_color(chargingSocLabel, lv_color_hex(socColor), 0);

  String energyText = "-- kWh";
  if (energy) {
    const uint32_t hundredthsKwh = packet.chargeEnergyWh / 10U;
    energyText = String(hundredthsKwh / 100U) + "." +
        (hundredthsKwh % 100U < 10U ? "0" : "") + String(hundredthsKwh % 100U) + " kWh";
  }
  const String body = textFor("ZIEL", "TARGET", "CIBLE", "OBIETTIVO") + String("  ") +
      (target ? String(packet.chargeTargetSocPercent) + "%" : "--%") + "\n\n" +
      textFor("RESTZEIT", "REMAINING", "RESTANT", "RIMANENTE") + "  " +
      (remaining ? durationText(packet.chargeRemainingMinutes) : "--") + "\n\n" +
      textFor("GELADEN", "CHARGED", "CHARGE", "CARICATO") + "  " + energyText;
  lv_label_set_text(chargingDetailLabel, body.c_str());
}

void updateSettingsPage() {
  lv_label_set_text(settingsTitle,
      textFor("EINSTELLUNGEN", "SETTINGS", "REGLAGES", "IMPOSTAZIONI"));
  lv_obj_t *languageCaption = lv_obj_get_child(settingsPage, 2);
  lv_obj_t *unitsCaption = lv_obj_get_child(settingsPage, 4);
  lv_obj_t *sourceCaption = lv_obj_get_child(settingsPage, 6);
  lv_label_set_text(languageCaption,
      textFor("SPRACHE", "LANGUAGE", "LANGUE", "LINGUA"));
  lv_label_set_text(unitsCaption,
      textFor("EINHEITEN", "UNITS", "UNITES", "UNITA"));
  lv_label_set_text(sourceCaption,
      textFor("QUELLE", "SOURCE", "SOURCE", "FONTE"));
  lv_label_set_text(languageValue, languageCode());
  lv_label_set_text(unitsValue, presentationUnits == MotDisplayBle::kUnitsUk
      ? "UK / mi" : "METRISCH / km");
  lv_label_set_text(sourceValue, followAdapterConfig ? "MOT SYNC" :
      textFor("LOKAL", "LOCAL", "LOCAL", "LOCALE"));
  lv_label_set_text(settingsLockLabel, settingsEditMode ?
      textFor("SCHLUESSEL GRUEN - FREI", "GREEN KEY - UNLOCKED",
              "CLE VERTE - OUVERT", "CHIAVE VERDE - APERTA") :
      textFor("SCHLUESSEL ROT - GESPERRT", "RED KEY - LOCKED",
              "CLE ROUGE - BLOQUE", "CHIAVE ROSSA - BLOCCATA"));
  lv_obj_set_style_text_color(settingsLockLabel,
      lv_color_hex(settingsEditMode ? kRegen : kAlarm), 0);
  const uint32_t valueColor = settingsEditMode ? kFg : kMuted;
  lv_obj_set_style_text_color(languageValue, lv_color_hex(valueColor), 0);
  lv_obj_set_style_text_color(unitsValue, lv_color_hex(valueColor), 0);
  lv_obj_set_style_text_color(sourceValue, lv_color_hex(valueColor), 0);
#ifdef MOT_DISPLAY_SD_EXPORT
  const char *on = textFor("AKTIV", "ON", "ACTIF", "ATTIVO");
  const char *off = textFor("AUS", "OFF", "ARRET", "SPENTO");
  bool enabled = false;
  const bool known = motBleClientRecorderSetting(enabled);
  const auto link = motBleClientRecorderLink();
  const auto mark = motBleClientEventMarkState();
  const bool recentTap = recorderSettingTappedAt && millis() - recorderSettingTappedAt < 15000U;
  const char *recorderText = textFor("STATUS OFFEN", "AWAITING STATUS", "EN ATTENTE", "IN ATTESA");
  if (link == MotRecorderLink::Disconnected)
    recorderText = textFor("KEIN MOT", "NO MOT", "PAS DE MOT", "MOT ASSENTE");
  else if (link == MotRecorderLink::Unsupported)
    recorderText = textFor("NICHT VERF.", "UNAVAILABLE", "INDISPONIBLE", "NON DISP.");
  else if (recentTap && mark == MotEventMarkState::Pending)
    recorderText = textFor("WARTE ...", "WAITING ...", "ATTENTE ...", "ATTENDI ...");
  else if (recentTap && (mark == MotEventMarkState::TimedOut || mark == MotEventMarkState::SettingFailed))
    recorderText = textFor("FEHLER", "FAILED", "ECHEC", "ERRORE");
  else if (known) {
    const char *interval = motBleClientRecorderIntervalLabel();
    recorderText = enabled ? (strcmp(interval, "--") == 0 ? on : interval) : off;
  }
  if (strcmp(lv_label_get_text(recorderSetting), recorderText) != 0)
    lv_label_set_text(recorderSetting, recorderText);
  const char *sdText = autoSdExport ? on : off;
  if (strcmp(lv_label_get_text(sdSetting), sdText) != 0) lv_label_set_text(sdSetting, sdText);
  lv_obj_set_style_text_color(recorderSetting,
      lv_color_hex(link == MotRecorderLink::Available ? valueColor : kMuted), 0);
  lv_obj_set_style_text_color(sdSetting, lv_color_hex(valueColor), 0);
#endif
  lv_label_set_text(settingsHint, settingsEditMode ?
      textFor("Zeile tippen | lang: sperren", "Tap row | hold: lock",
              "Toucher | maintenir: bloquer", "Tocca | tieni: blocca") :
      textFor("Lang druecken: entsperren", "Hold to unlock",
              "Maintenir pour ouvrir", "Tieni per sbloccare"));
}

#ifdef MOT_DISPLAY_SD_EXPORT
void updateRecorderFeedback(uint32_t now)
{
  using namespace MotDisplayBle;
  if (!recorderDot) {
    recorderDot = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(recorderDot);
    lv_obj_set_size(recorderDot, 10, 10);
    lv_obj_set_style_radius(recorderDot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(recorderDot, LV_OPA_COVER, 0);
    lv_obj_align(recorderDot, LV_ALIGN_TOP_MID, 105, 49);
    lv_obj_remove_flag(recorderDot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(recorderDot, LV_OBJ_FLAG_SCROLLABLE);
    recorderNotice = makeLabel(lv_layer_top(), &lv_font_montserrat_14, 0xFFE4A8,
                               LV_ALIGN_TOP_MID, 0, 65);
    lv_obj_set_style_bg_color(recorderNotice, lv_color_hex(0x563507), 0);
    lv_obj_set_style_bg_opa(recorderNotice, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(recorderNotice, 4, 0);
    lv_obj_set_style_pad_all(recorderNotice, 4, 0);
    lv_obj_add_flag(recorderNotice, LV_OBJ_FLAG_HIDDEN);
  }
  const auto phase = motBleClientRecorderPhase();
  const auto mark = motBleClientEventMarkState();
  const auto sd = motBleClientSdExportState();
  const bool writing = sd == MotSdExportState::Writing;
  const bool fault = !writing && motBleClientSdExportFaultVisible();
  const bool capture = phase == kRecorderCapturing || phase == kRecorderSaving;
  const bool show = !motBleClientOtaRunning() && startupSplashPhase == 0;
  const bool active = phase == kRecorderArmed || capture || phase == kRecorderSaved || writing || fault;
  if (show && active && (!fault || (now / 500U) % 2U == 0)) {
    lv_obj_set_style_bg_color(recorderDot, lv_color_hex(writing || fault ? kCharging :
        capture ? kWarning : phase == kRecorderSaved ? kRegen : kAlarm), 0);
    lv_obj_remove_flag(recorderDot, LV_OBJ_FLAG_HIDDEN);
  } else lv_obj_add_flag(recorderDot, LV_OBJ_FLAG_HIDDEN);

  static auto previousMark = MotEventMarkState::Idle;
  static auto previousPhase = kRecorderIdle;
  static auto previousSd = MotSdExportState::Idle;
  const char *notice = nullptr;
  if (mark != previousMark) {
    switch (mark) {
      case MotEventMarkState::Pending:
        if (currentPage != Page::Settings)
          notice = textFor("Markiere Ereignis", "Marking event", "Marquage", "Marcatura");
        break;
      case MotEventMarkState::SettingApplied: {
        bool enabled = false;
        if (motBleClientRecorderSetting(enabled))
          notice = enabled ? textFor("Recorder aktiviert", "Recorder enabled", "Enreg. active", "Reg. attivato")
                           : textFor("Recorder deaktiviert", "Recorder disabled", "Enreg. arrete", "Reg. disattivato");
        break;
      }
      case MotEventMarkState::Accepted: notice = textFor("Ereignis markiert", "Event marked", "Evenement marque", "Evento marcato"); break;
      case MotEventMarkState::NotArmed: notice = textFor("Recorder nicht bereit", "Recorder not armed", "Enregistreur inactif", "Reg. non attivo"); break;
      case MotEventMarkState::Unavailable:
      case MotEventMarkState::TimedOut:
      case MotEventMarkState::SettingFailed: notice = textFor("Recorder antwortet nicht", "Recorder unavailable", "Enregistreur indispo.", "Reg. non disponibile"); break;
      default: break;
    }
    previousMark = mark;
  }
  if (phase != previousPhase) {
    if (phase == kRecorderSaved) notice = textFor("Log gespeichert", "Event saved", "Evenement enregistre", "Evento salvato");
    if (phase == kRecorderSaveFailed) notice = textFor("Speichern fehlgeschlagen", "Save failed", "Echec enregistrement", "Salvataggio fallito");
    previousPhase = phase;
  }
  if (sd != previousSd) {
    switch (sd) {
      case MotSdExportState::Writing: notice = textFor("Schreibe auf SD", "Writing to SD", "Ecriture SD", "Scrittura SD"); break;
      case MotSdExportState::Saved: notice = textFor("Auf SD gespeichert", "Saved to SD", "Enregistre sur SD", "Salvato su SD"); break;
      case MotSdExportState::NoCard: notice = textFor("SD-Karte nicht lesbar", "SD card unavailable", "Carte SD indispo.", "Scheda SD assente"); break;
      case MotSdExportState::Full: notice = textFor("SD-Karte voll", "SD card full", "Carte SD pleine", "Scheda SD piena"); break;
      case MotSdExportState::NoArchive:
      case MotSdExportState::Failed: notice = textFor("SD-Export fehlgeschlagen", "SD export failed", "Echec export SD", "Esportazione SD fallita"); break;
      default: break;
    }
    previousSd = sd;
  }
  if (notice) {
    lv_label_set_text(recorderNotice, notice);
    lv_obj_align(recorderNotice, LV_ALIGN_TOP_MID, 0, 65);
    recorderNoticeUntil = now + 2500U;
  }
  if (show && (writing || static_cast<int32_t>(recorderNoticeUntil - now) > 0))
    lv_obj_remove_flag(recorderNotice, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(recorderNotice, LV_OBJ_FLAG_HIDDEN);
}
#endif

void syncPresentationConfig() {
  MotDisplayBle::PresentationConfigV1 config{};
  uint32_t age = 0;
  const bool available = motBleClientLatestPresentationConfig(config, age);
  if (followAdapterConfig && available && !presentationConfigDirty &&
      (!adapterConfigApplied || config.revision != appliedAdapterRevision)) {
    presentationLanguage = config.language;
    presentationUnits = config.unitSystem;
    appliedAdapterRevision = config.revision;
    adapterConfigApplied = true;
    savePresentationPreferences();
    Serial.printf("Presentation config received: language=%u units=%u revision=%u\n",
                  presentationLanguage, presentationUnits, appliedAdapterRevision);
  }
  if (followAdapterConfig && presentationConfigDirty &&
      millis() - lastConfigWriteMs >= 1000U) {
    lastConfigWriteMs = millis();
    if (motBleClientWritePresentationConfig(presentationLanguage, presentationUnits))
      Serial.println("Presentation config sent to MOT");
  }
  if (presentationConfigDirty && available &&
      config.language == presentationLanguage && config.unitSystem == presentationUnits) {
    presentationConfigDirty = false;
    appliedAdapterRevision = config.revision;
    adapterConfigApplied = true;
    savePresentationPreferences();
  }
}

const char *flowLabel(const MotDisplayBle::TelemetryV1 &telemetry) {
  if (telemetry.flags & MotDisplayBle::kCharging)
    return textFor("LADEN", "CHARGING", "CHARGE", "RICARICA");
  if (telemetry.flags & MotDisplayBle::kRegenerating)
    return textFor("REKUPERIEREN", "REGENERATING", "RECUPERATION", "RECUPERO");
  if (telemetry.flags & MotDisplayBle::kConsuming)
    return textFor("VERBRAUCH", "CONSUMPTION", "CONSOMMATION", "CONSUMO");
  return textFor("BEREIT", "READY", "PRET", "PRONTO");
}

uint32_t flowColor(const MotDisplayBle::TelemetryV1 &telemetry) {
  if (telemetry.flags & MotDisplayBle::kCharging) return kCharging;
  if (telemetry.flags & MotDisplayBle::kRegenerating) return kRegen;
  if (telemetry.flags & MotDisplayBle::kConsuming) return kConsumption;
  return kMuted;
}

void updateSpeedWarning(bool speedValid, const MotDisplayBle::DrivingStatusV1 &driving) {
  if (!speedValid || speedLimitValue == 0) {
    overspeedStartedMs = 0;
    speedWarningActive = false;
    speedWarningCycleMuted = false;
    warningRingVisible = false;
    lv_obj_add_flag(speedWarningRing, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  const float speed = driving.speedDeciKmh / 10.0F *
      (presentationUnits == MotDisplayBle::kUnitsUk ? kKmToMiles : 1.0F);
  const float toleranceKmh = speedLimitValue == 30 ? 2.0F : 3.0F;
  const float tolerance = presentationUnits == MotDisplayBle::kUnitsUk
                              ? toleranceKmh * kKmToMiles
                              : toleranceKmh;
  if (speed <= speedLimitValue + tolerance) {
    overspeedStartedMs = 0;
    speedWarningActive = false;
    speedWarningCycleMuted = false;
    warningRingVisible = false;
    lv_obj_add_flag(speedWarningRing, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  const uint32_t now = millis();
  if (!overspeedStartedMs) overspeedStartedMs = now;
  if (now - overspeedStartedMs < kOverspeedDelayMs) return;
  speedWarningActive = true;
  if (now - lastBlinkMs >= kWarningBlinkMs) {
    lastBlinkMs = now;
    warningRingVisible = !warningRingVisible;
    if (warningRingVisible) lv_obj_remove_flag(speedWarningRing, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(speedWarningRing, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_set_style_border_color(speedWarningRing,
      lv_color_hex(speed >= speedLimitValue + 10.0F ? kAlarm : kConsumption), 0);
  if (now - lastBeepMs >= kBeepRepeatMs) {
    lastBeepMs = now;
    playWarningBeep();
  }
}

void updatePowerPage() {
  MotDisplayBle::TelemetryV1 telemetry{};
  MotDisplayBle::DrivingStatusV1 driving{};
  MotDisplayBle::ExtendedTelemetryV1 extended{};
  MotDisplayBle::LocationV1 location{};
  MotDisplayBle::RangeEstimateV1 rangeEstimate{};
  uint32_t telemetryAge = 0;
  uint32_t drivingAge = 0;
  uint32_t extendedAge = 0;
  uint32_t locationAge = 0;
  uint32_t rangeAge = 0;
  const bool telemetryFresh = motBleClientLatest(telemetry, telemetryAge);
  const bool drivingFresh = motBleClientLatestDriving(driving, drivingAge);
  const bool extendedFresh = motBleClientLatestExtended(extended, extendedAge);
  const bool locationFresh = motBleClientLatestLocation(location, locationAge);
  const bool rangeFresh = motBleClientLatestRangeEstimate(rangeEstimate, rangeAge);
  const bool cloudRangeValid = rangeFresh &&
      (rangeEstimate.flags & MotDisplayBle::kRangeEstimateValid) &&
      (rangeEstimate.flags & MotDisplayBle::kRangeEstimateCloudProfile);

  const uint32_t accent = telemetryFresh ? flowColor(telemetry) : kMuted;
  const int powerDeciKw = telemetryFresh ? abs(telemetry.powerDeciKw) : 0;
  lv_arc_set_value(powerArc, min(powerDeciKw, 250));
  lv_obj_set_style_arc_color(powerArc, lv_color_hex(accent), LV_PART_INDICATOR);

  if (telemetryFresh && (telemetry.flags & MotDisplayBle::kSocValid))
    lv_label_set_text_fmt(socLabel, "SOC %u%%", telemetry.socPercent);
  else lv_label_set_text(socLabel, "SOC --");

  if (telemetryFresh && (telemetry.flags & MotDisplayBle::kDataValid)) {
    const int32_t shownPowerDeciKw = (telemetry.flags & MotDisplayBle::kCharging)
        ? abs(telemetry.powerDeciKw) : telemetry.powerDeciKw;
    const String powerText = fixedTenths(shownPowerDeciKw, true) + " kW";
    lv_label_set_text(powerLabel, powerText.c_str());
  } else lv_label_set_text(powerLabel, "--.- kW");
  lv_obj_set_style_text_color(powerLabel, lv_color_hex(accent), 0);

  if (cloudRangeValid || (telemetryFresh &&
      (telemetry.flags & MotDisplayBle::kRangeValid) && telemetry.rangeToTargetKm >= 0)) {
    const int rangeKm = cloudRangeValid ? rangeEstimate.rangeToTargetKm
                                        : telemetry.rangeToTargetKm;
    const uint8_t targetSoc = cloudRangeValid ? rangeEstimate.targetSocPercent
                                              : telemetry.targetSocPercent;
    const int shownRange = presentationUnits == MotDisplayBle::kUnitsUk
        ? static_cast<int>(lroundf(rangeKm * kKmToMiles)) : rangeKm;
    lv_label_set_text_fmt(rangeLabel, "%d %s %s %u%%", shownRange,
                          presentationUnits == MotDisplayBle::kUnitsUk ? "mi" : "km",
                          textFor("bis", "to", "a", "a"), targetSoc);
    lv_obj_set_style_text_color(rangeLabel,
        lv_color_hex(cloudRangeValid ? kRegen : kFg), 0);
  } else {
    lv_label_set_text_fmt(rangeLabel, "-- %s %s --%%",
                          presentationUnits == MotDisplayBle::kUnitsUk ? "mi" : "km",
                          textFor("bis", "to", "a", "a"));
    lv_obj_set_style_text_color(rangeLabel, lv_color_hex(kFg), 0);
  }

  const bool altitudeValid = locationFresh &&
      (location.flags & MotDisplayBle::kLocationAltitudeValid);
  const float altitudeScale = presentationUnits == MotDisplayBle::kUnitsUk
      ? 3.28084F : 1.0F;
  const String altitudeValue = altitudeValid
      ? String(lroundf(location.altitudeMeters * altitudeScale)) : String("--");
  lv_label_set_text_fmt(standardAltitudeLabel, "%s %s %s",
      textFor("HOEHE", "ALTITUDE", "ALTITUDE", "ALTITUDINE"),
      altitudeValue.c_str(),
      presentationUnits == MotDisplayBle::kUnitsUk ? "ft" : "m");
  const bool journeyValid = extendedFresh &&
      (extended.flags & MotDisplayBle::kJourneyValid);
  const float distance = journeyValid
      ? extended.journeyDistanceDeciKm / 10.0F *
          (presentationUnits == MotDisplayBle::kUnitsUk ? kKmToMiles : 1.0F)
      : 0.0F;
  const String tripText = String("TRIP ") +
      (journeyValid ? String(distance, 1) : String("--")) +
      (presentationUnits == MotDisplayBle::kUnitsUk ? " mi" : " km");
  lv_label_set_text(standardTripLabel, tripText.c_str());
  const bool consumptionValid = journeyValid &&
      (extended.flags & MotDisplayBle::kJourneyConsumptionValid);
  const float consumption = consumptionValid
      ? extended.journeyConsumptionDeciKwhPer100Km / 10.0F *
          (presentationUnits == MotDisplayBle::kUnitsUk ? 1.609344F : 1.0F)
      : 0.0F;
  const String averageText = String("AVG ") +
      (consumptionValid ? String(consumption, 1) : String("--.-")) +
      (presentationUnits == MotDisplayBle::kUnitsUk ? " kWh/100mi" : " kWh/100");
  lv_label_set_text(standardEfficiencyLabel, averageText.c_str());

  const bool regenerating = telemetryFresh &&
      (telemetry.flags & MotDisplayBle::kRegenerating);
  lv_obj_set_style_text_font(stateLabel,
      regenerating ? &lv_font_montserrat_16 : &lv_font_montserrat_20, 0);
  lv_label_set_text(stateLabel, telemetryFresh ? flowLabel(telemetry) : motBleClientStatus());
  lv_obj_set_style_text_color(stateLabel, lv_color_hex(accent), 0);
  bool lowStart = false;
  const uint16_t startMv = motBleClientStartMillivolts(lowStart);
  if (lowStart && startMv) {
    lv_obj_set_style_text_font(stateLabel, &lv_font_montserrat_14, 0);
    const String warning = String(textFor("START NIEDRIG", "START LOW", "DEMARRAGE BAS", "AVVIO BASSO")) +
        " " + String(startMv / 1000.0F, 2) + " V";
    lv_label_set_text(stateLabel, warning.c_str());
    lv_obj_set_style_text_color(stateLabel, lv_color_hex(kAlarm), 0);
  } else if (const uint16_t mv = motBleClientVehicleMillivolts()) {
    const String status = String(telemetryFresh ? flowLabel(telemetry) : motBleClientStatus()) +
        " | " + String(mv / 1000.0F, 2) + " V";
    lv_label_set_text(stateLabel, status.c_str());
    if (mv < 12500) lv_obj_set_style_text_color(stateLabel, lv_color_hex(kAlarm), 0);
  }

  const bool speedValid = drivingFresh && (driving.flags & MotDisplayBle::kDrivingSpeedValid);
  if (speedValid) {
    const float speedKmh = driving.speedDeciKmh / 10.0F;
    lv_label_set_text_fmt(speedLabel, emergencyDriveMode ? "%u\n%s" : "%u %s",
                          static_cast<unsigned>(lroundf(presentationUnits == MotDisplayBle::kUnitsUk
                              ? speedKmh * kKmToMiles : speedKmh)),
                          presentationUnits == MotDisplayBle::kUnitsUk ? "mph" : "km/h");
  } else {
    lv_label_set_text_fmt(speedLabel, emergencyDriveMode ? "--\n%s" : "-- %s",
                          presentationUnits == MotDisplayBle::kUnitsUk ? "mph" : "km/h");
  }
  updateSpeedWarning(speedValid, driving);

  const bool indicatorsValid = drivingFresh &&
      (driving.flags & MotDisplayBle::kIndicatorStateValid);
  lv_label_set_text(leftLabel, indicatorsValid &&
                    (driving.flags & MotDisplayBle::kLeftIndicatorActive) ? LV_SYMBOL_LEFT : "");
  lv_label_set_text(rightLabel, indicatorsValid &&
                    (driving.flags & MotDisplayBle::kRightIndicatorActive) ? LV_SYMBOL_RIGHT : "");

  lv_label_set_text(parkingLabel, drivingFresh &&
                    (driving.flags & MotDisplayBle::kSafetyStateValid) &&
                    (driving.flags & MotDisplayBle::kParkingBrakeActive) ? "(P)" : "");

  if (drivingFresh && (driving.flags & MotDisplayBle::kCandidateStatesValid)) {
    const uint8_t gear = (driving.flags & MotDisplayBle::kGearStateMask) >>
        MotDisplayBle::kGearStateShift;
    lv_label_set_text(gearLabel, gear == MotDisplayBle::kGearDrive ? "D" :
                      gear == MotDisplayBle::kGearReverse ? "R" :
                      gear == MotDisplayBle::kGearNeutral ? "N" : "");
    const uint8_t light = (driving.flags & MotDisplayBle::kLightStateMask) >>
        MotDisplayBle::kLightStateShift;
    lv_label_set_text(lightLabel, light == MotDisplayBle::kLightBit1 ? "LICHT 0" :
                      light == MotDisplayBle::kLightBit2 ? "LICHT 2" :
                      light == MotDisplayBle::kLightBits1And2 ? "LICHT 0+2" : "");
    const uint8_t mode = (driving.flags & MotDisplayBle::kDriveModeMask) >>
        MotDisplayBle::kDriveModeShift;
    lv_label_set_text(modeLabel, mode == MotDisplayBle::kDriveModeSport ? "SPORT" :
                      mode == MotDisplayBle::kDriveModeEco ? "ECO" : "");
  } else {
    lv_label_set_text(gearLabel, "");
    lv_label_set_text(lightLabel, "");
    lv_label_set_text(modeLabel, "");
  }

  String warnings;
  if (drivingFresh && (driving.flags & MotDisplayBle::kSafetyStateValid)) {
    if (driving.flags & MotDisplayBle::kWarning90Active) warnings += "! WARNUNG 90";
    if (driving.flags & MotDisplayBle::kWarningHblAhActive)
      warnings += warnings.length() ? "  ! HBL/AH" : "! HBL/AH";
    if (driving.flags & MotDisplayBle::kDrivetrainWarningYellow)
      warnings += warnings.length() ? "  ! ANTRIEB" : "! ANTRIEB";
  }
  lv_label_set_text(warningLabel, warnings.c_str());
  applyDrivingModeLayout();
}

void updateStatusPage() {
  lv_label_set_text(statusTitle,
      textFor("MOT STATUS", "MOT STATUS", "ETAT MOT", "STATO MOT"));
  String offeredVersion;
  const bool otaAvailable = motBleClientOtaAvailable(
      kFirmwareTarget, kFirmwareVersion, &offeredVersion);
  if (motBleClientOtaRunning()) {
    const uint8_t progress = motBleClientOtaProgress();
    lv_arc_set_value(statusOtaArc, progress);
    lv_label_set_text_fmt(statusOtaProgress, "UPDATE %u%%", progress);
    lv_label_set_text(statusOtaMessage,
        textFor("NICHT AUSSCHALTEN\nDATENFUNK PAUSIERT",
                "DO NOT POWER OFF\nDATA RADIO PAUSED",
                "NE PAS ETEINDRE\nDONNEES EN PAUSE",
                "NON SPEGNERE\nDATI IN PAUSA"));
    lv_obj_remove_flag(statusOtaOverlay, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(statusOtaOverlay, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(statusPairingHint, otaAvailable
        ? textFor("10 s halten: Update", "Hold 10 s: update",
                  "Maintenir 10 s: mise a jour", "Tieni 10 s: aggiorna")
        : textFor("3 s halten: neu koppeln", "Hold 3 s: re-pair",
                  "Maintenir 3 s: recoupler", "Tieni 3 s: riassocia"));
  }

  if (static_cast<int32_t>(pairingResetNoticeUntilMs - millis()) > 0) {
    lv_obj_remove_flag(statusBody, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusWifi1, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusWifi2, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusNetwork, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusAws, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(statusBody,
                      textFor("ZUORDNUNG GELOESCHT\n\nSUCHE MOT ...",
                              "PAIRING CLEARED\n\nSEARCHING FOR MOT ...",
                              "ASSOCIATION EFFACEE\n\nRECHERCHE MOT ...",
                              "ASSOCIAZIONE CANCELLATA\n\nRICERCA MOT ..."));
    return;
  }
  MotDisplayBle::StatusV1 status{};
  uint32_t age = 0;
  if (!motBleClientLatestStatus(status, age)) {
    lv_obj_remove_flag(statusBody, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusWifi1, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusWifi2, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusNetwork, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(statusAws, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_fmt(statusBody, "%s\n\n%s",
                          motBleClientStatus(),
                          textFor("Tippen: Einstellungen", "Tap: settings",
                                  "Toucher: reglages", "Tocca: impostazioni"));
    return;
  }
  lv_obj_add_flag(statusBody, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(statusWifi1, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(statusWifi2, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(statusNetwork, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(statusAws, LV_OBJ_FLAG_HIDDEN);
  const bool aws = status.flags & MotDisplayBle::kAwsConnected;
  const bool wifi1Active = status.flags & MotDisplayBle::kWifi1Active;
  const bool wifi2Active = status.flags & MotDisplayBle::kWifi2Active;
  const bool wifi1Configured = status.flags & MotDisplayBle::kWifi1Configured;
  const bool wifi2Configured = status.flags & MotDisplayBle::kWifi2Configured;
  const char *inactive = textFor("BEREIT, NICHT AKTIV", "READY, NOT ACTIVE",
                                 "PRET, INACTIF", "PRONTO, NON ATTIVO");
  const char *unset = textFor("NICHT GESETZT", "NOT SET", "NON DEFINI", "NON IMPOSTATO");
  const String wifi1State = wifi1Active ? String("AKTIV ") + status.wifiRssi + " dBm" :
      (wifi1Configured ? inactive : unset);
  const String wifi2State = wifi2Active ? String("AKTIV ") + status.wifiRssi + " dBm" :
      (wifi2Configured ? inactive : unset);
  const String wifi1Block = String("WIFI 1: ") +
      (status.wifi1Name[0] ? status.wifi1Name : "--") + "\n" + wifi1State;
  const String wifi2Block = String("WIFI 2: ") +
      (status.wifi2Name[0] ? status.wifi2Name : "--") + "\n" + wifi2State;
  const String networkBlock = String("IP: ") +
      (status.ipAddress[0] ? status.ipAddress : "--") + "\nAP: " +
      ((status.flags2 & MotDisplayBle::kAccessPointActive) ?
          textFor("AKTIV", "ACTIVE", "ACTIF", "ATTIVO") :
          textFor("AUS", "OFF", "ARRETE", "SPENTO"));
  const String awsBlock = String("AWS: ") +
      (aws ? textFor("VERBUNDEN", "CONNECTED", "CONNECTE", "CONNESSO") :
             textFor("GETRENNT", "DISCONNECTED", "DECONNECTE", "DISCONNESSO"));
  lv_label_set_text(statusWifi1, wifi1Block.c_str());
  lv_label_set_text(statusWifi2, wifi2Block.c_str());
  lv_label_set_text(statusNetwork, networkBlock.c_str());
  lv_label_set_text(statusAws, awsBlock.c_str());
  lv_obj_set_style_text_color(statusWifi1, lv_color_hex(wifi1Active ? kRegen : kFg), 0);
  lv_obj_set_style_text_color(statusWifi2, lv_color_hex(wifi2Active ? kRegen : kFg), 0);
  lv_obj_set_style_text_color(statusAws, lv_color_hex(aws ? kRegen : kFg), 0);
}

void initLvgl() {
  lv_init();
  lv_tick_set_cb(lvTickMillis);
  display = lv_display_create(360, 360);
  lv_display_set_flush_cb(display, flushDisplay);
  // DMA-capable buffers avoid the SPI driver allocating a temporary internal
  // transfer buffer for every LVGL flush. Four lines per buffer keep enough
  // contiguous internal RAM available for the encrypted BLE client.
  constexpr size_t kBufferPixels = 360 * 4;
  drawBuffer1 = static_cast<lv_color_t *>(
      heap_caps_malloc(kBufferPixels * sizeof(lv_color_t),
                       MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  drawBuffer2 = static_cast<lv_color_t *>(
      heap_caps_malloc(kBufferPixels * sizeof(lv_color_t),
                       MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  rotationBuffer = static_cast<lv_color_t *>(
      heap_caps_malloc(kBufferPixels * sizeof(lv_color_t), MALLOC_CAP_INTERNAL));
  if (!drawBuffer1 || !drawBuffer2 || !rotationBuffer) {
    Serial.println("FATAL: LVGL DMA buffers unavailable");
    while (true) delay(1000);
  }
  lv_display_set_buffers(display, drawBuffer1, drawBuffer2,
                         kBufferPixels * sizeof(lv_color_t), LV_DISPLAY_RENDER_MODE_PARTIAL);
  touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, readTouch);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n%s\n", kFirmwareVersion);
  Serial.printf("Flash %u MB, PSRAM %u MB\n",
                ESP.getFlashChipSize() / (1024U * 1024U),
                ESP.getPsramSize() / (1024U * 1024U));
  uiPreferences.begin("mot-ui", false);
  presentationLanguage = uiPreferences.getUChar("language", MotDisplayBle::kLanguageGerman);
  if (presentationLanguage > MotDisplayBle::kLanguageItalian)
    presentationLanguage = MotDisplayBle::kLanguageGerman;
  presentationUnits = uiPreferences.getUChar("units", MotDisplayBle::kUnitsMetric);
  if (presentationUnits > MotDisplayBle::kUnitsUk)
    presentationUnits = MotDisplayBle::kUnitsMetric;
  followAdapterConfig = uiPreferences.getBool("followMot", true);
  speedLimitValue = uiPreferences.getUChar("speedLimit", 0);
  if (speedLimitValue != 0 && speedLimitValue != 30 && speedLimitValue != 50 &&
      speedLimitValue != 60 && speedLimitValue != 80) speedLimitValue = 0;
  speedWarningMuted = uiPreferences.getBool("speedMute", false);
  emergencyDriveMode = uiPreferences.getBool("driveEmergency", false);
  physicalOrientation = uiPreferences.getUChar("orientation", 0) & 0x03U;
  I2C_Init();
  TCA9554PWR_Init(0x00);
#ifdef MOT_DISPLAY_SD_EXPORT
  // Leave DAT3 pulled high for native SD mode on the 1-bit interface.
  Mode_EXIO(EXIO_PIN3, 1);
  autoSdExport = uiPreferences.getBool("sdAuto", false);
  motBleClientSetAutoSdExport(autoSdExport);
#endif
  Backlight_Init();
  Set_Backlight(kNormalBacklight);
  LCD_Init();
  initLvgl();
  applyOrientation(physicalOrientation, false);
  microlinoPhotoDescriptor.header.magic = LV_IMAGE_HEADER_MAGIC;
  microlinoPhotoDescriptor.header.cf = LV_COLOR_FORMAT_RGB565;
  microlinoPhotoDescriptor.header.w = 240;
  microlinoPhotoDescriptor.header.h = 240;
  microlinoPhotoDescriptor.header.stride = 240 * sizeof(uint16_t);
  microlinoPhotoDescriptor.data_size = sizeof(kDualEyeMicrolinoPhoto);
  microlinoPhotoDescriptor.data = reinterpret_cast<const uint8_t *>(kDualEyeMicrolinoPhoto);
  motVectorDescriptor = microlinoPhotoDescriptor;
  motVectorDescriptor.data_size = sizeof(kDualEyeMotVector);
  motVectorDescriptor.data = reinterpret_cast<const uint8_t *>(kDualEyeMotVector);
  createPowerPage();
  createSpeedControlPage();
  createJourneyPage();
  createPositionPage();
  createBatteryPage();
  createChargingPage();
  createVehicleBoardPage();
  createSoftwareVersionsPage();
  createStatusPage();
  createSettingsPage();
  createMotImagePage();
  createStartupPage();
  lv_screen_load(startupPage);
  pinMode(kSideButtonPin, INPUT_PULLUP);
  audioReady = initSpeedWarningAudio();
  Serial.printf("Speed warning audio: %s\n", audioReady ? "ready" : "unavailable; visual only");
#ifdef MOT_DISPLAY_SD_EXPORT
  motBleClientProbeSdAtStartup();
#endif
  motBleClientSetIdentity(kFirmwareTarget, kFirmwareVersion);
  motBleClientSetup();
  startupSplashPhase = 1;
  startupSplashStartedMs = millis();
  Serial.println("S3 1.85 touch display ready");
}

void loop() {
#ifdef MOT_DISPLAY_SD_EXPORT
  static char command[24]{};
  static size_t length = 0;
  for (unsigned budget = 24; budget && Serial.available(); --budget) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      command[length] = '\0';
      if (strcmp(command, "sd export") == 0) motBleClientStartSdExport();
      if (strcmp(command, "recorder enable") == 0) motBleClientSetRecorderEnabled(true);
      if (strcmp(command, "recorder status") == 0) {
        bool enabled = false;
        const bool known = motBleClientRecorderSetting(enabled);
        Serial.printf("Recorder link=%u known=%u enabled=%u state=%u\n",
            static_cast<unsigned>(motBleClientRecorderLink()), known, enabled,
            static_cast<unsigned>(motBleClientEventMarkState()));
      }
      length = 0;
    } else if (length < sizeof(command) - 1) command[length++] = c;
  }
#endif
  motBleClientLoop();
  const uint32_t now = millis();
  if (startupSplashPhase != 0) {
    if (startupSplashPhase == 1 && now - startupSplashStartedMs >= 1000U) {
      startupSplashPhase = 2;
      lv_image_set_src(startupImage, &motVectorDescriptor);
    }
    if (now - startupSplashStartedMs >= 2000U) {
      startupSplashPhase = 0;
      loadPage(homePage());
    }
  } else {
    pollSideButton();
  }
  lv_timer_handler();
  if (millis() - lastRefreshMs >= kRefreshMs) {
    lastRefreshMs = millis();
    syncPresentationConfig();
    updatePowerPage();
    updateSpeedControlPage();
    updateJourneyPage();
    updatePositionPage();
    updateBatteryPage();
    updateChargingPage();
    updateVehicleBoardPage();
    updateSoftwareVersionsPage();
    updateStatusPage();
    updateSettingsPage();
#ifdef MOT_DISPLAY_SD_EXPORT
    updateRecorderFeedback(now);
#endif

    MotDisplayBle::TelemetryV1 telemetry{};
    uint32_t telemetryAgeMs = 0;
    if (motBleClientLatest(telemetry, telemetryAgeMs) &&
        (telemetry.flags & MotDisplayBle::kDataValid)) {
      const bool nowCharging = telemetry.flags & MotDisplayBle::kCharging;
      if (nowCharging != chargingBacklightActive) {
        chargingBacklightActive = nowCharging;
        chargingAwakeSinceMs = now;
        if (!nowCharging && backlightDimmed) {
          Set_Backlight(kNormalBacklight);
          backlightDimmed = false;
        }
      }
      if (nowCharging && !backlightDimmed &&
          now - chargingAwakeSinceMs >= kChargingDimMs) {
        Set_Backlight(kDimBacklight);
        backlightDimmed = true;
      }
      if (!motBleClientOtaRunning() && nowCharging != chargingHome) {
        chargingHome = nowCharging;
        loadPage(homePage());
      }
    }

    const uint32_t returnMs = currentPage == Page::Status
        ? kStatusPageReturnMs : kPageReturnMs;
    if (!motBleClientOtaRunning() && currentPage != homePage() &&
        millis() - lastPageSelectionMs >= returnMs) {
      loadPage(homePage());
    }
  }
  delay(5);
}
