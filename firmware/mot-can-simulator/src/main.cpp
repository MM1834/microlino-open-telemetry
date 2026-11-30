#include <Arduino.h>
#include <driver/twai.h>
#include <esp32-hal-rgb-led.h>

#include <cmath>
#include <cstring>

namespace {

constexpr uint32_t kCycleMs = 120000;
constexpr uint32_t kFramePeriodMs = 100;
constexpr uint32_t kStatusPeriodMs = 5000;
constexpr uint8_t kStatusLedPin = 8;
constexpr uint32_t kLedPeriodMs = 1800;

struct CanChannel {
  const char *name;
  int controller;
  int rxPin;
  int txPin;
  twai_handle_t handle = nullptr;
  uint32_t transmitted = 0;
  uint32_t errors = 0;
};

CanChannel standardCan{"Standard-CAN V1", 0, MOT_CAN1_RX_PIN, MOT_CAN1_TX_PIN};
CanChannel displayCan{"Display-CAN", 1, MOT_CAN2_RX_PIN, MOT_CAN2_TX_PIN};
uint32_t lastFrameMs = 0;
uint32_t lastStatusMs = 0;
uint32_t lastLedUpdateMs = 0;

struct Scenario {
  float soc;
  float speedKmh;
  float packVoltageV;
  float packCurrentA;
  float tripKm;
  float odometerKm;
  bool plugged;
  bool charging;
  bool leftIndicator;
  bool rightIndicator;
  const char *phase;
};

void updateSimulatorLed(uint32_t nowMs) {
  if (nowMs - lastLedUpdateMs < 25) return;
  lastLedUpdateMs = nowMs;
  const uint32_t phase = nowMs % kLedPeriodMs;
  if (phase < 140) rgbLedWrite(kStatusLedPin, 48, 0, 48);       // Magenta
  else if (phase < 280) rgbLedWrite(kStatusLedPin, 0, 0, 0);
  else if (phase < 420) rgbLedWrite(kStatusLedPin, 0, 48, 48);  // Cyan
  else if (phase < 560) rgbLedWrite(kStatusLedPin, 0, 0, 0);
  else if (phase < 700) rgbLedWrite(kStatusLedPin, 48, 48, 48); // White
  else rgbLedWrite(kStatusLedPin, 0, 0, 0);
}

bool startChannel(CanChannel &channel) {
  twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
      static_cast<gpio_num_t>(channel.txPin),
      static_cast<gpio_num_t>(channel.rxPin), TWAI_MODE_NO_ACK);
  general.controller_id = channel.controller;
  general.tx_queue_len = 16;
  general.rx_queue_len = 4;

  const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
  const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  esp_err_t result = twai_driver_install_v2(
      &general, &timing, &filter, &channel.handle);
  if (result == ESP_OK) result = twai_start_v2(channel.handle);
  if (result != ESP_OK) {
    Serial.printf("%s start failed: %s (%d)\n", channel.name,
                  esp_err_to_name(result), result);
    return false;
  }
  Serial.printf("%s started: controller=%d RX=%d TX=%d 500k no-ack\n",
                channel.name, channel.controller, channel.rxPin, channel.txPin);
  return true;
}

bool send(CanChannel &channel, uint32_t id, const uint8_t data[8]) {
  if (channel.handle == nullptr) return false;
  twai_message_t message{};
  message.identifier = id;
  message.data_length_code = 8;
  memcpy(message.data, data, 8);
  const esp_err_t result = twai_transmit_v2(
      channel.handle, &message, pdMS_TO_TICKS(5));
  if (result == ESP_OK) {
    ++channel.transmitted;
    return true;
  }
  ++channel.errors;
  return false;
}

