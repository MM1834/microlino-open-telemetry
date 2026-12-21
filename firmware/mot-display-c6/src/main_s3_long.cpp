#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>
#ifdef MOT_DISPLAY_SD_PROBE
#include <SD.h>
#include <SPI.h>
#include <atomic>
#endif

#include "dualeye_fun_assets.h"
#include "mot_ble_client.h"
#include "s3_long_board.h"

namespace {

#ifndef MOT_DISPLAY_FIRMWARE_VERSION
#define MOT_DISPLAY_FIRMWARE_VERSION "MOT-DISPLAY-S3-LONG-PRE5"
#endif

constexpr char kTarget[] = "lilygo-t-display-s3-long";
constexpr char kVersion[] = MOT_DISPLAY_FIRMWARE_VERSION;
#ifdef MOT_DISPLAY_SD_PROBE
// Vendor S3 Long factory mapping. The panel owns SPI2; HSPI maps to SPI3.
constexpr int kCardCs = 38, kCardMosi = 39, kCardMiso = 41, kCardSck = 40;
std::atomic<bool> sdProbeRunning{false};

void runSdProbe(void *)
{
  SPIClass cardBus(HSPI);
  if (!cardBus.begin(kCardSck, kCardMiso, kCardMosi, kCardCs)) {
    Serial.println("SD probe: SPI3 unavailable");
  } else {
    if (SD.begin(kCardCs, cardBus, 1000000, "/sd-probe", 1, false)) {
      const auto type = SD.cardType();
      if (type == CARD_NONE) Serial.println("SD probe: no card");
      else Serial.printf("SD probe: mounted type=%u capacity_bytes=%llu\n",
                         static_cast<unsigned>(type),
                         static_cast<unsigned long long>(SD.cardSize()));
      SD.end();
    } else {
      Serial.println("SD probe: mount failed (card absent or unsupported)");
    }
    cardBus.end();
  }
  sdProbeRunning = false;
  vTaskDelete(nullptr);
}

void pollSdProbeConsole()
{
  static char command[16]{};
  static size_t length = 0;
  for (unsigned budget = 24; budget && Serial.available(); --budget) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      command[length] = '\0';
      if (strcmp(command, "sd probe") == 0 && !sdProbeRunning.exchange(true)) {
        if (xTaskCreate(runSdProbe, "sd-probe", 4096, nullptr, 1, nullptr) != pdPASS) {
          sdProbeRunning = false;
          Serial.println("SD probe: worker unavailable");
        }
      }
      length = 0;
    } else if (length < sizeof(command) - 1U) {
      command[length++] = c;
    }
  }
}
#endif
constexpr uint32_t kBackground = 0x080B0F;
constexpr uint32_t kPanel = 0x121A21;
constexpr uint32_t kText = 0xF3F6F8;
constexpr uint32_t kMuted = 0x7E8D98;
constexpr uint32_t kOrange = 0xFF9D22;
constexpr uint32_t kGreen = 0x20D9B5;
constexpr uint32_t kBlue = 0x3E9BFF;
constexpr uint32_t kRed = 0xFF4949;
constexpr uint32_t kTileJourney = 0x35B76F;
constexpr uint32_t kTileVehicle = 0x287FC4;
constexpr uint32_t kTileCharging = 0x13A69F;
constexpr uint32_t kTileSpeed = 0xE58D20;
constexpr uint32_t kTileStatus = 0x5268C9;
constexpr uint32_t kTileSettings = 0x747B83;
constexpr uint32_t kTileMot = 0xD9682B;
constexpr uint32_t kRefreshMs = 200;
constexpr uint32_t kEmergencyReleaseMs = 250;
constexpr uint32_t kDrivingPowerGraceMs = 700;
constexpr uint32_t kEmergencyHoldMs = 5000;
constexpr uint32_t kPairingHoldMs = 3000;
constexpr uint32_t kOtaHoldMs = 10000;
constexpr uint32_t kHomeTimeoutMs = 15000;
constexpr uint32_t kHomeDashboardDelayMs = 10000;
constexpr uint32_t kChargingDimMs = 120000;
constexpr uint8_t kDimBacklightPercent = 8;
constexpr int16_t kConsumptionBarMaxDeciKw = 200;
constexpr int16_t kRegenBarMaxDeciKw = 60;

enum class Page : uint8_t {
  Home, Journey, Battery, Charging, Status, SpeedControl, Settings, Position, Fun, Emergency
};

enum class HomeMode : uint8_t {
  MenuFixed = 0,
  Auto = 1,
  DriveFixed = 2,
};

lv_display_t *display = nullptr;
lv_indev_t *touch = nullptr;
lv_obj_t *home = nullptr;
lv_obj_t *detail = nullptr;
lv_obj_t *speedLabel = nullptr;
lv_obj_t *speedUnitLabel = nullptr;
lv_obj_t *socLabel = nullptr;
lv_obj_t *rangeLabel = nullptr;
lv_obj_t *powerLabel = nullptr;
lv_obj_t *stateLabel = nullptr;
lv_obj_t *efficiencyBar = nullptr;
lv_obj_t *detailTitle = nullptr;
lv_obj_t *detailBody = nullptr;
lv_obj_t *detailOtaWarning = nullptr;
lv_obj_t *detailOtaProgressBar = nullptr;
lv_obj_t *statusSpansGroup = nullptr;
lv_span_t *statusSpans[13]{};
lv_obj_t *emergencyBar = nullptr;
lv_obj_t *emergencyLeft = nullptr;
lv_obj_t *emergencyRight = nullptr;
lv_obj_t *emergencyTop = nullptr;
lv_obj_t *emergencySpeed = nullptr;
lv_obj_t *emergencySpeedUnit = nullptr;
lv_obj_t *emergencyPower = nullptr;
lv_obj_t *emergencyRange = nullptr;
lv_obj_t *emergencyAux = nullptr;
lv_obj_t *emergencyWarnings = nullptr;
lv_obj_t *chargeBar = nullptr;
lv_obj_t *homeChargeEnergy = nullptr;
lv_obj_t *homeChargeDetails = nullptr;
lv_obj_t *vehicleChart = nullptr;
lv_chart_series_t *vehicleVoltageSeries = nullptr;
lv_obj_t *detailDots = nullptr;
lv_obj_t *speedPanel = nullptr;
lv_obj_t *settingsPanel = nullptr;
lv_obj_t *funImage = nullptr;
lv_obj_t *funPhotoImage = nullptr;
lv_obj_t *speedWarningFrame = nullptr;
lv_obj_t *menuScroller = nullptr;
lv_obj_t *homeDrivePanel = nullptr;
lv_obj_t *homeSpeedPanel = nullptr;
lv_obj_t *homeDriveRangeValue = nullptr;
lv_obj_t *homeDriveRangeTarget = nullptr;
lv_obj_t *homeDriveAltitude = nullptr;
lv_obj_t *homeDriveJourney = nullptr;
lv_obj_t *homeDriveEfficiency = nullptr;
lv_obj_t *homeDriveHint = nullptr;
lv_obj_t *menuCaptionLabels[8]{};
lv_obj_t *speedChoices[6]{};
lv_obj_t *homeSpeedChoices[6]{};
lv_obj_t *settingValues[
#ifdef MOT_DISPLAY_SD_EXPORT
    6
#elif defined(MOT_DISPLAY_EVENTLOG_BENCH)
    5
#else
    4
#endif
]{};
lv_image_dsc_t motVectorDescriptor{};
lv_image_dsc_t microlinoPhotoDescriptor{};
Page currentPage = Page::Home;
Preferences preferences;
bool emergencyMode = false;
bool landscapeFlipped = false;
HomeMode homeMode = HomeMode::MenuFixed;
bool homeMenuVisible = true;
uint8_t detailSubpage = 0;
uint8_t speedLimitValue = 0;
bool speedWarningMuted = false;
bool speedWarningActive = false;
bool speedWarningCycleMuted = false;
uint8_t presentationLanguage = MotDisplayBle::kLanguageGerman;
uint8_t presentationUnits = MotDisplayBle::kUnitsMetric;
bool presentationConfigDirty = false;
uint16_t presentationRevision = 0;
uint32_t lastRefresh = 0;
uint32_t lastInteractionMs = 0;
uint32_t overspeedSinceMs = 0;
uint32_t menuLastMovedMs = 0;
uint32_t suppressMenuClicksUntilMs = 0;
uint32_t pendingMenuClickAtMs = 0;
Page pendingMenuPage = Page::Home;
bool pendingMenuClick = false;
bool rawTouchWasPressed = false;
bool rawTouchMoved = false;
uint16_t rawTouchStartX = 0;
uint16_t rawTouchStartY = 0;
uint32_t pressedAt = 0;
uint32_t gestureStartedAt = 0;
bool wasPressed = false;
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
constexpr uint32_t kEventHoldMs = 1450U;
constexpr uint16_t kHomeLiveTileWidth = 278;
bool eventHoldEligible = false;
bool eventHoldMoved = false;
uint16_t eventHoldX = 0, eventHoldY = 0, eventTouchY = 0;
uint32_t eventHoldStartMs = 0, eventHoldLastContactMs = 0;
lv_obj_t *eventFeedback = nullptr;
lv_obj_t *eventDot = nullptr;
MotEventMarkState lastEventFeedback = MotEventMarkState::Idle;
MotDisplayBle::EventRecorderPhase lastRecorderPhase = MotDisplayBle::kRecorderIdle;
uint32_t eventFeedbackUntil = 0;
#ifdef MOT_DISPLAY_SD_EXPORT
MotSdExportState lastSdState = MotSdExportState::Idle;
bool autoSdExportEnabled = false;
#endif
#endif
bool emergencyHoldHandled = false;
bool emergencyHoldEligible = false;
uint32_t emergencyLastContactMs = 0;
bool statusHoldHandled = false;
bool statusPairingHoldEvaluated = false;
bool touchPressed = false;
uint16_t touchX = 0;
bool startupSequence = false;
bool backlightDimmed = false;
bool consumeWakeTouch = false;
bool chargingBacklightActive = false;
bool chargingHome = false;
bool holdChargeSummary = false;
bool awaitingChargeSummary = false;
uint16_t previousChargeSequence = 0;
uint32_t chargingAwakeSinceMs = 0;

lv_color_t *bufferA = nullptr;
lv_color_t *bufferB = nullptr;
uint16_t *rotationBuffer = nullptr;

uint32_t lvTickMillis() { return millis(); }

void funImagePosition(void *object, int32_t offset) {
  lv_obj_align(static_cast<lv_obj_t *>(object), LV_ALIGN_CENTER, offset, 0);
}

void funImageParked(lv_anim_t *) {
  if (currentPage == Page::Fun && funPhotoImage)
    lv_obj_remove_flag(funPhotoImage, LV_OBJ_FLAG_HIDDEN);
}

void funImageReturnToCenter(lv_anim_t *) {
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, funImage);
  lv_anim_set_exec_cb(&animation, funImagePosition);
  lv_anim_set_values(&animation, -180, 44);
  lv_anim_set_duration(&animation, 800);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
  lv_anim_set_ready_cb(&animation, funImageParked);
  lv_anim_start(&animation);
}

void startFunImageAnimation() {
  if (!funImage) return;
  lv_anim_delete(funImage, funImagePosition);
  lv_obj_align(funImage, LV_ALIGN_CENTER, 180, 0);
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, funImage);
  lv_anim_set_exec_cb(&animation, funImagePosition);
  lv_anim_set_values(&animation, 180, -180);
  lv_anim_set_duration(&animation, 1200);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
  lv_anim_set_ready_cb(&animation, funImageReturnToCenter);
  lv_anim_start(&animation);
}

void flushDisplay(lv_display_t *disp, const lv_area_t *area, uint8_t *pixels) {
  const uint16_t width = area->x2 - area->x1 + 1;
  const uint16_t height = area->y2 - area->y1 + 1;
  lv_draw_sw_rgb565_swap(pixels, static_cast<uint32_t>(width) * height);
  const uint16_t *source = reinterpret_cast<uint16_t *>(pixels);
  // Logical 640 x 180 -> native 180 x 640, clockwise landscape.
  for (uint16_t y = 0; y < S3LongBoard::kHeight; ++y) {
    for (uint16_t x = 0; x < S3LongBoard::kWidth; ++x) {
      const size_t target = landscapeFlipped
          ? static_cast<size_t>(x) * 180U + (179U - y)
          : static_cast<size_t>(S3LongBoard::kWidth - 1 - x) * 180U + y;
      rotationBuffer[target] = source[y * S3LongBoard::kWidth + x];
    }
  }
  S3LongBoard::pushPixels(0, 0, 180, 640, rotationBuffer);
  lv_display_flush_ready(disp);
}

void readTouch(lv_indev_t *, lv_indev_data_t *data) {
  uint16_t x = 0;
  uint16_t y = 0;
  bool pressed = false;
  S3LongBoard::readTouch(x, y, pressed);
  if (pressed && backlightDimmed && !consumeWakeTouch) {
    S3LongBoard::setBacklight(100);
    backlightDimmed = false;
    consumeWakeTouch = true;
    chargingAwakeSinceMs = millis();
  }
  if (consumeWakeTouch) {
    data->state = LV_INDEV_STATE_RELEASED;
    touchPressed = false;
    rawTouchWasPressed = false;
    if (!pressed) consumeWakeTouch = false;
    return;
  }
  if (pressed && !rawTouchWasPressed) {
    rawTouchStartX = x;
    rawTouchStartY = y;
    rawTouchMoved = false;
  } else if (pressed && rawTouchWasPressed) {
    const int dx = abs(static_cast<int>(x) - static_cast<int>(rawTouchStartX));
    const int dy = abs(static_cast<int>(y) - static_cast<int>(rawTouchStartY));
    if (dx >= 6 || dy >= 6) {
      rawTouchMoved = true;
      pendingMenuClick = false;
    }
  } else if (!pressed && rawTouchWasPressed && rawTouchMoved) {
    suppressMenuClicksUntilMs = millis() + 250U;
    pendingMenuClick = false;
  }
  rawTouchWasPressed = pressed;
  touchPressed = pressed;
  if (pressed) {
    touchX = x;
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
    eventTouchY = y;
#endif
  }
  data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  if (pressed) {
    data->point.x = x;
    data->point.y = y;
  }
}

lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                uint32_t color, lv_align_t align, int x, int y) {
  lv_obj_t *object = lv_label_create(parent);
  lv_label_set_text(object, text);
  lv_obj_set_style_text_font(object, font, 0);
  lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
  lv_obj_align(object, align, x, y);
  return object;
}

void styleScreen(lv_obj_t *screen) {
  lv_obj_remove_style_all(screen);
  lv_obj_set_size(screen, S3LongBoard::kWidth, S3LongBoard::kHeight);
  lv_obj_set_style_bg_color(screen, lv_color_hex(kBackground), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
}

const char *textFor(const char *de, const char *en, const char *fr, const char *it) {
  switch (presentationLanguage) {
    case MotDisplayBle::kLanguageEnglish: return en;
    case MotDisplayBle::kLanguageFrench: return fr;
    case MotDisplayBle::kLanguageItalian: return it;
    default: return de;
  }
}

uint8_t subpageCount(Page page) {
  if (page == Page::Journey) return 2;
  if (page == Page::Battery || page == Page::Status) return 3;
  return 1;
}

void updateDots() {
  const uint8_t count = subpageCount(currentPage);
  if (count <= 1) {
    lv_label_set_text(detailDots, "");
    return;
  }
  String dots;
  for (uint8_t i = 0; i < count; ++i) {
    if (i) dots += "  ";
    dots += i == detailSubpage ? "O" : ".";
  }
  lv_label_set_text(detailDots, dots.c_str());
}

const char *pageName(Page page) {
  switch (page) {
    case Page::Journey: return textFor("FAHRT", "JOURNEY", "TRAJET", "VIAGGIO");
    case Page::Battery: return textFor("FAHRZEUG", "VEHICLE", "VEHICULE", "VEICOLO");
    case Page::Charging: return textFor("LADEN", "CHARGING", "CHARGE", "RICARICA");
    case Page::Status: return "MOT STATUS";
    case Page::SpeedControl: return textFor("TEMPOLIMIT", "SPEED LIMIT", "LIMITE", "LIMITE");
    case Page::Settings: return textFor("EINSTELLUNGEN", "SETTINGS", "REGLAGES", "IMPOSTAZIONI");
    case Page::Position: return textFor("POSITION", "POSITION", "POSITION", "POSIZIONE");
    case Page::Fun: return "MOT";
    case Page::Emergency:
      return textFor("FAHRANZEIGE", "DRIVING DISPLAY", "AFFICHAGE ROUTE", "DISPLAY GUIDA");
    default: return "MOT DISPLAY";
  }
}

void showHomeMenu(bool visible) {
  homeMenuVisible = visible;
  if (!menuScroller || !homeDrivePanel) return;
  if (homeSpeedPanel) {
    if (speedWarningActive && currentPage == Page::Home)
      lv_obj_remove_flag(homeSpeedPanel, LV_OBJ_FLAG_HIDDEN);
    else
      lv_obj_add_flag(homeSpeedPanel, LV_OBJ_FLAG_HIDDEN);
  }
  if (speedWarningActive && currentPage == Page::Home) {
    lv_obj_add_flag(menuScroller, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(homeDrivePanel, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  if (visible) {
    lv_obj_remove_flag(menuScroller, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(homeDrivePanel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_scroll_to_x(menuScroller, 0, LV_ANIM_OFF);
  } else {
    lv_obj_add_flag(menuScroller, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(homeDrivePanel, LV_OBJ_FLAG_HIDDEN);
  }
}

void setSpeedWarningActive(bool active) {
  if (speedWarningActive == active) return;
  speedWarningActive = active;
  if (!active) speedWarningCycleMuted = false;
  if (currentPage == Page::Home) showHomeMenu(homeMenuVisible);
}

void showEmergencyWidgets(bool visible) {
  lv_obj_t *widgets[] = {
      emergencyBar, emergencyLeft, emergencyRight, emergencyTop,
      emergencySpeed, emergencySpeedUnit, emergencyPower, emergencyRange,
      emergencyAux, emergencyWarnings,
  };
  for (lv_obj_t *widget : widgets) {
    if (!widget) continue;
    if (visible) lv_obj_remove_flag(widget, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(widget, LV_OBJ_FLAG_HIDDEN);
  }
}

void homeDashboardEvent(lv_event_t *) {
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
  if (eventHoldEligible && millis() - eventHoldStartMs >= kEventHoldMs) return;
#endif
  // The first touch only reveals the menu. A separate second touch is then
  // required to select a function, avoiding accidental actions while driving.
  showHomeMenu(true);
  lastInteractionMs = millis();
}

void showPage(Page page) {
  if (page != Page::Home) holdChargeSummary = false;
  currentPage = page;
  detailSubpage = 0;
  lastInteractionMs = millis();
  if (page == Page::Home) {
    showHomeMenu(chargingHome || holdChargeSummary || homeMode != HomeMode::DriveFixed);
    lv_screen_load(home);
    return;
  }
  lv_label_set_text(detailTitle, pageName(page));
  lv_label_set_text(detailBody, "Daten werden geladen ...");
  showEmergencyWidgets(false);
  lv_obj_add_flag(speedPanel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(funImage, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(funPhotoImage, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
  if (page == Page::Emergency) {
    lv_obj_add_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
    showEmergencyWidgets(true);
  }
  if (page == Page::SpeedControl) {
    lv_obj_add_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(speedPanel, LV_OBJ_FLAG_HIDDEN);
  } else if (page == Page::Settings) {
    lv_obj_add_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN);
  } else if (page == Page::Fun) {
    lv_obj_add_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(funImage, LV_OBJ_FLAG_HIDDEN);
    if (!startupSequence) {
      lv_image_set_src(funImage, &motVectorDescriptor);
      startFunImageAnimation();
    }
  }
  updateDots();
  lv_screen_load(detail);
}

void menuEvent(lv_event_t *event) {
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
  if (eventHoldEligible && millis() - eventHoldStartMs >= kEventHoldMs) return;
#endif
  if (rawTouchMoved || static_cast<int32_t>(millis() - suppressMenuClicksUntilMs) < 0)
    return;
  lastInteractionMs = millis();
  pendingMenuPage = static_cast<Page>(
      reinterpret_cast<uintptr_t>(lv_event_get_user_data(event)));
  pendingMenuClickAtMs = millis();
  pendingMenuClick = true;
}

void homeEvent(lv_event_t *) { showPage(Page::Home); }

void detailEvent(lv_event_t *) {
  const uint8_t count = subpageCount(currentPage);
  if (count > 1) {
    detailSubpage = static_cast<uint8_t>((detailSubpage + 1) % count);
    lastInteractionMs = millis();
    updateDots();
  }
}

void speedChoiceEvent(lv_event_t *event) {
  const uintptr_t value = reinterpret_cast<uintptr_t>(lv_event_get_user_data(event));
  if (value == 255U) speedWarningMuted = !speedWarningMuted;
  else speedLimitValue = static_cast<uint8_t>(value);
  preferences.putUChar("speedLimit", speedLimitValue);
  preferences.putBool("speedMute", speedWarningMuted);
  overspeedSinceMs = 0;
  speedWarningActive = false;
  speedWarningCycleMuted = false;
  showPage(Page::Home);
}

void liveSpeedWarningEvent(lv_event_t *) {
  if (!speedWarningActive || millis() - gestureStartedAt >= 1000U) return;
  speedWarningCycleMuted = true;
  lastInteractionMs = millis();
}

void updateLocalizedUi();

void settingEvent(lv_event_t *event) {
  const uintptr_t action = reinterpret_cast<uintptr_t>(lv_event_get_user_data(event));
#ifdef MOT_DISPLAY_SD_EXPORT
  if (action == 5) {
    autoSdExportEnabled = !autoSdExportEnabled;
    preferences.putBool("sdAuto", autoSdExportEnabled);
    motBleClientSetAutoSdExport(autoSdExportEnabled);
    lastInteractionMs = millis();
    return;
  }
#endif
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
  if (action == 4) {
    motBleClientCycleRecorderMode();
    lastInteractionMs = millis();
    return;
  }
#endif
  if (action == 0) presentationLanguage = static_cast<uint8_t>((presentationLanguage + 1U) % 4U);
  else if (action == 1) presentationUnits = presentationUnits == MotDisplayBle::kUnitsMetric
      ? MotDisplayBle::kUnitsUk : MotDisplayBle::kUnitsMetric;
  else if (action == 2) {
    landscapeFlipped = !landscapeFlipped;
    S3LongBoard::setLandscapeFlipped(landscapeFlipped);
    preferences.putBool("flipped", landscapeFlipped);
  } else {
    homeMode = static_cast<HomeMode>((static_cast<uint8_t>(homeMode) + 1U) % 3U);
    preferences.putUChar("homeMode", static_cast<uint8_t>(homeMode));
  }
  if (action <= 2) {
    preferences.putUChar("language", presentationLanguage);
    preferences.putUChar("units", presentationUnits);
    presentationConfigDirty = true;
  }
  updateLocalizedUi();
  lastInteractionMs = millis();
}

void menuScrollEvent(lv_event_t *) {
  menuLastMovedMs = millis();
  lastInteractionMs = menuLastMovedMs;
  suppressMenuClicksUntilMs = menuLastMovedMs + 250U;
  pendingMenuClick = false;
}

void updateLocalizedUi() {
  const char *captions[8];
  captions[0] = textFor("FAHRT", "JOURNEY", "TRAJET", "VIAGGIO");
  captions[1] = textFor("FAHRZEUG", "VEHICLE", "VEHICULE", "VEICOLO");
  captions[2] = textFor("LADEN", "CHARGE", "CHARGE", "RICARICA");
  captions[3] = textFor("TEMPO", "SPEED", "VITESSE", "VELOCITA");
  captions[4] = "STATUS";
  captions[5] = textFor("SETTINGS", "SETTINGS", "REGLAGES", "IMPOSTA");
  captions[6] = textFor("POSITION", "POSITION", "POSITION", "POSIZIONE");
  captions[7] = "MOT";
  for (uint8_t i = 0; i < 8; ++i) lv_label_set_text(menuCaptionLabels[i], captions[i]);
  if (homeDriveHint)
    lv_label_set_text(homeDriveHint,
        textFor("Tippen: MENU", "Tap: menu", "Toucher: menu", "Tocca: menu"));
  lv_label_set_text(detailTitle, pageName(currentPage));
}

lv_obj_t *menuButton(lv_obj_t *parent, const char *symbol, const char *caption,
                     int x, Page page, uint8_t slot, uint32_t tileColor) {
  lv_obj_t *button = lv_button_create(parent);
  lv_obj_set_pos(button, x, 32);
  lv_obj_set_size(button, 80, 80);
  lv_obj_set_style_radius(button, 20, LV_PART_MAIN);
  lv_obj_set_style_bg_color(button, lv_color_hex(tileColor), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_border_width(button, 0, LV_PART_MAIN);
  lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN);
  lv_obj_set_style_bg_color(button, lv_color_darken(lv_color_hex(tileColor), 45),
                            LV_PART_MAIN | LV_STATE_PRESSED);
  lv_obj_set_style_transform_width(button, -4, LV_PART_MAIN | LV_STATE_PRESSED);
  lv_obj_set_style_transform_height(button, -4, LV_PART_MAIN | LV_STATE_PRESSED);
  lv_obj_add_event_cb(button, menuEvent, LV_EVENT_CLICKED,
                      reinterpret_cast<void *>(static_cast<uintptr_t>(page)));
  label(button, symbol, &lv_font_montserrat_32, kText, LV_ALIGN_CENTER, 0, 0);
  const lv_font_t *captionFont = &lv_font_montserrat_14;
  lv_obj_t *captionLabel = lv_label_create(parent);
  lv_label_set_text(captionLabel, caption);
  lv_obj_set_pos(captionLabel, x, 120);
  lv_obj_set_size(captionLabel, 80, 22);
  lv_obj_set_style_text_font(captionLabel, captionFont, 0);
  lv_obj_set_style_text_color(captionLabel, lv_color_hex(kText), 0);
  menuCaptionLabels[slot] = captionLabel;
  lv_obj_set_style_text_align(captionLabel, LV_TEXT_ALIGN_CENTER, 0);
  return button;
}

void buildUi() {
  home = lv_obj_create(nullptr);
  styleScreen(home);

  lv_obj_t *live = lv_obj_create(home);
  lv_obj_remove_style_all(live);
  lv_obj_set_pos(live, 0, 0);
  lv_obj_set_size(live,
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
                  kHomeLiveTileWidth,
#else
                  278,
#endif
                  180);
  lv_obj_set_style_bg_color(live, lv_color_hex(0x0D1319), 0);
  lv_obj_set_style_bg_opa(live, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(live, 0, 0);
  lv_obj_clear_flag(live, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(live, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(live, liveSpeedWarningEvent, LV_EVENT_CLICKED, nullptr);
  speedWarningFrame = lv_obj_create(live);
  lv_obj_remove_style_all(speedWarningFrame);
  lv_obj_set_pos(speedWarningFrame, 2, 2);
  lv_obj_set_size(speedWarningFrame, 274, 176);
  lv_obj_set_style_border_width(speedWarningFrame, 5, 0);
  lv_obj_set_style_border_color(speedWarningFrame, lv_color_hex(kOrange), 0);
  lv_obj_set_style_radius(speedWarningFrame, 14, 0);
  lv_obj_add_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);

  socLabel = label(live, "SOC --%", &lv_font_montserrat_20, kText,
                   LV_ALIGN_TOP_LEFT, 18, 12);
  rangeLabel = label(live, "-- km", &lv_font_montserrat_16, kText,
                     LV_ALIGN_TOP_RIGHT, -14, 15);
  speedLabel = label(live, "--", &lv_font_montserrat_24, kText,
                     LV_ALIGN_RIGHT_MID, -14, -9);
  speedUnitLabel = label(live, "km/h", &lv_font_montserrat_16, kMuted,
                         LV_ALIGN_RIGHT_MID, -14, 17);
  powerLabel = label(live, "--.- kW", &lv_font_montserrat_32, kOrange,
                     LV_ALIGN_LEFT_MID, 18, -5);
  homeChargeEnergy = label(live, "", &lv_font_montserrat_14, kText,
                           LV_ALIGN_TOP_LEFT, 18, 105);
  homeChargeDetails = label(live, "", &lv_font_montserrat_14, kText,
                            LV_ALIGN_TOP_LEFT, 18, 120);
  lv_obj_add_flag(homeChargeEnergy, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(homeChargeDetails, LV_OBJ_FLAG_HIDDEN);
  efficiencyBar = lv_bar_create(live);
  lv_obj_set_pos(efficiencyBar, 18, 137);
  lv_obj_set_size(efficiencyBar, 242, 8);
  lv_bar_set_range(efficiencyBar, -200, 200);
  lv_bar_set_mode(efficiencyBar, LV_BAR_MODE_SYMMETRICAL);
  lv_bar_set_value(efficiencyBar, 0, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(efficiencyBar, lv_color_hex(0x26323A), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(efficiencyBar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(efficiencyBar, lv_color_hex(kOrange), LV_PART_INDICATOR);
  stateLabel = label(live, "SUCHE MOT", &lv_font_montserrat_14, kMuted,
                     LV_ALIGN_BOTTOM_LEFT, 18, -12);

  menuScroller = lv_obj_create(home);
  lv_obj_remove_style_all(menuScroller);
  lv_obj_set_pos(menuScroller, 278, 0);
  lv_obj_set_size(menuScroller, 362, 180);
  lv_obj_set_scroll_dir(menuScroller, LV_DIR_HOR);
  lv_obj_set_scroll_snap_x(menuScroller, LV_SCROLL_SNAP_START);
  lv_obj_add_event_cb(menuScroller, menuScrollEvent, LV_EVENT_SCROLL_END, nullptr);
  lv_obj_set_style_bg_color(menuScroller, lv_color_hex(kBackground), 0);
  lv_obj_set_style_bg_opa(menuScroller, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_right(menuScroller, 8, 0);
  menuButton(menuScroller, LV_SYMBOL_DRIVE, "FAHRT", 8, Page::Journey, 0,
             kTileJourney);
  menuButton(menuScroller, LV_SYMBOL_BATTERY_FULL, "FAHRZEUG", 94, Page::Battery, 1,
             kTileVehicle);
  menuButton(menuScroller, LV_SYMBOL_CHARGE, "LADEN", 180, Page::Charging, 2,
             kTileCharging);
  menuButton(menuScroller, LV_SYMBOL_BELL, "TEMPO", 266, Page::SpeedControl, 3,
             kTileSpeed);
  menuButton(menuScroller, LV_SYMBOL_WIFI, "STATUS", 352, Page::Status, 4,
             kTileStatus);
  menuButton(menuScroller, LV_SYMBOL_SETTINGS, "SETTINGS", 438, Page::Settings, 5,
             kTileSettings);
  menuButton(menuScroller, LV_SYMBOL_GPS, "POSITION", 524, Page::Position, 6,
             kTileStatus);
  menuButton(menuScroller, LV_SYMBOL_IMAGE, "MOT", 610, Page::Fun, 7,
             kTileMot);
  lv_obj_set_content_width(menuScroller, 698);
  label(home, "...", &lv_font_montserrat_16, kMuted, LV_ALIGN_BOTTOM_RIGHT, -8, -1);

  homeDrivePanel = lv_obj_create(home);
  lv_obj_remove_style_all(homeDrivePanel);
  lv_obj_set_pos(homeDrivePanel, 278, 0);
  lv_obj_set_size(homeDrivePanel, 362, 180);
  lv_obj_set_style_bg_color(homeDrivePanel, lv_color_hex(kPanel), 0);
  lv_obj_set_style_bg_opa(homeDrivePanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(homeDrivePanel, 0, 0);
  lv_obj_clear_flag(homeDrivePanel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(homeDrivePanel, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(homeDrivePanel, homeDashboardEvent, LV_EVENT_CLICKED, nullptr);
  homeDriveRangeTarget = label(homeDrivePanel, "km bis 0%", &lv_font_montserrat_16,
                               kMuted, LV_ALIGN_TOP_RIGHT, -18, 8);
  homeDriveRangeValue = label(homeDrivePanel, "--", &lv_font_montserrat_48,
                              kText, LV_ALIGN_TOP_RIGHT, -18, 27);
  homeDriveAltitude = label(homeDrivePanel, "HOEHE -- m", &lv_font_montserrat_16,
                            kText, LV_ALIGN_TOP_LEFT, 18, 75);
  homeDriveJourney = label(homeDrivePanel, "TRIP -- km  |  -- min",
                           &lv_font_montserrat_16, kText, LV_ALIGN_TOP_LEFT, 18, 101);
  homeDriveEfficiency = label(homeDrivePanel, "AVG --.- kWh/100  |  REKU --.- kW",
                              &lv_font_montserrat_16, kMuted,
                              LV_ALIGN_TOP_LEFT, 18, 128);
  homeDriveHint = label(homeDrivePanel,
        textFor("Tippen: MENU", "Tap: menu", "Toucher: menu", "Tocca: menu"),
        &lv_font_montserrat_14, kMuted, LV_ALIGN_BOTTOM_RIGHT, -16, -10);
  lv_obj_add_flag(homeDrivePanel, LV_OBJ_FLAG_HIDDEN);

  homeSpeedPanel = lv_obj_create(home);
  lv_obj_remove_style_all(homeSpeedPanel);
  lv_obj_set_pos(homeSpeedPanel, 278, 0);
  lv_obj_set_size(homeSpeedPanel, 362, 180);
  lv_obj_set_style_bg_color(homeSpeedPanel, lv_color_hex(kBackground), 0);
  lv_obj_set_style_bg_opa(homeSpeedPanel, LV_OPA_COVER, 0);
  label(homeSpeedPanel, "TEMPOLIMIT", &lv_font_montserrat_16, kOrange,
        LV_ALIGN_TOP_MID, 0, 4);
  const uint8_t homeSpeedValues[] = {30, 50, 60, 80, 0, 255};
  const char *homeSpeedTexts[] = {"30", "50", "60", "80", "AUS", "MUTE"};
  for (uint8_t i = 0; i < 6; ++i) {
    lv_obj_t *choice = lv_button_create(homeSpeedPanel);
    homeSpeedChoices[i] = choice;
    lv_obj_set_pos(choice, 8 + (i % 3) * 118, 26 + (i / 3) * 74);
    lv_obj_set_size(choice, 108, 64);
    lv_obj_set_style_radius(choice, 12, 0);
    lv_obj_set_style_bg_color(choice, lv_color_hex(kPanel), 0);
    lv_obj_set_style_border_color(choice, lv_color_hex(kMuted), 0);
    lv_obj_set_style_border_width(choice, 1, 0);
    lv_obj_add_event_cb(choice, speedChoiceEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(
                            static_cast<uintptr_t>(homeSpeedValues[i])));
    label(choice, homeSpeedTexts[i], &lv_font_montserrat_20, kText,
          LV_ALIGN_CENTER, 0, 0);
  }
  lv_obj_add_flag(homeSpeedPanel, LV_OBJ_FLAG_HIDDEN);

  detail = lv_obj_create(nullptr);
  styleScreen(detail);
  lv_obj_add_event_cb(detail, detailEvent, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *back = lv_button_create(detail);
  lv_obj_set_pos(back, 0, 0);
  lv_obj_set_size(back, 88, 180);
  lv_obj_set_style_radius(back, 0, 0);
  lv_obj_set_style_bg_color(back, lv_color_hex(kPanel), 0);
  lv_obj_add_event_cb(back, homeEvent, LV_EVENT_CLICKED, nullptr);
  label(back, LV_SYMBOL_HOME, &lv_font_montserrat_32, kBlue, LV_ALIGN_CENTER, 0, -12);
  label(back, "MENU", &lv_font_montserrat_16, kText, LV_ALIGN_BOTTOM_MID, 0, -28);
  detailTitle = label(detail, "MOT DISPLAY", &lv_font_montserrat_24, kText,
                      LV_ALIGN_TOP_LEFT, 112, 15);
  detailDots = label(detail, "", &lv_font_montserrat_16, kMuted,
                     LV_ALIGN_TOP_RIGHT, -24, 18);
  detailBody = label(detail, "Daten werden geladen ...", &lv_font_montserrat_20,
                     kMuted, LV_ALIGN_TOP_LEFT, 112, 62);
  lv_obj_set_width(detailBody, 500);
  detailOtaWarning = label(detail, "NICHT AUSSCHALTEN\nDATENFUNK PAUSIERT",
                           &lv_font_montserrat_20, 0xFFB000,
                           LV_ALIGN_TOP_LEFT, 112, 62);
  lv_obj_set_width(detailOtaWarning, 500);
  lv_obj_set_style_text_align(detailOtaWarning, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(detailOtaWarning, LV_OBJ_FLAG_HIDDEN);
  detailOtaProgressBar = lv_bar_create(detail);
  lv_obj_set_pos(detailOtaProgressBar, 112, 154);
  lv_obj_set_size(detailOtaProgressBar, 500, 12);
  lv_bar_set_range(detailOtaProgressBar, 0, 100);
  lv_bar_set_value(detailOtaProgressBar, 0, LV_ANIM_OFF);
  lv_obj_set_style_radius(detailOtaProgressBar, 6, LV_PART_MAIN);
  lv_obj_set_style_radius(detailOtaProgressBar, 6, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(
      detailOtaProgressBar, lv_color_hex(0x26323A), LV_PART_MAIN);
  lv_obj_set_style_bg_color(
      detailOtaProgressBar, lv_color_hex(kBlue), LV_PART_INDICATOR);
  lv_obj_add_flag(detailOtaProgressBar, LV_OBJ_FLAG_HIDDEN);
  statusSpansGroup = lv_spangroup_create(detail);
  lv_obj_set_pos(statusSpansGroup, 112, 62);
  lv_obj_set_size(statusSpansGroup, 510, 100);
  lv_spangroup_set_mode(statusSpansGroup, LV_SPAN_MODE_FIXED);
  for (lv_span_t *&span : statusSpans) {
    span = lv_spangroup_new_span(statusSpansGroup);
    lv_style_set_text_font(lv_span_get_style(span), &lv_font_montserrat_16);
    lv_style_set_text_color(lv_span_get_style(span), lv_color_hex(kMuted));
  }
  lv_obj_add_flag(statusSpansGroup, LV_OBJ_FLAG_HIDDEN);
  chargeBar = lv_bar_create(detail);
  lv_obj_set_pos(chargeBar, 112, 135);
  lv_obj_set_size(chargeBar, 500, 18);
  lv_bar_set_range(chargeBar, 0, 100);
  lv_obj_set_style_bg_color(chargeBar, lv_color_hex(0x26323A), LV_PART_MAIN);
  lv_obj_set_style_bg_color(chargeBar, lv_color_hex(kGreen), LV_PART_INDICATOR);
  lv_obj_add_flag(chargeBar, LV_OBJ_FLAG_HIDDEN);
  vehicleChart = lv_chart_create(detail);
  lv_obj_set_pos(vehicleChart, 390, 55);
  lv_obj_set_size(vehicleChart, 220, 90);
  lv_chart_set_type(vehicleChart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(vehicleChart, MotDisplayBle::kBoardVoltageHistorySamples);
  lv_chart_set_range(vehicleChart, LV_CHART_AXIS_PRIMARY_Y, 1150, 1500);
  lv_obj_set_style_bg_color(vehicleChart, lv_color_hex(kPanel), 0);
  lv_obj_set_style_border_width(vehicleChart, 0, 0);
  lv_obj_set_style_line_width(vehicleChart, 0, LV_PART_MAIN);
  vehicleVoltageSeries = lv_chart_add_series(vehicleChart, lv_color_hex(kGreen),
                                               LV_CHART_AXIS_PRIMARY_Y);
  lv_obj_add_flag(vehicleChart, LV_OBJ_FLAG_HIDDEN);

  speedPanel = lv_obj_create(detail);
  lv_obj_remove_style_all(speedPanel);
  lv_obj_set_pos(speedPanel, 105, 48);
  lv_obj_set_size(speedPanel, 520, 112);
  const uint8_t speedValues[] = {30, 50, 60, 80, 0, 255};
  const char *speedTexts[] = {"30", "50", "60", "80", "AUS", "MUTE"};
  for (uint8_t i = 0; i < 6; ++i) {
    lv_obj_t *choice = lv_button_create(speedPanel);
    speedChoices[i] = choice;
    lv_obj_set_pos(choice, (i % 3) * 170, (i / 3) * 56);
    lv_obj_set_size(choice, 158, 48);
    lv_obj_set_style_radius(choice, 12, 0);
    lv_obj_set_style_bg_color(choice, lv_color_hex(kPanel), 0);
    lv_obj_set_style_border_color(choice, lv_color_hex(kMuted), 0);
    lv_obj_set_style_border_width(choice, 1, 0);
    lv_obj_add_event_cb(choice, speedChoiceEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<uintptr_t>(speedValues[i])));
    label(choice, speedTexts[i], &lv_font_montserrat_20, kText, LV_ALIGN_CENTER, 0, 0);
  }
  lv_obj_add_flag(speedPanel, LV_OBJ_FLAG_HIDDEN);

  settingsPanel = lv_obj_create(detail);
  lv_obj_remove_style_all(settingsPanel);
  lv_obj_set_pos(settingsPanel, 105, 55);
  lv_obj_set_size(settingsPanel, 520, 90);
  const char *settingTexts[] = {"SPRACHE", "KM / MI", "0 / 180", "HOME"
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
      , "RECORDER"
#endif
#ifdef MOT_DISPLAY_SD_EXPORT
      , "SD\nEXPORT"
#endif
  };
  constexpr uint8_t settingCount = sizeof(settingTexts) / sizeof(settingTexts[0]);
  const int settingGap = 516 / settingCount;
  for (uint8_t i = 0; i < settingCount; ++i) {
    lv_obj_t *choice = lv_button_create(settingsPanel);
    lv_obj_set_pos(choice, i * settingGap, 0);
    lv_obj_set_size(choice, settingGap - 9, 76);
    lv_obj_set_style_radius(choice, 12, 0);
    lv_obj_set_style_bg_color(choice, lv_color_hex(kPanel), 0);
    lv_obj_add_event_cb(choice, settingEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
    const lv_font_t *font = &lv_font_montserrat_14;
#ifdef MOT_DISPLAY_SD_EXPORT
    if (i >= 4) font = &lv_font_montserrat_12;
#endif
    settingValues[i] = label(choice, settingTexts[i], font, kText, LV_ALIGN_CENTER, 0, 0);
  }
  lv_obj_add_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN);

  funImage = lv_image_create(detail);
  lv_image_set_src(funImage, &motVectorDescriptor);
  lv_image_set_scale(funImage, 192);  // 240 px -> 180 px
  lv_obj_align(funImage, LV_ALIGN_CENTER, 44, 0);
  lv_obj_add_flag(funImage, LV_OBJ_FLAG_HIDDEN);
  funPhotoImage = lv_image_create(detail);
  lv_image_set_src(funPhotoImage, &microlinoPhotoDescriptor);
  lv_image_set_scale(funPhotoImage, 192);
  lv_obj_align(funPhotoImage, LV_ALIGN_CENTER, 220, 0);
  lv_obj_add_flag(funPhotoImage, LV_OBJ_FLAG_HIDDEN);
  emergencyBar = lv_obj_create(detail);
  lv_obj_remove_style_all(emergencyBar);
  lv_obj_set_pos(emergencyBar, 100, 44);
  lv_obj_set_size(emergencyBar, 526, 128);
  lv_obj_set_style_bg_opa(emergencyBar, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(emergencyBar, lv_color_hex(kRed), 0);
  lv_obj_set_style_border_width(emergencyBar, 2, 0);
  lv_obj_set_style_radius(emergencyBar, 10, 0);
  lv_obj_clear_flag(emergencyBar, LV_OBJ_FLAG_CLICKABLE);
  label(emergencyBar, "5 s halten: Modus beenden", &lv_font_montserrat_14,
        kRed, LV_ALIGN_BOTTOM_RIGHT, -8, -3);
  emergencyLeft = label(detail, LV_SYMBOL_LEFT, &lv_font_montserrat_48, kMuted,
                        LV_ALIGN_TOP_LEFT, 108, 57);
  emergencyRight = label(detail, LV_SYMBOL_RIGHT, &lv_font_montserrat_48, kMuted,
                         LV_ALIGN_TOP_RIGHT, -18, 57);
  emergencyTop = label(detail, "SOC --%     -", &lv_font_montserrat_20, kText,
                       LV_ALIGN_TOP_MID, 32, 48);
  emergencySpeed = label(detail, "--", &lv_font_montserrat_48, kText,
                         LV_ALIGN_TOP_LEFT, 174, 72);
  emergencySpeedUnit = label(detail, "km/h", &lv_font_montserrat_16, kMuted,
                             LV_ALIGN_TOP_LEFT, 275, 101);
  emergencyPower = label(detail, "--.- kW", &lv_font_montserrat_32, kOrange,
                         LV_ALIGN_TOP_RIGHT, -92, 75);
  emergencyRange = label(detail, "-- km bis 0%", &lv_font_montserrat_20, kText,
                         LV_ALIGN_TOP_LEFT, 174, 130);
  emergencyAux = label(detail, "", &lv_font_montserrat_16, kOrange,
                       LV_ALIGN_TOP_RIGHT, -92, 50);
  emergencyWarnings = label(detail, "", &lv_font_montserrat_14, kRed,
                            LV_ALIGN_BOTTOM_LEFT, 108, -14);
  showEmergencyWidgets(false);
}

String tenths(int value, bool plus = false) {
  const bool negative = value < 0;
  const int absolute = abs(value);
  return String(negative ? "-" : (plus ? "+" : "")) + absolute / 10 + "." + absolute % 10;
}

String rangeToZero(const MotDisplayBle::TelemetryV1 &telemetry) {
  if (!(telemetry.flags & MotDisplayBle::kRangeValid))
    return presentationUnits == MotDisplayBle::kUnitsUk ? "-- mi bis 0%" : "-- km bis 0%";
  if (presentationUnits == MotDisplayBle::kUnitsUk)
    return String(static_cast<unsigned>(lroundf(telemetry.rangeToTargetKm * 0.621371F))) +
        " mi bis 0%";
  return String(telemetry.rangeToTargetKm) + " km bis 0%";
}

bool latestChargeSummary(MotDisplayBle::ChargeSummaryV1 &summary) {
  uint32_t age = 0;
  if (!motBleClientLatestChargeSummary(summary, age) ||
      !(summary.flags & MotDisplayBle::kChargeSummaryValid)) return false;
  if (awaitingChargeSummary && summary.sequence == previousChargeSequence) return false;
  awaitingChargeSummary = false;
  return true;
}

String summarySoc(const MotDisplayBle::ChargeSummaryV1 &summary, bool available) {
  if (!available || !(summary.flags & MotDisplayBle::kChargeSummarySocValid))
    return "SOC --%";
  return String("SOC ") + summary.startSocPercent + "% → " + summary.endSocPercent + "%";
}

String summaryEnergy(const MotDisplayBle::ChargeSummaryV1 &summary, bool available) {
  return available && (summary.flags & MotDisplayBle::kChargeSummaryEnergyValid)
      ? String(summary.energyChargedWh / 1000.0F, 2) + " kWh" : String("-- kWh");
}

String summaryDuration(const MotDisplayBle::ChargeSummaryV1 &summary, bool available) {
  return available && (summary.flags & MotDisplayBle::kChargeSummaryDurationValid)
      ? String(summary.durationMinutes) + " min" : String("-- min");
}

void updateHome() {
  MotDisplayBle::TelemetryV1 telemetry{};
  MotDisplayBle::DrivingStatusV1 driving{};
  MotDisplayBle::ExtendedTelemetryV1 extended{};
  MotDisplayBle::LocationV1 location{};
  MotDisplayBle::RangeEstimateV1 rangeEstimate{};
  uint32_t telemetryAge = 0;
  uint32_t drivingAge = 0;
  uint32_t extendedAge = 0;
  uint32_t locationAge = 0;
  uint32_t rangeEstimateAge = 0;
  const bool hasTelemetry = motBleClientLatest(telemetry, telemetryAge);
  const bool hasDriving = motBleClientLatestDriving(driving, drivingAge);
  const bool hasExtended = motBleClientLatestExtended(extended, extendedAge);
  const bool hasLocation = motBleClientLatestLocation(location, locationAge);
  const bool hasRangeEstimate = motBleClientLatestRangeEstimate(
      rangeEstimate, rangeEstimateAge);
  const bool cloudRangeValid = hasRangeEstimate &&
      (rangeEstimate.flags & MotDisplayBle::kRangeEstimateValid) &&
      (rangeEstimate.flags & MotDisplayBle::kRangeEstimateCloudProfile);
  const bool charging = chargingHome;
  const char *connection = motBleClientStatus();
  const bool connected = strcmp(connection, "MOT VERBUNDEN") == 0;
  const uint32_t now = millis();
  static MotDisplayBle::TelemetryV1 lastDrivingPower{};
  static uint32_t lastDrivingPowerMs = 0;
  static bool haveDrivingPower = false;
  bool powerValid = hasTelemetry && (telemetry.flags & MotDisplayBle::kDataValid) &&
      (!charging || (telemetry.flags & MotDisplayBle::kCharging));
  MotDisplayBle::TelemetryV1 powerTelemetry = telemetry;
  if (!connected || charging || chargingHome) {
    haveDrivingPower = false;
  } else if (powerValid) {
    lastDrivingPower = telemetry;
    lastDrivingPowerMs = now - telemetryAge;
    haveDrivingPower = true;
  } else if (haveDrivingPower && now - lastDrivingPowerMs <= kDrivingPowerGraceMs) {
    powerTelemetry = lastDrivingPower;
    powerValid = true;
  }
  const bool socValid = hasTelemetry && (telemetry.flags & MotDisplayBle::kSocValid);
  for (auto *label : {speedLabel, speedUnitLabel}) {
    if (charging) lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);
  }
  for (auto *label : {homeChargeEnergy, homeChargeDetails}) {
    if (charging) lv_obj_remove_flag(label, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
  }
  if (charging) {
    lv_label_set_text_fmt(socLabel, "LADEN  ·  SOC %s",
                          socValid ? (String(telemetry.socPercent) + "%").c_str() : "--%");
    const bool chargeValid = hasExtended && (extended.flags & MotDisplayBle::kChargeValid);
    if (chargeValid) {
      powerTelemetry.powerDeciKw = extended.chargePowerDeciKw;
      powerValid = true;
    }
    const String energy = chargeValid && (extended.flags & MotDisplayBle::kChargeEnergyValid)
        ? String(extended.chargeEnergyWh / 1000.0F, 2) : String("--");
    const String target = chargeValid && (extended.flags & MotDisplayBle::kChargeTargetValid)
        ? String(extended.chargeTargetSocPercent) : String("--");
    const String remaining = chargeValid && (extended.flags & MotDisplayBle::kChargeRemainingValid)
        ? String(extended.chargeRemainingMinutes) : String("--");
    lv_label_set_text(homeChargeEnergy,
        (String(textFor("Energie", "Energy", "Énergie", "Energia")) + " " + energy + " kWh").c_str());
    lv_label_set_text(homeChargeDetails,
        (String(textFor("Ziel", "Target", "Cible", "Obiettivo")) + " " + target +
         "%  ·  " + textFor("Rest", "Left", "Reste", "Restano") + " " + remaining + " min").c_str());
    lv_obj_add_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);
    overspeedSinceMs = 0;
    setSpeedWarningActive(false);
    lv_bar_set_mode(efficiencyBar, LV_BAR_MODE_NORMAL);
    lv_bar_set_range(efficiencyBar, 0, 100);
    lv_bar_set_value(efficiencyBar, socValid ? telemetry.socPercent : 0, LV_ANIM_ON);
    lv_obj_set_style_bg_color(efficiencyBar, lv_color_hex(kGreen), LV_PART_INDICATOR);
    lv_label_set_text(rangeLabel, "");
  } else {
    lv_label_set_text(speedUnitLabel,
                      presentationUnits == MotDisplayBle::kUnitsUk ? "mph" : "km/h");
    if (socValid) lv_label_set_text_fmt(socLabel, "SOC %u%%", telemetry.socPercent);
    else lv_label_set_text(socLabel, "SOC --%");
    lv_bar_set_mode(efficiencyBar, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_range(efficiencyBar, -kConsumptionBarMaxDeciKw,
                     kConsumptionBarMaxDeciKw);
    const long shownRange = cloudRangeValid
        ? lroundf(rangeEstimate.rangeToTargetKm *
                  (presentationUnits == MotDisplayBle::kUnitsUk ? 0.621371F : 1.0F))
        : hasTelemetry && (telemetry.flags & MotDisplayBle::kRangeValid)
            ? lroundf(telemetry.rangeToTargetKm *
                      (presentationUnits == MotDisplayBle::kUnitsUk ? 0.621371F : 1.0F))
            : -1;
    const uint8_t rangeTarget = cloudRangeValid ? rangeEstimate.targetSocPercent : 0;
    const String range = (shownRange >= 0 ? String(shownRange) : String("--")) +
        (presentationUnits == MotDisplayBle::kUnitsUk ? " mi bis " : " km bis ") +
        String(rangeTarget) + "%";
    lv_label_set_text(rangeLabel, range.c_str());
  }
  if (!charging && hasDriving && (driving.flags & MotDisplayBle::kDrivingSpeedValid)) {
    const float speed = driving.speedDeciKmh / 10.0F *
        (presentationUnits == MotDisplayBle::kUnitsUk ? 0.621371F : 1.0F);
    lv_label_set_text_fmt(speedLabel, "%u", static_cast<unsigned>(lroundf(speed)));
    const float tolerance = speedLimitValue == 30 ? 2.0F : 3.0F;
    if (speedLimitValue && speed > speedLimitValue + tolerance) {
      if (!overspeedSinceMs) overspeedSinceMs = millis();
      const bool active = millis() - overspeedSinceMs >= 1500U;
      setSpeedWarningActive(active);
      if (active && ((millis() / 350U) & 1U) == 0)
        lv_obj_remove_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);
      else
        lv_obj_add_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);
    } else {
      overspeedSinceMs = 0;
      setSpeedWarningActive(false);
      lv_obj_add_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);
    }
  } else if (!charging) {
    lv_label_set_text(speedLabel, "--");
    setSpeedWarningActive(false);
    lv_obj_add_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);
  }
  if (powerValid) {
    const int shown = charging ? abs(powerTelemetry.powerDeciKw) : powerTelemetry.powerDeciKw;
    const String text = tenths(shown, true) + " kW";
    lv_label_set_text(powerLabel, text.c_str());
    const uint32_t color = charging ? kGreen :
        ((powerTelemetry.flags & MotDisplayBle::kRegenerating) ? kGreen : kOrange);
    lv_obj_set_style_text_color(powerLabel, lv_color_hex(color), 0);
    if (!charging) {
      const int16_t barValue = powerTelemetry.powerDeciKw < 0
          ? static_cast<int16_t>(constrain(
                static_cast<int32_t>(powerTelemetry.powerDeciKw) *
                    kConsumptionBarMaxDeciKw / kRegenBarMaxDeciKw,
                -kConsumptionBarMaxDeciKw, 0L))
          : static_cast<int16_t>(constrain(
                powerTelemetry.powerDeciKw, 0, kConsumptionBarMaxDeciKw));
      lv_bar_set_value(efficiencyBar, barValue, LV_ANIM_OFF);
      lv_obj_set_style_bg_color(efficiencyBar, lv_color_hex(color), LV_PART_INDICATOR);
    }
  } else {
    lv_label_set_text(powerLabel, "--.- kW");
    if (!charging) lv_bar_set_value(efficiencyBar, 0, LV_ANIM_OFF);
  }
  if (holdChargeSummary && !charging) {
    MotDisplayBle::ChargeSummaryV1 summary{};
    const bool available = latestChargeSummary(summary);
    const bool endSocValid = available && (summary.flags & MotDisplayBle::kChargeSummarySocValid);
    lv_label_set_text(socLabel, textFor("LETZTE LADUNG", "LAST CHARGE", "DERNIÈRE CHARGE", "ULTIMA RICARICA"));
    lv_label_set_text(rangeLabel, "");
    lv_label_set_text(powerLabel, summaryEnergy(summary, available).c_str());
    lv_obj_set_style_text_color(powerLabel, lv_color_hex(kGreen), 0);
    lv_obj_add_flag(speedLabel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(speedUnitLabel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(speedWarningFrame, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(homeChargeEnergy, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(homeChargeDetails, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(homeChargeEnergy, summarySoc(summary, available).c_str());
    lv_label_set_text(homeChargeDetails, summaryDuration(summary, available).c_str());
    lv_bar_set_mode(efficiencyBar, LV_BAR_MODE_NORMAL);
    lv_bar_set_range(efficiencyBar, 0, 100);
    lv_bar_set_value(efficiencyBar, endSocValid ? summary.endSocPercent : 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(efficiencyBar, lv_color_hex(kGreen), LV_PART_INDICATOR);
  }

  const long shownHomeRange = cloudRangeValid
      ? lroundf(rangeEstimate.rangeToTargetKm *
                (presentationUnits == MotDisplayBle::kUnitsUk ? 0.621371F : 1.0F))
      : hasTelemetry && (telemetry.flags & MotDisplayBle::kRangeValid)
          ? lroundf(telemetry.rangeToTargetKm *
                    (presentationUnits == MotDisplayBle::kUnitsUk ? 0.621371F : 1.0F))
          : -1;
  const String homeRange = shownHomeRange >= 0 ? String(shownHomeRange) : String("--");
  lv_label_set_text(homeDriveRangeValue, homeRange.c_str());
  const uint8_t homeTargetSoc = cloudRangeValid ? rangeEstimate.targetSocPercent : 0;
  const String targetText =
      String(presentationUnits == MotDisplayBle::kUnitsUk ? "mi " : "km ") +
      textFor("bis ", "to ", "à ", "a ") +
      String(homeTargetSoc) + "%";
  lv_label_set_text(homeDriveRangeTarget, targetText.c_str());
  lv_obj_set_style_text_color(homeDriveRangeTarget,
      lv_color_hex(cloudRangeValid ? kGreen : kMuted), 0);

  const bool altitudeValid = hasLocation &&
      (location.flags & MotDisplayBle::kLocationAltitudeValid);
  const long shownAltitude = altitudeValid
      ? lroundf(location.altitudeMeters *
                (presentationUnits == MotDisplayBle::kUnitsUk ? 3.28084F : 1.0F))
      : 0;
  const String altitudeText = textFor("HOEHE ", "ALTITUDE ", "ALTITUDE ", "ALTITUDINE ") +
      (altitudeValid ? String(shownAltitude) : String("--")) +
      (presentationUnits == MotDisplayBle::kUnitsUk ? " ft" : " m");
  lv_label_set_text(homeDriveAltitude, altitudeText.c_str());

  const bool journeyValid = hasExtended &&
      (extended.flags & MotDisplayBle::kJourneyValid);
  const float shownDistance = journeyValid
      ? extended.journeyDistanceDeciKm / 10.0F *
            (presentationUnits == MotDisplayBle::kUnitsUk ? 0.621371F : 1.0F)
      : 0.0F;
  const String journeyText = String("TRIP ") +
      (journeyValid ? String(shownDistance, 1) : String("--")) +
      (presentationUnits == MotDisplayBle::kUnitsUk ? " mi  |  " : " km  |  ") +
      (journeyValid ? String(extended.journeyDurationMinutes) : String("--")) + " min";
  lv_label_set_text(homeDriveJourney, journeyText.c_str());

  const bool consumptionValid = journeyValid &&
      (extended.flags & MotDisplayBle::kJourneyConsumptionValid);
  const bool regenValid = journeyValid &&
      (extended.flags & MotDisplayBle::kRegenPeakValid);
  const float consumption = consumptionValid
      ? extended.journeyConsumptionDeciKwhPer100Km / 10.0F *
            (presentationUnits == MotDisplayBle::kUnitsUk ? 1.609344F : 1.0F)
      : 0.0F;
  const String efficiencyText = String("AVG ") +
      (consumptionValid ? String(consumption, 1) : String("--.-")) +
      (presentationUnits == MotDisplayBle::kUnitsUk ? " kWh/100mi  |  REKU "
                                                    : " kWh/100  |  REKU ") +
      (regenValid ? tenths(extended.regenPeakDeciKw) : String("--.-")) + " kW";
  lv_label_set_text(homeDriveEfficiency, efficiencyText.c_str());
  MotDisplayBle::StatusV1 status{};
  uint32_t statusAge = 0;
  if (connected) {
    const bool statusValid = motBleClientLatestStatus(status, statusAge);
    const char *cloud = !statusValid ? "AWS --" :
        (status.flags & MotDisplayBle::kAwsConnected) ? "AWS" :
        textFor("KEIN AWS", "NO AWS", "SANS AWS", "SENZA AWS");
    lv_label_set_text_fmt(stateLabel, "%s | %s",
        textFor("MOT VERBUNDEN", "MOT CONNECTED", "MOT CONNECTE", "MOT CONNESSO"),
        cloud);
  } else {
    lv_label_set_text(stateLabel, connection);
  }
  lv_obj_set_style_text_color(stateLabel, lv_color_hex(kMuted), 0);
  bool lowStart = false;
  const uint16_t startMv = motBleClientStartMillivolts(lowStart);
  if (lowStart && startMv) {
    const String warning = String(textFor("START 12 V NIEDRIG", "START 12 V LOW",
        "12 V DEMARRAGE BAS", "12 V AVVIO BASSA")) + " " + String(startMv / 1000.0F, 2) + " V";
    lv_label_set_text(stateLabel, warning.c_str());
    lv_obj_set_style_text_color(stateLabel, lv_color_hex(kRed), 0);
  } else if (const uint16_t mv = motBleClientVehicleMillivolts()) {
    const String status = String(lv_label_get_text(stateLabel)) +
        " | " + String(mv / 1000.0F, 2) + " V";
    lv_label_set_text(stateLabel, status.c_str());
    if (mv < 12500) lv_obj_set_style_text_color(stateLabel, lv_color_hex(kRed), 0);
  }
}

void updateDetail() {
  MotDisplayBle::TelemetryV1 telemetry{};
  MotDisplayBle::ExtendedTelemetryV1 extended{};
  MotDisplayBle::DrivingStatusV1 driving{};
  MotDisplayBle::StatusV1 status{};
  uint32_t age = 0;
  const bool hasTelemetry = motBleClientLatest(telemetry, age);
  const bool hasExtended = motBleClientLatestExtended(extended, age);
  const bool hasDriving = motBleClientLatestDriving(driving, age);
  const bool hasStatus = motBleClientLatestStatus(status, age);
  MotDisplayBle::VehicleBoardNetworkV1 board{};
  const bool hasBoard = motBleClientLatestVehicleBoardNetwork(board, age);
  MotDisplayBle::VehicleBoardTemperatureV1 boardTemperature{};
  uint32_t boardTemperatureAge = 0;
  const bool hasBoardTemperature = motBleClientLatestVehicleBoardTemperature(
      boardTemperature, boardTemperatureAge) &&
      (boardTemperature.flags & MotDisplayBle::kBoardTemperatureValid) &&
      !(boardTemperature.flags & MotDisplayBle::kBoardTemperatureStale);
  MotDisplayBle::JourneyAltitudeV1 altitude{};
  const bool hasAltitude = motBleClientLatestJourneyAltitude(altitude, age);
  MotDisplayBle::LocationV1 location{};
  uint32_t locationReceivedAge = 0;
  const bool hasLocation = motBleClientLatestLocation(location, locationReceivedAge);
  MotDisplayBle::SoftwareVersionsV1 versions{};
  const bool hasVersions = motBleClientLatestSoftwareVersions(versions, age);
  MotDisplayBle::RangeEstimateV1 rangeEstimate{};
  uint32_t rangeEstimateAge = 0;
  const bool hasRangeEstimate = motBleClientLatestRangeEstimate(
      rangeEstimate, rangeEstimateAge);
  const bool cloudRangeValid = hasRangeEstimate &&
      (rangeEstimate.flags & MotDisplayBle::kRangeEstimateValid) &&
      (rangeEstimate.flags & MotDisplayBle::kRangeEstimateCloudProfile);
  lv_obj_add_flag(chargeBar, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(vehicleChart, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(statusSpansGroup, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(detailOtaProgressBar, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_width(detailBody, 500);
  if (motBleClientOtaRunning()) {
    const uint8_t otaProgress = motBleClientOtaProgress();
    lv_label_set_text(detailTitle, "MOT UPDATE");
    lv_obj_remove_flag(detailOtaWarning, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(detailOtaProgressBar, LV_OBJ_FLAG_HIDDEN);
    lv_bar_set_value(detailOtaProgressBar, otaProgress, LV_ANIM_OFF);
    lv_obj_set_style_text_align(detailBody, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(detailBody, 112, 108);
    lv_obj_set_width(detailBody, 500);
    lv_label_set_text_fmt(detailBody,
        "UPDATE %u%%\n%s",
        otaProgress, motBleClientOtaStatus());
    return;
  }
  lv_obj_add_flag(detailOtaWarning, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_pos(detailBody, 112, 62);
  lv_obj_set_width(detailBody, 500);
  lv_obj_set_style_text_align(detailBody, LV_TEXT_ALIGN_LEFT, 0);
  if (currentPage == Page::SpeedControl) {
    const uint8_t values[] = {30, 50, 60, 80, 0, 255};
    for (uint8_t i = 0; i < 6; ++i) {
      const bool selected = values[i] == 255 ? speedWarningMuted : speedLimitValue == values[i];
      lv_obj_set_style_border_color(speedChoices[i],
          lv_color_hex(selected ? kOrange : kMuted), 0);
      lv_obj_set_style_border_width(speedChoices[i], selected ? 3 : 1, 0);
    }
  }
  if (homeSpeedPanel) {
    const uint8_t values[] = {30, 50, 60, 80, 0, 255};
    for (uint8_t i = 0; i < 6; ++i) {
      const bool selected = values[i] == 255
          ? (speedWarningMuted || speedWarningCycleMuted)
          : speedLimitValue == values[i];
      lv_obj_set_style_border_color(homeSpeedChoices[i],
          lv_color_hex(selected ? kOrange : kMuted), 0);
      lv_obj_set_style_border_width(homeSpeedChoices[i], selected ? 3 : 1, 0);
    }
  }
  if (currentPage == Page::Settings) {
    static const char *languages[] = {"DEUTSCH", "ENGLISH", "FRANCAIS", "ITALIANO"};
    lv_label_set_text_fmt(settingValues[0], "%s\n%s",
                          textFor("SPRACHE", "LANGUAGE", "LANGUE", "LINGUA"),
                          languages[presentationLanguage]);
    lv_label_set_text_fmt(settingValues[1], "%s\n%s",
                          textFor("EINHEIT", "UNITS", "UNITES", "UNITA"),
                          presentationUnits == MotDisplayBle::kUnitsUk ? "MI / MPH" : "KM / KMH");
    lv_label_set_text_fmt(settingValues[2], "%s\n%s",
                          textFor("DREHUNG", "ROTATION", "ROTATION", "ROTAZIONE"),
                          landscapeFlipped ? "180" : "0");
    const char *homeModeName = homeMode == HomeMode::MenuFixed
        ? textFor("MENU FIX", "MENU FIXED", "MENU FIXE", "MENU FISSO")
        : homeMode == HomeMode::Auto
            ? "AUTO"
            : textFor("FAHRT FIX", "DRIVE FIXED", "ROUTE FIXE", "GUIDA FISSA");
    lv_label_set_text_fmt(settingValues[3], "%s\n%s",
                          textFor("HOME", "HOME", "ACCUEIL", "HOME"), homeModeName);
  }
  String body;
  switch (currentPage) {
    case Page::Journey:
      if (detailSubpage == 0) {
        body = hasExtended ? String("Strecke  ") + tenths(extended.journeyDistanceDeciKm) +
            " km     Dauer  " + extended.journeyDurationMinutes + " min\nVerbrauch  " +
            tenths(extended.journeyConsumptionDeciKwhPer100Km) +
            " kWh/100 km     Reku max  " + tenths(extended.regenPeakDeciKw) + " kW" :
            "Noch keine Fahrtdaten";
      } else {
        body = hasAltitude && (altitude.flags & MotDisplayBle::kJourneyAltitudeValid)
            ? String("HOEHE  ") + altitude.altitudeMeters + " m\nAufstieg  +" +
                altitude.ascentMeters + " m     Abstieg  -" + altitude.descentMeters + " m"
            : "Hoehendaten noch nicht verfuegbar";
      }
      {
        bool lowStart = false;
        const uint16_t mv = motBleClientStartMillivolts(lowStart);
        if (lowStart && mv)
          body += String("\n") + textFor("START NIEDRIG", "START LOW", "DEMARRAGE BAS", "AVVIO BASSO") +
              " " + String(mv / 1000.0F, 2) + " V";
      }
      break;
    case Page::Battery:
      if (detailSubpage == 0) {
        body = hasBoard ? String("REIFENDRUCK  kPa\nVORNE     ") +
            board.tyrePressureKpa[0] + "        " + board.tyrePressureKpa[1] +
            "\nHINTEN    " + board.tyrePressureKpa[2] + "        " +
            board.tyrePressureKpa[3] : "Reifendruck noch nicht verfuegbar";
      } else if (detailSubpage == 1) {
        lv_obj_set_width(detailBody, 260);
        if (hasBoard) {
          body = String("BatMon  ") + ((board.flags & MotDisplayBle::kBoardVoltageValid)
              ? String(board.voltageCentiV / 100.0F, 2) + " V" : "--");
          if (board.flags & MotDisplayBle::kBoardVoltageBoundsValid)
            body += String("\nMIN ") + String(board.minimumCentiV / 100.0F, 2) +
                " V   MAX " + String(board.maximumCentiV / 100.0F, 2) + " V";
          body += String("\nBM6 TEMP  ") +
              (hasBoardTemperature
                  ? String(boardTemperature.temperatureDeciC / 10.0F, 1) + " C"
                  : "-- C");
        } else body = "12-V-Daten noch nicht verfuegbar";
        if (const uint16_t mv = motBleClientVehicleMillivolts())
          body = String("OBD 12 V  ") + String(mv / 1000.0F, 2) + " V\n" + body;
        bool lowStart = false;
        bool startStale = false;
        if (const uint16_t mv = motBleClientStartInfoMillivolts(lowStart, startStale))
          body += String("\n") + (startStale
          ? textFor("Letzter Start ", "Last start ", "Dernier dem. ", "Ultimo avvio ")
          : "Start ") +
              String(mv / 1000.0F, 2) + (lowStart ? " V !" : " V");
        if ((board.flags & MotDisplayBle::kBoardVoltageHistoryValid) && board.historyCount) {
          lv_obj_remove_flag(vehicleChart, LV_OBJ_FLAG_HIDDEN);
          for (uint8_t i = 0; i < MotDisplayBle::kBoardVoltageHistorySamples; ++i) {
            const int value = i < board.historyCount ? board.historyCentiV[i] : LV_CHART_POINT_NONE;
            lv_chart_set_value_by_id(vehicleChart, vehicleVoltageSeries, i, value);
          }
          lv_chart_refresh(vehicleChart);
        }
      } else {
        body = hasExtended && (extended.flags & MotDisplayBle::kBatteryValuesValid)
            ? String("TRAKTIONSBATTERIE\nPack  ") +
                String(extended.packVoltageDeciV / 10.0F, 1) + " V     Strom  " +
                String(extended.packCurrentDeciA / 10.0F, 1) + " A\nSOH  " +
                String(extended.sohHundredths / 100.0F, 1) + "%     Delta  " +
                extended.cellDeltaMv + " mV"
            : "Traktionsbatterie-Daten noch nicht verfuegbar";
      }
      break;
    case Page::Charging:
      if (!chargingHome) {
        MotDisplayBle::ChargeSummaryV1 summary{};
        const bool available = latestChargeSummary(summary);
        lv_label_set_text(detailTitle, textFor("LETZTE LADUNG", "LAST CHARGE", "DERNIÈRE CHARGE", "ULTIMA RICARICA"));
        body = summarySoc(summary, available) + "\n" +
            summaryEnergy(summary, available) + "     " + summaryDuration(summary, available);
        break;
      }
      lv_label_set_text(detailTitle, pageName(Page::Charging));
      body = hasTelemetry ? String("SOC  ") + telemetry.socPercent + "%" : "SOC  --%";
      if (hasExtended) body += String("     Leistung  ") + extended.chargePowerDeciKw / 10.0F +
          " kW\nEnergie  " + String(extended.chargeEnergyWh / 1000.0F, 2) +
          " kWh     Ziel  " + extended.chargeTargetSocPercent + "%     Rest  " +
          extended.chargeRemainingMinutes + " min";
      lv_bar_set_value(chargeBar,
                       hasTelemetry && (telemetry.flags & MotDisplayBle::kSocValid)
                           ? telemetry.socPercent : 0,
                       LV_ANIM_ON);
      lv_obj_remove_flag(chargeBar, LV_OBJ_FLAG_HIDDEN);
      break;
    case Page::Status:
      if (detailSubpage == 0) {
        body = "";
        lv_obj_add_flag(detailBody, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(statusSpansGroup, LV_OBJ_FLAG_HIDDEN);
        const char *connectionStatus = motBleClientStatus();
        if (strcmp(connectionStatus, "MOT VERBUNDEN") == 0)
          connectionStatus = textFor("MOT VERBUNDEN", "MOT CONNECTED",
                                     "MOT CONNECTE", "MOT CONNESSO");
        lv_span_set_text(statusSpans[0], connectionStatus);
        lv_style_set_text_color(lv_span_get_style(statusSpans[0]),
                                lv_color_hex(hasStatus ? kGreen : kOrange));
        lv_span_set_text(statusSpans[1], "\nWIFI 1  ");
        if (hasStatus) {
          const bool wifi1Active = status.flags & MotDisplayBle::kWifi1Active;
          const bool wifi2Active = status.flags & MotDisplayBle::kWifi2Active;
          const bool apActive = status.flags2 & MotDisplayBle::kAccessPointActive;
          const bool awsConnected = status.flags & MotDisplayBle::kAwsConnected;
          lv_span_set_text(statusSpans[2], status.wifi1Name);
          lv_span_set_text(statusSpans[3], wifi1Active
              ? textFor("  AKTIV", "  ACTIVE", "  ACTIF", "  ATTIVO")
              : textFor("  nicht aktiv", "  inactive", "  inactif", "  non attivo"));
          lv_style_set_text_color(lv_span_get_style(statusSpans[3]),
                                  lv_color_hex(wifi1Active ? kGreen : kMuted));
          lv_span_set_text(statusSpans[4], "     WIFI 2  ");
          lv_span_set_text(statusSpans[5], status.wifi2Name);
          lv_span_set_text(statusSpans[6], wifi2Active
              ? textFor("  AKTIV", "  ACTIVE", "  ACTIF", "  ATTIVO")
              : textFor("  nicht aktiv", "  inactive", "  inactif", "  non attivo"));
          lv_style_set_text_color(lv_span_get_style(statusSpans[6]),
                                  lv_color_hex(wifi2Active ? kGreen : kMuted));
          lv_span_set_text(statusSpans[7], "\nIP  ");
          lv_span_set_text(statusSpans[8], status.ipAddress);
          lv_span_set_text(statusSpans[9], "     AP  ");
          lv_span_set_text(statusSpans[10], apActive
              ? textFor("AKTIV", "ACTIVE", "ACTIF", "ATTIVO")
              : textFor("AUS", "OFF", "ARRET", "SPENTO"));
          lv_style_set_text_color(lv_span_get_style(statusSpans[10]),
                                  lv_color_hex(apActive ? kOrange : kMuted));
          lv_span_set_text(statusSpans[11], "     AWS  ");
          lv_span_set_text(statusSpans[12], awsConnected
              ? textFor("VERBUNDEN", "CONNECTED", "CONNECTE", "CONNESSO")
              : textFor("GETRENNT", "DISCONNECTED", "DECONNECTE", "DISCONNESSO"));
          lv_style_set_text_color(lv_span_get_style(statusSpans[12]),
                                  lv_color_hex(awsConnected ? kGreen : kRed));
        }
        else {
          lv_span_set_text(statusSpans[2],
              textFor("Adapter-Status wird angefordert ...",
                      "Requesting adapter status ...",
                      "Statut adaptateur demande ...",
                      "Richiesta stato adattatore ..."));
          for (uint8_t i = 3; i < 13; ++i) lv_span_set_text(statusSpans[i], "");
        }
      } else if (detailSubpage == 1) {
        const String adapterVersion = motBleClientAdapterFirmwareVersion();
        const auto version = [&](uint16_t flag, uint8_t major, uint8_t minor, uint16_t patch) {
          return hasVersions && (versions.flags & flag)
              ? String(major) + "." + String(minor) + "." + String(patch) : String("--");
        };
        body = String("DISPLAY  ") + kVersion +
            "\nADAPTER  " + (adapterVersion.length() ? adapterVersion : String("--")) +
            "\nVCU  " + version(MotDisplayBle::kVcuSoftwareVersionValid,
                versions.vcuMajor, versions.vcuMinor, versions.vcuBuild) +
            "    IPC  " + version(MotDisplayBle::kIpcSoftwareVersionValid,
                versions.ipcMajor, versions.ipcMinor, versions.ipcPatch) +
            "\nBDU  " + version(MotDisplayBle::kBduSoftwareVersionValid,
                versions.bduMajor, versions.bduMinor, versions.bduPatch);
      } else {
        String offeredVersion;
        const bool otaAvailable = motBleClientOtaAvailable(kTarget, kVersion, &offeredVersion);
        body = String("KOPPLUNG\n") + (motBleClientIsBound() ? "MOT zugeordnet" : "nicht zugeordnet");
        body += otaAvailable ? String("\n10 Sekunden halten: UPDATE\n") + offeredVersion :
                               "\n3 Sekunden halten: neu koppeln";
      }
      break;
    case Page::Position: {
      const bool fix = hasLocation &&
          (location.flags & MotDisplayBle::kLocationFixValid);
      const bool locationAltitude = hasLocation &&
          (location.flags & MotDisplayBle::kLocationAltitudeValid);
      const bool journeyAltitude = hasAltitude &&
          (altitude.flags & MotDisplayBle::kJourneyAltitudeValid);
      const String height = locationAltitude ? String(location.altitudeMeters) :
          journeyAltitude ? String(altitude.altitudeMeters) : "--";
      body = String(textFor("HOEHE  ", "ALTITUDE  ", "ALTITUDE  ", "ALTITUDINE  ")) +
          height + " m";
      if (hasAltitude && (altitude.flags & MotDisplayBle::kJourneyElevationGainValid))
        body += String("     +") + altitude.ascentMeters + " m / -" +
            altitude.descentMeters + " m";
      if (fix) {
        body += String("\nLAT  ") +
            String(location.latitudeMicrodegrees / 1000000.0, 6) +
            "     LON  " + String(location.longitudeMicrodegrees / 1000000.0, 6);
        const uint32_t totalAge = locationReceivedAge + location.sourceAgeMs;
        body += String("\nGPS FIX     Stand ") + String(totalAge / 1000.0F, 1) + " s";
      } else {
        body += textFor("\nGPS: warte auf Fix", "\nGPS: waiting for fix",
                        "\nGPS: attente du fix", "\nGPS: attesa fix");
      }
      break;
    }
    case Page::SpeedControl:
    case Page::Settings:
    case Page::Fun:
      break;
    case Page::Emergency: {
      const bool speedValid = hasDriving &&
          (driving.flags & MotDisplayBle::kDrivingSpeedValid);
      const bool telemetryValid = hasTelemetry &&
          (telemetry.flags & MotDisplayBle::kDataValid);
      const float speedFactor = presentationUnits == MotDisplayBle::kUnitsUk
          ? 0.621371F : 1.0F;
      const String speed = speedValid
          ? String(static_cast<unsigned>(lroundf(driving.speedDeciKmh / 10.0F * speedFactor)))
          : "--";
      const String unit = presentationUnits == MotDisplayBle::kUnitsUk ? "mph" : "km/h";
      const String power = telemetryValid ? tenths(telemetry.powerDeciKw, true) + " kW"
                                          : "--.- kW";
      const String soc = hasTelemetry && (telemetry.flags & MotDisplayBle::kSocValid)
          ? String(telemetry.socPercent) + "%" : "--%";
      const long shownRange = cloudRangeValid
          ? lroundf(rangeEstimate.rangeToTargetKm * speedFactor)
          : hasTelemetry && (telemetry.flags & MotDisplayBle::kRangeValid)
              ? lroundf(telemetry.rangeToTargetKm * speedFactor)
              : -1;
      const uint8_t rangeTarget = cloudRangeValid ? rangeEstimate.targetSocPercent : 0;
      const String range = (shownRange >= 0 ? String(shownRange) : String("--")) +
          (presentationUnits == MotDisplayBle::kUnitsUk ? " mi bis " : " km bis ") +
          String(rangeTarget) + "%";

      String left = " ";
      String right = " ";
      String parking = " ";
      String gear = "-";
      String light;
      String mode;
      String warnings;
      if (hasDriving) {
        if (driving.flags & MotDisplayBle::kIndicatorStateValid) {
          if (driving.flags & MotDisplayBle::kLeftIndicatorActive) left = "<";
          if (driving.flags & MotDisplayBle::kRightIndicatorActive) right = ">";
        }
        if ((driving.flags & MotDisplayBle::kSafetyStateValid) &&
            (driving.flags & MotDisplayBle::kParkingBrakeActive)) parking = "(P)";
        if (driving.flags & MotDisplayBle::kCandidateStatesValid) {
          const uint8_t gearState = static_cast<uint8_t>(
              (driving.flags & MotDisplayBle::kGearStateMask) >> MotDisplayBle::kGearStateShift);
          if (gearState != MotDisplayBle::kGearUnknown)
            gear = gearState == MotDisplayBle::kGearDrive ? "D" :
                gearState == MotDisplayBle::kGearReverse ? "R" : "N";
          const uint8_t lightState = static_cast<uint8_t>(
              (driving.flags & MotDisplayBle::kLightStateMask) >> MotDisplayBle::kLightStateShift);
          if (lightState != MotDisplayBle::kLightOff)
            light = lightState == MotDisplayBle::kLightBit1 ? "LICHT 0" :
                lightState == MotDisplayBle::kLightBit2 ? "LICHT 2" : "LICHT 0+2";
          const uint8_t driveMode = static_cast<uint8_t>(
              (driving.flags & MotDisplayBle::kDriveModeMask) >> MotDisplayBle::kDriveModeShift);
          if (driveMode == MotDisplayBle::kDriveModeSport) mode = "SPORT";
          else if (driveMode == MotDisplayBle::kDriveModeEco) mode = "ECO";
        }
        if (driving.flags & MotDisplayBle::kWarning90Active)
          warnings += String("! W90/") + driving.warning90Code + "  ";
        if (driving.flags & MotDisplayBle::kWarningHblAhActive) warnings += "! HBL/AH  ";
        if (driving.flags & MotDisplayBle::kDrivetrainWarningYellow)
          warnings += "! ANTRIEB";
      }
      lv_label_set_text(emergencyLeft, LV_SYMBOL_LEFT);
      lv_label_set_text(emergencyRight, LV_SYMBOL_RIGHT);
      lv_obj_set_style_text_color(emergencyLeft,
          lv_color_hex(left == "<" ? kGreen : 0x26323A), 0);
      lv_obj_set_style_text_color(emergencyRight,
          lv_color_hex(right == ">" ? kGreen : 0x26323A), 0);
      const uint16_t mv = motBleClientVehicleMillivolts();
      const String top = parking + "     SOC " + soc + "     " + gear +
          (mv ? String("    ") + String(mv / 1000.0F, 2) + " V" : String());
      bool lowStart = false;
      const uint16_t startMv = motBleClientStartMillivolts(lowStart);
      lv_label_set_text(emergencyTop, top.c_str());
      if (lowStart && startMv)
        lv_label_set_text(emergencyTop, (parking + "   SOC " + soc + "   " + gear +
            "   START " + String(startMv / 1000.0F, 2) + " V !").c_str());
      lv_obj_set_style_text_color(emergencyTop, lv_color_hex(lowStart || (mv && mv < 12500) ? kRed : kText), 0);
      lv_label_set_text(emergencySpeed, speed.c_str());
      lv_label_set_text(emergencySpeedUnit, unit.c_str());
      lv_label_set_text(emergencyPower, power.c_str());
      lv_obj_set_style_text_color(emergencyPower,
          lv_color_hex(telemetryValid && (telemetry.flags & MotDisplayBle::kRegenerating)
              ? kGreen : kOrange), 0);
      lv_label_set_text(emergencyRange, range.c_str());
      lv_obj_set_style_text_color(emergencyRange,
          lv_color_hex(cloudRangeValid ? kGreen : kText), 0);
      lv_label_set_text(emergencyAux, (light + (light.length() && mode.length() ? "  " : "") + mode).c_str());
      lv_label_set_text(emergencyWarnings, warnings.c_str());
      break;
    }
    default: break;
  }
  lv_label_set_text(detailBody, body.c_str());
}

void handleHold() {
  const bool pressed = touchPressed;
  const uint16_t x = touchX;
  const uint32_t now = millis();
  // A page switch does not end the physical touch. Ignore brief gaps in
  // controller reports before rearming the mode switch.
  if (pressed) emergencyLastContactMs = now;
  else if (now - emergencyLastContactMs >= kEmergencyReleaseMs)
    emergencyHoldHandled = false;
  if (pressed && !wasPressed) {
    pressedAt = now;
    gestureStartedAt = now;
    emergencyHoldEligible = (currentPage == Page::Home && x < 278) ||
        currentPage == Page::Emergency;
    lastInteractionMs = now;
    statusHoldHandled = false;
    statusPairingHoldEvaluated = false;
  }
  if (pressed && wasPressed && emergencyHoldEligible &&
      !emergencyHoldHandled && !rawTouchMoved &&
      now - pressedAt >= kEmergencyHoldMs &&
      !chargingHome && !holdChargeSummary &&
      (currentPage == Page::Home || currentPage == Page::Emergency)) {
    emergencyHoldHandled = true;
    emergencyMode = !emergencyMode;
    preferences.putBool("emergency", emergencyMode);
    showPage(emergencyMode ? Page::Emergency : Page::Home);
  }
  // Start an offered OTA as soon as the deliberate hold threshold is met.
  // Release events from the S3 Long touch controller are not sufficiently
  // reliable to make a safety-critical update action depend on them.
  if (pressed && wasPressed && !statusHoldHandled &&
      currentPage == Page::Status && detailSubpage == 2 &&
      now - pressedAt >= kOtaHoldMs) {
    String offeredVersion;
    if (motBleClientOtaAvailable(kTarget, kVersion, &offeredVersion)) {
      statusHoldHandled = true;
      if (motBleClientStartOta(kTarget, kVersion)) {
        lastInteractionMs = now;
        updateDetail();
      }
    }
  }
  // The AXS15231B can miss or delay touch-release reports.  Do not make the
  // three-second re-pairing action depend on release: once the threshold is
  // reached, clear the assignment immediately unless a compatible OTA is being
  // offered (that deliberate action retains its ten-second threshold).
  if (pressed && wasPressed && !statusHoldHandled && !statusPairingHoldEvaluated &&
      currentPage == Page::Status && detailSubpage == 2 &&
      now - pressedAt >= kPairingHoldMs) {
    statusPairingHoldEvaluated = true;
    String offeredVersion;
    if (!motBleClientOtaAvailable(kTarget, kVersion, &offeredVersion)) {
      statusHoldHandled = true;
      motBleClientForgetPairing();
      lv_label_set_text(detailBody, "ZUORDNUNG GELOESCHT\nSUCHE MOT ...");
      lastInteractionMs = now;
    }
  }
  if (!pressed && wasPressed && !statusHoldHandled &&
      currentPage == Page::Status && detailSubpage == 2) {
    const uint32_t heldMs = now - pressedAt;
    String offeredVersion;
    const bool otaAvailable = motBleClientOtaAvailable(kTarget, kVersion, &offeredVersion);
    if (otaAvailable && heldMs >= kOtaHoldMs) {
      statusHoldHandled = true;
      if (motBleClientStartOta(kTarget, kVersion)) {
        lastInteractionMs = now;
        updateDetail();
      }
    } else if (!otaAvailable && heldMs >= kPairingHoldMs) {
      statusHoldHandled = true;
      motBleClientForgetPairing();
      lv_label_set_text(detailBody, "ZUORDNUNG GELOESCHT\nSUCHE MOT ...");
    }
  }
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
  const bool driveScreen = !chargingHome &&
      (currentPage == Page::Home || currentPage == Page::Emergency);
  const uint16_t eventZoneWidth = currentPage == Page::Home ? kHomeLiveTileWidth : 320;
  if (pressed && !wasPressed && !eventHoldEligible && x < eventZoneWidth && driveScreen &&
      !motBleClientOtaRunning()) {
    eventHoldEligible = true;
    eventHoldMoved = false;
    eventHoldX = x;
    eventHoldY = eventTouchY;
    eventHoldStartMs = now;
  }
  if (eventHoldEligible && pressed) {
    eventHoldLastContactMs = now;
    if (abs(int(x) - int(eventHoldX)) > 24 || abs(int(eventTouchY) - int(eventHoldY)) > 24 ||
        !driveScreen || emergencyHoldHandled) eventHoldMoved = true;
  }
  if (eventHoldEligible && !pressed && now - eventHoldLastContactMs >= 150U) {
    const auto duration = eventHoldLastContactMs - eventHoldStartMs;
    if (!eventHoldMoved && !emergencyHoldHandled &&
        duration >= kEventHoldMs && duration < kEmergencyHoldMs && driveScreen &&
        !motBleClientOtaRunning()) {
      pendingMenuClick = false;
      suppressMenuClicksUntilMs = now + 300U;
      Serial.printf("Event touch: %s x=%u y=%u hold=%lu ms\n",
          currentPage == Page::Home ? "home-live" : "emergency",
          unsigned(eventHoldX), unsigned(eventHoldY), static_cast<unsigned long>(duration));
      motBleClientMarkEvent();
    }
    eventHoldEligible = false;
  }
  const auto eventState = motBleClientEventMarkState();
  const auto recorder = motBleClientRecorderPhase();
  if (settingValues[4]) {
    bool enabled = false;
    const bool known = motBleClientRecorderSetting(enabled);
    const char *interval = motBleClientRecorderIntervalLabel();
    const char *value = !known ? "--" : !enabled ?
        (presentationLanguage == MotDisplayBle::kLanguageGerman ? "AUS" : "OFF") :
        strcmp(interval, "--") == 0 ? "ON" : interval;
    char setting[24];
    snprintf(setting, sizeof(setting), "RECORDER\n%s", value);
    if (strcmp(lv_label_get_text(settingValues[4]), setting) != 0)
      lv_label_set_text(settingValues[4], setting);
  }
  if (!eventDot) {
    eventDot = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(eventDot);
    lv_obj_set_size(eventDot, 10, 10);
    lv_obj_set_style_radius(eventDot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(eventDot, lv_color_hex(kRed), 0);
    lv_obj_set_style_bg_opa(eventDot, LV_OPA_COVER, 0);
    lv_obj_align(eventDot, LV_ALIGN_TOP_RIGHT, -12, 9);
    lv_obj_clear_flag(eventDot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(eventDot, LV_OBJ_FLAG_SCROLLABLE);
  }
  const bool inProgress = recorder == MotDisplayBle::kRecorderCapturing ||
      recorder == MotDisplayBle::kRecorderSaving;
#ifdef MOT_DISPLAY_SD_EXPORT
  const auto sdState = motBleClientSdExportState();
  const bool sdWriting = sdState == MotSdExportState::Writing;
  const bool sdFault = !sdWriting && motBleClientSdExportFaultVisible();
  if (settingValues[5]) {
    const char *setting = autoSdExportEnabled ? "SD-EXPORT\nAKTIV" : "SD-EXPORT\nAUS";
    if (strcmp(lv_label_get_text(settingValues[5]), setting) != 0)
      lv_label_set_text(settingValues[5], setting);
  }
#else
  constexpr bool sdWriting = false;
  constexpr bool sdFault = false;
#endif
  const bool recorderActive = recorder == MotDisplayBle::kRecorderArmed ||
      inProgress || recorder == MotDisplayBle::kRecorderSaved || sdWriting || sdFault;
  if (recorderActive && (!sdFault || (now / 500U) % 2U == 0)) {
    lv_obj_set_style_bg_color(eventDot,
        lv_color_hex(sdWriting || sdFault ? 0x408CFF : inProgress ? 0xFFE044 :
            recorder == MotDisplayBle::kRecorderSaved ? kGreen : kRed), 0);
    lv_obj_remove_flag(eventDot, LV_OBJ_FLAG_HIDDEN);
  } else lv_obj_add_flag(eventDot, LV_OBJ_FLAG_HIDDEN);

  const char *message = nullptr;
  if (eventState != lastEventFeedback) {
    lastEventFeedback = eventState;
    switch (eventState) {
      case MotEventMarkState::Pending: message = "Markierung wird gesendet"; break;
      case MotEventMarkState::Accepted: message = "Ereignis markiert"; break;
      case MotEventMarkState::NotArmed: message = "Recorder nicht bereit"; break;
      case MotEventMarkState::Unavailable: message = "Recorder nicht erreichbar"; break;
      case MotEventMarkState::TimedOut: message = "Keine Bestaetigung"; break;
      case MotEventMarkState::SettingApplied: {
        bool enabled = false;
        motBleClientRecorderSetting(enabled);
        message = enabled ? "Recorder aktiviert" : "Recorder deaktiviert";
        break;
      }
      case MotEventMarkState::SettingFailed: message = "Recorder-Einstellung fehlgeschlagen"; break;
      default: break;
    }
  }
  const bool wasRecording = lastRecorderPhase == MotDisplayBle::kRecorderCapturing ||
      lastRecorderPhase == MotDisplayBle::kRecorderSaving;
  if (wasRecording && recorder == MotDisplayBle::kRecorderSaved) message = "Log gespeichert";
  if (wasRecording && recorder == MotDisplayBle::kRecorderSaveFailed) message = "Speichern fehlgeschlagen";
  lastRecorderPhase = recorder;
#ifdef MOT_DISPLAY_SD_EXPORT
  if (sdState != lastSdState) {
    lastSdState = sdState;
    switch (sdState) {
      case MotSdExportState::Writing: message = "Schreibe auf SD"; break;
      case MotSdExportState::Saved: message = "Auf SD gespeichert"; break;
      case MotSdExportState::NoCard: message = "SD-Karte nicht lesbar"; break;
      case MotSdExportState::NoArchive: message = "Kein Log zum Exportieren"; break;
      case MotSdExportState::Full: message = "SD-Karte voll"; break;
      case MotSdExportState::Failed: message = "SD-Export fehlgeschlagen"; break;
      default: break;
    }
  }
#endif
  if (message) {
    if (!eventFeedback) {
      eventFeedback = lv_label_create(lv_layer_top());
      lv_obj_set_style_bg_color(eventFeedback, lv_color_hex(0x563507), 0);
      lv_obj_set_style_bg_opa(eventFeedback, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(eventFeedback, 4, 0);
      lv_obj_set_style_pad_hor(eventFeedback, 6, 0);
      lv_obj_set_style_pad_ver(eventFeedback, 3, 0);
      lv_obj_set_style_text_color(eventFeedback, lv_color_hex(0xFFE4A8), 0);
    }
    lv_label_set_text(eventFeedback, message);
    lv_obj_align(eventFeedback, LV_ALIGN_TOP_RIGHT, -29, 4);
    lv_obj_remove_flag(eventFeedback, LV_OBJ_FLAG_HIDDEN);
    eventFeedbackUntil = now + 2500U;
  }
  if (eventFeedback && eventState != MotEventMarkState::Pending && !sdWriting &&
      static_cast<int32_t>(now - eventFeedbackUntil) >= 0)
    lv_obj_add_flag(eventFeedback, LV_OBJ_FLAG_HIDDEN);
#endif
  wasPressed = pressed;
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(250);
  Serial.printf("\n%s boot\n", kVersion);
  // A private-WiFi OTA handoff must be consumed before panel, LVGL and BLE
  // allocate memory or trigger board-specific warm-reset recovery.
  if (motBleClientResumePrivateWifiOtaIfPending()) return;
  if (!S3LongBoard::begin()) {
    Serial.println("Display initialization failed");
    return;
  }
  lv_init();
  lv_tick_set_cb(lvTickMillis);
  display = lv_display_create(S3LongBoard::kWidth, S3LongBoard::kHeight);
  lv_display_set_flush_cb(display, flushDisplay);
  const size_t bufferBytes = S3LongBoard::kWidth * S3LongBoard::kHeight * sizeof(lv_color_t);
  bufferA = static_cast<lv_color_t *>(heap_caps_malloc(bufferBytes, MALLOC_CAP_SPIRAM));
  bufferB = nullptr;
  rotationBuffer = static_cast<uint16_t *>(heap_caps_malloc(bufferBytes, MALLOC_CAP_SPIRAM));
  if (!bufferA || !rotationBuffer) {
    Serial.println("Display buffers unavailable");
    return;
  }
  lv_display_set_buffers(display, bufferA, nullptr, bufferBytes, LV_DISPLAY_RENDER_MODE_FULL);
  touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, readTouch);
  // Start scrolling after a small, deliberate movement. This prevents a
  // horizontal swipe from being interpreted as a tile click on release.
  lv_indev_set_scroll_limit(touch, 5);
  preferences.begin("mot-ui-long", false);
#ifdef MOT_DISPLAY_SD_EXPORT
  autoSdExportEnabled = preferences.getBool("sdAuto", false);
  motBleClientSetAutoSdExport(autoSdExportEnabled);
#endif
  emergencyMode = preferences.getBool("emergency", false);
  landscapeFlipped = preferences.getBool("flipped", false);
  speedLimitValue = preferences.getUChar("speedLimit", 0);
  speedWarningMuted = preferences.getBool("speedMute", false);
  presentationLanguage = preferences.getUChar("language", MotDisplayBle::kLanguageGerman);
  presentationUnits = preferences.getUChar("units", MotDisplayBle::kUnitsMetric);
  const uint8_t storedHomeMode = preferences.getUChar(
      "homeMode", static_cast<uint8_t>(HomeMode::MenuFixed));
  homeMode = storedHomeMode <= static_cast<uint8_t>(HomeMode::DriveFixed)
      ? static_cast<HomeMode>(storedHomeMode) : HomeMode::MenuFixed;
  if (presentationLanguage > MotDisplayBle::kLanguageItalian)
    presentationLanguage = MotDisplayBle::kLanguageGerman;
  if (presentationUnits > MotDisplayBle::kUnitsUk)
    presentationUnits = MotDisplayBle::kUnitsMetric;
  S3LongBoard::setLandscapeFlipped(landscapeFlipped);
  motVectorDescriptor.header.magic = LV_IMAGE_HEADER_MAGIC;
  motVectorDescriptor.header.cf = LV_COLOR_FORMAT_RGB565;
  motVectorDescriptor.header.w = 240;
  motVectorDescriptor.header.h = 240;
  motVectorDescriptor.header.stride = 240 * sizeof(uint16_t);
  motVectorDescriptor.data_size = sizeof(kDualEyeMotVector);
  motVectorDescriptor.data = reinterpret_cast<const uint8_t *>(kDualEyeMotVector);
  microlinoPhotoDescriptor.header = motVectorDescriptor.header;
  microlinoPhotoDescriptor.data_size = sizeof(kDualEyeMicrolinoPhoto);
  microlinoPhotoDescriptor.data =
      reinterpret_cast<const uint8_t *>(kDualEyeMicrolinoPhoto);
  buildUi();
  updateLocalizedUi();
  // Friendly startup instead of exposing the low-level panel self-test.
  lv_image_set_src(funImage, &microlinoPhotoDescriptor);
  startupSequence = true;
  showPage(Page::Fun);
  lv_timer_handler();
  delay(1000);
  lv_image_set_src(funImage, &motVectorDescriptor);
  lv_obj_invalidate(funImage);
  startupSequence = false;
  startFunImageAnimation();
  const uint32_t animationEndsAt = millis() + 2000U;
  while (static_cast<int32_t>(animationEndsAt - millis()) > 0) {
    lv_timer_handler();
    delay(5);
  }
  showPage(emergencyMode ? Page::Emergency : Page::Home);
  lastInteractionMs = millis();
  motBleClientSetIdentity(kTarget, kVersion);
  motBleClientSetup();
#ifdef MOT_DISPLAY_SD_EXPORT
  motBleClientProbeSdAtStartup();
#endif
}

void loop() {
#ifdef MOT_DISPLAY_SD_PROBE
  pollSdProbeConsole();
#endif
#ifdef MOT_DISPLAY_SD_EXPORT
  static char sdCommand[16]{};
  static size_t sdCommandLength = 0;
  for (unsigned budget = 24; budget && Serial.available(); --budget) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      sdCommand[sdCommandLength] = '\0';
      if (strcmp(sdCommand, "sd export") == 0) motBleClientStartSdExport();
      sdCommandLength = 0;
    } else if (sdCommandLength < sizeof(sdCommand) - 1) {
      sdCommand[sdCommandLength++] = c;
    }
  }
#endif
  motBleClientLoop();
  lv_timer_handler();
  handleHold();
  const uint32_t now = millis();
  const bool otaRunning = motBleClientOtaRunning();
  if (otaRunning) {
    lastInteractionMs = now;
    if (backlightDimmed) {
      S3LongBoard::setBacklight(100);
      backlightDimmed = false;
    }
  }
  MotDisplayBle::TelemetryV1 currentTelemetry{};
  uint32_t currentTelemetryAge = 0;
  const bool chargeStateValid = motBleClientLatest(currentTelemetry, currentTelemetryAge) &&
      (currentTelemetry.flags & MotDisplayBle::kDataValid);
  const bool charging = chargeStateValid && (currentTelemetry.flags & MotDisplayBle::kCharging);
  const Page drivingHome = emergencyMode ? Page::Emergency : Page::Home;
  MotDisplayBle::DrivingStatusV1 driving{};
  uint32_t drivingAge = 0;
  const bool moving = motBleClientLatestDriving(driving, drivingAge) &&
      (driving.flags & MotDisplayBle::kDrivingSpeedValid) && driving.speedDeciKmh > 10;
  MotDisplayBle::ChargeSummaryV1 completed{};
  uint32_t completedAge = 0;
  // The vehicle can go quiet at the end of a charge, without another valid
  // power packet. A new completed summary is also evidence of that transition.
  const bool completedWhileQuiet = chargingHome && !chargeStateValid &&
      motBleClientLatestChargeSummary(completed, completedAge) &&
      (completed.flags & MotDisplayBle::kChargeSummaryValid) &&
      completed.sequence != previousChargeSequence;
  if (!otaRunning && (chargeStateValid || completedWhileQuiet || moving) &&
      charging != chargingHome) {
    chargingHome = charging;
    if (charging) {
      MotDisplayBle::ChargeSummaryV1 previous{};
      uint32_t age = 0;
      previousChargeSequence = motBleClientLatestChargeSummary(previous, age) ? previous.sequence : 0;
      awaitingChargeSummary = true;
    }
    holdChargeSummary = !charging;
    showPage(Page::Home);
  }
  if (!otaRunning && holdChargeSummary && moving) {
    holdChargeSummary = false;
    showPage(drivingHome);
  }
  const Page automaticHome = (chargingHome || holdChargeSummary) ? Page::Home : drivingHome;
  if (charging != chargingBacklightActive) {
    chargingBacklightActive = charging;
    chargingAwakeSinceMs = now;
    if (!charging && backlightDimmed) {
      S3LongBoard::setBacklight(100);
      backlightDimmed = false;
    }
  }
  if (!otaRunning && charging && !backlightDimmed &&
      now - chargingAwakeSinceMs >= kChargingDimMs) {
    S3LongBoard::setBacklight(kDimBacklightPercent);
    backlightDimmed = true;
  }
  if (pendingMenuClick && !touchPressed && !rawTouchMoved &&
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
      !eventHoldEligible &&
#endif
      now - pendingMenuClickAtMs >= 60U &&
      static_cast<int32_t>(now - suppressMenuClicksUntilMs) >= 0) {
    const Page selectedPage = pendingMenuPage;
    pendingMenuClick = false;
    showPage(selectedPage);
  }
  if (menuLastMovedMs && now - menuLastMovedMs >= 5000U &&
      lv_obj_get_scroll_x(menuScroller) != 0) {
    lv_obj_scroll_to_x(menuScroller, 0, LV_ANIM_ON);
    menuLastMovedMs = 0;
  }
  if (currentPage == Page::Home) {
    if (chargingHome || holdChargeSummary || homeMode == HomeMode::MenuFixed) {
      if (!homeMenuVisible) showHomeMenu(true);
    } else if (homeMenuVisible && now - lastInteractionMs >= kHomeDashboardDelayMs) {
      showHomeMenu(false);
    }
  }
  // A deliberate long press must not race the automatic page timeout.  In
  // particular, the OTA action is evaluated on release after a ten-second
  // hold, so keep the current page alive for as long as touch remains down.
  if (!otaRunning && !touchPressed && currentPage != automaticHome &&
      currentPage == Page::Fun && now - lastInteractionMs >= 11000U) {
    showPage(automaticHome);
  } else if (!otaRunning && !touchPressed && currentPage != automaticHome &&
             now - lastInteractionMs >= kHomeTimeoutMs) {
    showPage(automaticHome);
  }
  if (now - lastRefresh >= kRefreshMs) {
    lastRefresh = now;
    MotDisplayBle::PresentationConfigV1 config{};
    uint32_t configAge = 0;
    if (motBleClientLatestPresentationConfig(config, configAge)) {
      if (!presentationConfigDirty && config.revision != presentationRevision) {
        presentationLanguage = min<uint8_t>(config.language, MotDisplayBle::kLanguageItalian);
        presentationUnits = min<uint8_t>(config.unitSystem, MotDisplayBle::kUnitsUk);
        presentationRevision = config.revision;
        preferences.putUChar("language", presentationLanguage);
        preferences.putUChar("units", presentationUnits);
        updateLocalizedUi();
      } else if (presentationConfigDirty && config.language == presentationLanguage &&
                 config.unitSystem == presentationUnits) {
        presentationConfigDirty = false;
        presentationRevision = config.revision;
      }
    }
    static uint32_t lastConfigWriteMs = 0;
    if (presentationConfigDirty && now - lastConfigWriteMs >= 2000U) {
      lastConfigWriteMs = now;
      motBleClientWritePresentationConfig(presentationLanguage, presentationUnits);
    }
    updateHome();
    if (currentPage != Page::Home) updateDetail();
  }
  delay(5);
}
