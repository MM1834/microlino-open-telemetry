#include "s3_long_board.h"

#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_system.h>

namespace S3LongBoard {
namespace {

constexpr int kCs = 12;
constexpr int kSck = 17;
constexpr int kD0 = 13;
constexpr int kD1 = 18;
constexpr int kD2 = 21;
constexpr int kD3 = 14;
constexpr int kReset = 16;
constexpr int kBacklight = 1;
constexpr int kBacklightChannel = 7;
constexpr int kTouchReset = 2;
constexpr int kTouchIrq = 11;
constexpr int kTouchSda = 15;
constexpr int kTouchScl = 10;
constexpr uint8_t kTouchAddress = 0x58;
constexpr uint8_t kPmuAddress = 0x6A;
constexpr uint8_t kPmuControlRegister = 0x07;
constexpr uint8_t kPmuDisableStatusLed = 0x40;
constexpr uint8_t kPmuWatchdogMask = 0x30;
constexpr size_t kChunkPixels = 14400;

spi_device_handle_t spi = nullptr;
uint16_t *dmaBuffer = nullptr;
bool landscapeFlipped = false;

void applyBacklight(uint8_t percent) {
  percent = min<uint8_t>(percent, 100);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(kBacklight, static_cast<uint32_t>(percent) * 255U / 100U);
#else
  ledcWrite(kBacklightChannel, static_cast<uint32_t>(percent) * 255U / 100U);
#endif
}

void sendCommand(uint8_t command, const uint8_t *data = nullptr, size_t length = 0) {
  digitalWrite(kCs, LOW);
  spi_transaction_t transaction{};
  transaction.flags = SPI_TRANS_MULTILINE_CMD | SPI_TRANS_MULTILINE_ADDR;
  transaction.cmd = 0x02;
  transaction.addr = static_cast<uint32_t>(command) << 8;
  transaction.tx_buffer = data;
  transaction.length = length * 8;
  ESP_ERROR_CHECK(spi_device_polling_transmit(spi, &transaction));
  digitalWrite(kCs, HIGH);
}

void setWindow(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2) {
  uint8_t columns[] = {static_cast<uint8_t>(x1 >> 8), static_cast<uint8_t>(x1),
                       static_cast<uint8_t>(x2 >> 8), static_cast<uint8_t>(x2)};
  uint8_t rows[] = {static_cast<uint8_t>(y1 >> 8), static_cast<uint8_t>(y1),
                    static_cast<uint8_t>(y2 >> 8), static_cast<uint8_t>(y2)};
  sendCommand(0x2A, columns, sizeof(columns));
  sendCommand(0x2B, rows, sizeof(rows));
}

bool touchReadRegister(uint32_t reg, uint8_t *data, size_t length) {
  uint8_t address[] = {static_cast<uint8_t>(reg >> 24), static_cast<uint8_t>(reg >> 16),
                       static_cast<uint8_t>(reg >> 8), static_cast<uint8_t>(reg)};
  Wire.beginTransmission(kTouchAddress);
  Wire.write(address, sizeof(address));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(kTouchAddress, static_cast<uint8_t>(length)) != length) return false;
  for (size_t i = 0; i < length; ++i) data[i] = Wire.read();
  return true;
}

void touchAcknowledge() {
  const uint8_t command[] = {0xD0, 0x00, 0x02, 0xAB};
  Wire.beginTransmission(kTouchAddress);
  Wire.write(command, sizeof(command));
  Wire.endTransmission();
}

void disablePmuStatusLed() {
  Wire.beginTransmission(kPmuAddress);
  Wire.write(kPmuControlRegister);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(kPmuAddress, uint8_t{1}) != 1)
    return;
  const uint8_t control = Wire.read();
  Wire.beginTransmission(kPmuAddress);
  Wire.write(kPmuControlRegister);
  // REG07[5:4] defaults to a 40-second I2C watchdog. When it expires, the
  // charger restores writable registers to their defaults and STAT_DIS is
  // cleared, so the bright green status LED returns roughly a minute after
  // boot. Disable that charger-register watchdog while setting STAT_DIS. This
  // is independent of the ESP32 task watchdog and does not disable charging.
  Wire.write(static_cast<uint8_t>((control | kPmuDisableStatusLed) &
                                  ~kPmuWatchdogMask));
  Wire.endTransmission();
}

}  // namespace