Scenario scenarioAt(uint32_t nowMs) {
  const float seconds = (nowMs % kCycleMs) / 1000.0f;
  Scenario value{82.0f, 0.0f, 53.0f, -1.2f, 12.3f, 18420.0f,
                 false, false, false, false, "awake"};

  if (seconds < 10.0f) {
    value.phase = "awake";
  } else if (seconds < 55.0f) {
    const float drive = seconds - 10.0f;
    value.phase = "driving";
    value.speedKmh = drive < 15.0f ? drive * 3.0f :
        (drive < 32.0f ? 45.0f : fmaxf(8.0f, 45.0f - (drive - 32.0f) * 3.0f));
    value.packCurrentA = -8.0f - value.speedKmh * 0.45f;
    value.soc = 82.0f - drive * 0.12f;
    value.tripKm += drive * 0.007f;
    value.odometerKm += drive * 0.007f;
    value.leftIndicator = drive > 35.0f && drive < 40.0f;
  } else if (seconds < 65.0f) {
    value.phase = "regeneration";
    value.speedKmh = fmaxf(0.0f, 25.0f - (seconds - 55.0f) * 2.5f);
    value.packCurrentA = 18.0f;
    value.soc = 76.6f;
    value.tripKm += 0.32f;
    value.odometerKm += 0.32f;
    value.rightIndicator = seconds > 60.0f;
  } else if (seconds < 78.0f) {
    value.phase = "parked";
    value.soc = 76.7f;
  } else if (seconds < 90.0f) {
    value.phase = "plugged-idle";
    value.soc = 76.7f;
    value.plugged = true;
  } else if (seconds < 112.0f) {
    value.phase = "charging";
    value.soc = 76.7f + (seconds - 90.0f) * 0.7f;
    value.packVoltageV = 53.4f;
    value.packCurrentA = 30.0f;
    value.plugged = true;
    value.charging = true;
  } else {
    value.phase = "charge-complete";
    value.soc = 92.1f;
    value.packVoltageV = 53.3f;
    value.packCurrentA = -0.9f;
    value.plugged = true;
  }
  return value;
}

void encodeDisplay602(const Scenario &value, uint8_t data[8]) {
  memset(data, 0, 8);
  data[0] = static_cast<uint8_t>(lroundf(value.soc * 2.0f));
  data[1] = static_cast<uint8_t>(lroundf(value.speedKmh * 2.0f));
  const uint16_t tripRaw = static_cast<uint16_t>(lroundf(value.tripKm * 10.0f));
  const uint32_t odoRaw = static_cast<uint32_t>(lroundf(value.odometerKm));
  data[3] = static_cast<uint8_t>((tripRaw & 0x0fU) << 4);
  data[4] = static_cast<uint8_t>((tripRaw >> 4) & 0xffU);
  data[5] = static_cast<uint8_t>(((tripRaw >> 12) & 0x03U) |
                                 ((odoRaw & 0x3fU) << 2));
  data[6] = static_cast<uint8_t>((odoRaw >> 6) & 0xffU);
  data[7] = static_cast<uint8_t>(((odoRaw >> 14) & 0x0fU) |
                                 ((value.speedKmh > 0.5f ? 1U : 0U) << 6));
}

void sendStandardFrames(const Scenario &value) {
  uint8_t frame18d[8]{};
  const int16_t currentRaw = static_cast<int16_t>(lroundf(value.packCurrentA / 0.3f));
  const uint16_t voltageMv = static_cast<uint16_t>(lroundf(value.packVoltageV * 1000.0f));
  frame18d[1] = static_cast<uint8_t>(currentRaw & 0xff);
  frame18d[2] = static_cast<uint8_t>((currentRaw >> 8) & 0xff);
  frame18d[3] = static_cast<uint8_t>(voltageMv & 0xff);
  frame18d[4] = static_cast<uint8_t>(voltageMv >> 8);
  frame18d[6] = value.plugged ? 0x20 : 0x10;
  frame18d[7] = 90;  // Observed Pioneer diagnostic byte; not display SOC.
  send(standardCan, 0x18D, frame18d);

  uint8_t frame48d[8]{};
  frame48d[6] = static_cast<uint8_t>(fmaxf(0.0f, value.soc - 5.0f));
  frame48d[7] = static_cast<uint8_t>(lroundf(value.soc));
  send(standardCan, 0x48D, frame48d);

  const uint16_t cellA = static_cast<uint16_t>(3900 + value.soc * 2.0f);
  const uint16_t cellB = static_cast<uint16_t>(cellA - 3);
  uint8_t frame4ad[8]{};
  frame4ad[0] = static_cast<uint8_t>(cellA & 0xff);
  frame4ad[1] = static_cast<uint8_t>(cellA >> 8);
  frame4ad[2] = static_cast<uint8_t>(cellB & 0xff);
  frame4ad[3] = static_cast<uint8_t>(cellB >> 8);
  send(standardCan, 0x4AD, frame4ad);

  const uint8_t vcu[8] = {0x07, 0x17, 0x85, 0x00, 0x5D, 0x07, 0x00, 0x00};
  send(standardCan, 0x700, vcu);
}

void sendDisplayFrames(const Scenario &value) {
  uint8_t frame601[8]{};
  frame601[3] = value.plugged ? 0x00 : 0x02;
  send(displayCan, 0x601, frame601);

  uint8_t frame602[8]{};
  encodeDisplay602(value, frame602);
  send(displayCan, 0x602, frame602);

  uint8_t frame603[8]{};
  if (value.leftIndicator) frame603[2] |= 0x04;
  if (value.rightIndicator) frame603[2] |= 0x02;
  frame603[4] = value.charging ? 80 :
      static_cast<uint8_t>(fminf(255.0f, fabsf(value.packCurrentA) * 3.0f));
  if (value.packCurrentA > 2.0f && !value.plugged) frame603[6] |= 0x40;
  send(displayCan, 0x603, frame603);

  const uint8_t ipc[8] = {0, 0, 0, 0, 0, 1, 3, 0};
  const uint8_t vcu[8] = {0x07, 0x17, 0x85, 0x00, 0x5D, 0x07, 0x00, 0x00};
  const uint8_t bdu[8] = {1, 1, 0, 0, 0, 0, 0, 0};
  send(displayCan, 0x604, ipc);
  send(displayCan, 0x606, vcu);
  send(displayCan, 0x0AC, bdu);
}

void printStatus(const Scenario &value) {
  Serial.printf("SIM phase=%s soc=%.1f speed=%.1f current=%.1f plugged=%s charging=%s "
                "CAN1 tx=%lu err=%lu CAN2 tx=%lu err=%lu\n",
                value.phase, value.soc, value.speedKmh, value.packCurrentA,
                value.plugged ? "yes" : "no", value.charging ? "yes" : "no",
                static_cast<unsigned long>(standardCan.transmitted),
                static_cast<unsigned long>(standardCan.errors),
                static_cast<unsigned long>(displayCan.transmitted),
                static_cast<unsigned long>(displayCan.errors));
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(1200);
  Serial.printf("MOT CAN Simulator %s\n", MOT_SIM_VERSION);
  Serial.println("WARNING: bench use only; never connect simulator and vehicle together");
  rgbLedWrite(kStatusLedPin, 48, 48, 48);
  const bool can1 = startChannel(standardCan);
  const bool can2 = startChannel(displayCan);
  Serial.printf("Simulator ready=%s\n", can1 && can2 ? "yes" : "no");
}

void loop() {
  const uint32_t now = millis();
  updateSimulatorLed(now);
  const Scenario value = scenarioAt(now);
  if (now - lastFrameMs >= kFramePeriodMs) {
    lastFrameMs = now;
    sendStandardFrames(value);
    sendDisplayFrames(value);
  }
  if (now - lastStatusMs >= kStatusPeriodMs) {
    lastStatusMs = now;
    printStatus(value);
  }
  delay(1);
}