bool begin() {
  const bool softwareRestart = esp_reset_reason() == ESP_RST_SW;
  // GPIO1 is not merely cosmetic on this module: the vendor brings it high
  // before resetting and configuring the AXS15231B. Commands sent while it is
  // low are ignored and leave the panel black.
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttachChannel(kBacklight, 5000, 8, kBacklightChannel);
#else
  ledcSetup(kBacklightChannel, 5000, 8);
  ledcAttachPin(kBacklight, kBacklightChannel);
#endif
  applyBacklight(100);
  // A CPU-only restart briefly releases GPIO1 even though the panel supply
  // itself never receives a clean power cycle. Give the Long panel's
  // enable/backlight rail time to recover before pulsing its reset line;
  // otherwise the firmware can run normally with a permanently black panel
  // until the next full power cycle.
  delay(250);
  pinMode(kCs, OUTPUT);
  // Match the vendor AXS15231B driver on a cold boot: CS remains asserted while
  // the controller is hardware-reset and is released by the first completed
  // command. After an OTA software restart the panel itself remains powered
  // and initialized. Resetting it again in that state can leave it black even
  // though the ESP and BLE application boot normally, so preserve the panel
  // state for ESP_RST_SW and only reassert the inactive reset level.
  digitalWrite(kCs, LOW);
  pinMode(kReset, OUTPUT);
  if (softwareRestart) {
    digitalWrite(kReset, HIGH);
    delay(20);
    Serial.println("S3 Long panel: software-reset recovery pending");
  } else {
    digitalWrite(kReset, HIGH);
    delay(130);
    digitalWrite(kReset, LOW);
    delay(130);
    digitalWrite(kReset, HIGH);
    delay(300);
  }

  spi_bus_config_t bus{};
  bus.data0_io_num = kD0;
  bus.data1_io_num = kD1;
  bus.sclk_io_num = kSck;
  bus.data2_io_num = kD2;
  bus.data3_io_num = kD3;
  // Keep the vendor driver's value verbatim. It is deliberately expressed as
  // SEND_BUF_SIZE * 16 although max_transfer_sz is byte based.
  bus.max_transfer_sz = kChunkPixels * 16 + 8;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

  spi_device_interface_config_t device{};
  device.command_bits = 8;
  device.address_bits = 24;
  device.mode = 0;
  device.clock_speed_hz = 32000000;
  // The AXS15231B requires CS to remain under software control across its
  // command/address QSPI phases. This matches the vendor's known-good driver.
  device.spics_io_num = -1;
  device.flags = SPI_DEVICE_HALFDUPLEX;
  device.queue_size = 17;
  if (spi_bus_add_device(SPI2_HOST, &device, &spi) != ESP_OK) return false;
  // UI and rotation buffers live in PSRAM. The Arduino 2 / IDF 4 SPI DMA
  // driver cannot transmit those addresses directly, so stage one vendor-size
  // chunk in internal DMA-capable memory.
  dmaBuffer = static_cast<uint16_t *>(heap_caps_malloc(
      kChunkPixels * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  if (!dmaBuffer) return false;

  if (softwareRestart) {
    // After an OTA activation the backlight and application recover, but the
    // still-powered AXS15231B no longer accepts framebuffer writes reliably.
    // Reset the controller only after QSPI is operational, then bring it out
    // of sleep. Do not send the vendor cold-boot sleep-in sequence here.
    sendCommand(0x01);
    delay(200);
    sendCommand(0x11);
    delay(200);
    sendCommand(0x29);
    delay(20);
    Serial.println("S3 Long panel: software-reset recovery applied");
  } else {
    sendCommand(0x28);
    delay(20);
    uint8_t vendorZeros[32]{};
    sendCommand(0x10, vendorZeros, sizeof(vendorZeros));
    sendCommand(0x11);
    delay(200);
    sendCommand(0x29);
  }
  // Keep the controller in its native 180 x 640 orientation. The vendor
  // firmware also rotates in software; hardware landscape addressing is not
  // reliable on this AXS15231B module.
  sendCommand(0x29);
  // Reassert the PWM after sleep-out/display-on. This is harmless on a cold
  // boot and closes the separate warm-restart path used after OTA activation.
  applyBacklight(100);

  pinMode(kTouchIrq, INPUT_PULLUP);
  pinMode(kTouchReset, OUTPUT);
  digitalWrite(kTouchReset, LOW);
  delay(10);
  digitalWrite(kTouchReset, HIGH);
  delay(80);
  Wire.begin(kTouchSda, kTouchScl, 400000);
  disablePmuStatusLed();
  return true;
}

void pushPixels(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                const uint16_t *pixels) {
  if (!spi || !width || !height) return;
  setWindow(x, y, x + width - 1, y + height - 1);
  size_t remaining = static_cast<size_t>(width) * height;
  bool firstTransfer = true;
  digitalWrite(kCs, LOW);
  while (remaining) {
    const size_t count = min(remaining, kChunkPixels);
    memcpy(dmaBuffer, pixels, count * sizeof(uint16_t));
    spi_transaction_ext_t transaction{};
    if (firstTransfer) {
      transaction.base.flags = SPI_TRANS_MODE_QIO;
      transaction.base.cmd = 0x32;
      transaction.base.addr = 0x002C00;
      firstTransfer = false;
    } else {
      transaction.base.flags = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD |
          SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_VARIABLE_DUMMY;
      transaction.command_bits = 0;
      transaction.address_bits = 0;
      transaction.dummy_bits = 0;
    }
    transaction.base.tx_buffer = dmaBuffer;
    transaction.base.length = count * 16;
    ESP_ERROR_CHECK(spi_device_queue_trans(
        spi, reinterpret_cast<spi_transaction_t *>(&transaction), portMAX_DELAY));
    spi_transaction_t *completed = nullptr;
    ESP_ERROR_CHECK(spi_device_get_trans_result(spi, &completed, portMAX_DELAY));
    pixels += count;
    remaining -= count;
  }
  digitalWrite(kCs, HIGH);
}

bool readTouch(uint16_t &x, uint16_t &y, bool &pressed) {
  pressed = false;
  if (digitalRead(kTouchIrq) == HIGH) return true;
  uint8_t report[9]{};
  if (!touchReadRegister(0xD0070000, report, sizeof(report))) return false;
  touchAcknowledge();
  const uint8_t fingers = report[3] & 0x0F;
  const uint8_t event = report[8] >> 4;
  if (!fingers || !event) return true;
  const uint16_t rawX = report[4] | ((report[7] & 0x0F) << 8);
  const uint16_t rawY = report[5] | ((report[7] & 0xF0) << 4);
  x = static_cast<uint16_t>(constrain(
      landscapeFlipped ? static_cast<int>(rawY) : 639 - static_cast<int>(rawY), 0, 639));
  y = static_cast<uint16_t>(constrain(
      landscapeFlipped ? 179 - static_cast<int>(rawX) : static_cast<int>(rawX), 0, 179));
  pressed = true;
  return true;
}

void setLandscapeFlipped(bool flipped) { landscapeFlipped = flipped; }

void setBacklight(uint8_t percent) { applyBacklight(percent); }

}  // namespace S3LongBoard
