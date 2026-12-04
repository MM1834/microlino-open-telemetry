#include "c6_bm2_diag.h"
#include "c6_offline_cache.h"

#if defined(MOT_BM2_DIAGNOSTIC) || defined(MOT_BOARD_NETWORK_BM2)

#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <BLEDevice.h>
#include <BLERemoteCharacteristic.h>
#include <BLERemoteService.h>
#include <BLEScan.h>
#include <esp_heap_caps.h>
#include <mbedtls/aes.h>

#include <cstring>

#include "c6_config.h"
#include "c6_display_ble.h"
#include "c6_display_wifi_ota.h"
#include "c6_remote_ota.h"
#include "c6_tpms.h"

namespace {
constexpr uint32_t kInitialScanDelayMs = 30000;
constexpr uint32_t kScanIntervalMs = 60000;
#ifdef MOT_TPMS
// Normal acquisition leaves a regular advertising window for MOT Display.
// An explicitly started local pairing scan overrides this with the full
// two-minute pairing duration below.
constexpr uint32_t kScanDurationSeconds = 45;
constexpr uint16_t kBleScanIntervalMs = 400;
constexpr uint16_t kBleScanWindowMs = 300;
#else
constexpr uint32_t kScanDurationSeconds = 15;
constexpr uint16_t kBleScanIntervalMs = 1000;
constexpr uint16_t kBleScanWindowMs = 200;
#endif
constexpr uint32_t kConnectTimeoutMs = 10000;
// Arduino BLE retains every distinct advertiser until a scan completes and
// passes BLEScanResults plus BLEAdvertisedDevice objects by value. Keep each
// retained-result window short so a busy radio environment cannot grow the
// result map until a callback copy throws std::bad_alloc in the NimBLE task.
constexpr uint32_t kScanSliceSeconds = 5;
constexpr uint32_t kScanRetryAfterDeferralMs = 5000;
constexpr size_t kScanStartMinimumFreeHeap = 72U * 1024U;
constexpr size_t kScanStartMinimumLargestBlock = 40U * 1024U;
constexpr size_t kScanStopMinimumFreeHeap = 48U * 1024U;
constexpr size_t kScanStopMinimumLargestBlock = 24U * 1024U;
constexpr uint32_t kAutoCaptureTimeoutMs = 60000;
constexpr uint32_t kAutoHistoryDelayMs = 5000;
constexpr uint32_t kAutoDisconnectDelayMs = 3000;
constexpr uint32_t kAutoRefreshIntervalMs = 60000;
constexpr uint8_t kAutoMaximumConnectionAttempts = 3;
constexpr uint32_t kPairingWindowMs = 120000;
constexpr size_t kMaximumPairingCandidates = 8;
const BLEUUID kBm2ServiceUuid("0000fff0-0000-1000-8000-00805f9b34fb");
const BLEUUID kBm2NotifyUuid("0000fff4-0000-1000-8000-00805f9b34fb");
const BLEUUID kBm2WriteUuid("0000fff3-0000-1000-8000-00805f9b34fb");
constexpr uint32_t kMaximumHistorySamples = 2048;
// The captured official BM6 app requests 1,438 half-hour records, which is
// the monitor's approximately 30-day history window. Larger echoed requests
// do not produce a valid terminating frame on the tested device.
constexpr uint32_t kMaximumBm6HistorySamples = 1438;
// BM6 history is block-encrypted. The final data notification can therefore
// contain up to one complete AES block beyond the 4-byte sample payload; the
// terminator's framed size trims that padding before samples are summarized.
constexpr size_t kHistoryBufferSize = kMaximumHistorySamples * 4 + 16;
constexpr uint32_t kBm2HistoryCadenceMinutes = 2;
// The captured BM6 app session requested 1,438 records for its approximately
// 30-day device window, which identifies a 30-minute storage cadence.
constexpr uint32_t kBm6HistoryCadenceMinutes = 30;
constexpr size_t kMaximumNotificationLength = 512;
constexpr uint32_t kHistorySecondCommandDelayMs = 1000;
constexpr uint32_t kDisconnectRetryMs = 1000;
constexpr uint8_t kMaximumStaleDisconnectFailures = 3;

constexpr uint8_t kBm2Key[16] = {
    108, 101, 97, 103, 101, 110, 100, 255,
    254, 49, 56, 56, 50, 52, 54, 54,
};
constexpr uint8_t kBm6Key[16] = {
    108, 101, 97, 103, 101, 110, 100, 255,
    254, 48, 49, 48, 48, 48, 48, 57,
};

enum class MonitorProtocol : uint8_t { None, Bm2, Bm6 };
enum class AutoDiagnosticPhase : uint8_t {
    WaitingForScan, CandidateFound, Connecting, Capturing,
    RequestingHistory, Complete, Failed,
};

BLEScan *scanner = nullptr;
uint32_t lastScanStartMs = 0;
uint32_t lastScanAttemptMs = 0;
uint32_t scanStarts = 0;
uint32_t scanSlices = 0;
uint32_t scanMemoryDeferrals = 0;
uint32_t scanMemoryStops = 0;
uint32_t scanOtaDeferrals = 0;
bool scanSessionActive = false;
uint32_t scanSessionDeadlineMs = 0;
uint32_t advertisements = 0;
uint32_t decodedFrames = 0;
uint32_t rejectedFrames = 0;
uint32_t candidateFrames = 0;
uint32_t lastSeenMs = 0;
float lastVoltage = 0.0f;
uint8_t lastCharge = 0;
int lastRssi = 0;
char lastAddress[24] = "";
char lastName[40] = "";
char lastCandidateAddress[24] = "";
char lastCandidateName[40] = "";
char lastCandidateManufacturerHex[65] = "";
size_t lastCandidateManufacturerLength = 0;
bool lastCandidateAdvertisesFff0 = false;
uint8_t lastCandidateAddressType = 0;
#ifdef MOT_BLE_SENSOR_DISCOVERY
char lastDiscoveryAddress[24] = "";
char lastDiscoveryName[48] = "";
char lastDiscoveryManufacturerHex[65] = "";
bool lastDiscoveryAdvertisesFff0 = false;
#endif
char bm6CandidateAddress[24] = "";
uint8_t bm6CandidateAddressType = 0;
char bm2CandidateAddress[24] = "";
uint8_t bm2CandidateAddressType = 0;
BLEClient *client = nullptr;
BLERemoteCharacteristic *writeCharacteristic = nullptr;
bool subscribed = false;
uint32_t connectionAttempts = 0;
uint32_t connectionFailures = 0;
uint32_t notifications = 0;
char connectionMessage[72] = "not connected";
MonitorProtocol connectedProtocol = MonitorProtocol::None;
float lastTemperatureC = 0.0f;
bool lastTemperatureValid = false;
uint8_t historyData[kHistoryBufferSize];
size_t historyDataLength = 0;
uint32_t historyExpectedSamples = 0;
uint32_t historyRequestedSamples = 0;
uint32_t historyCountReceivedMs = 0;
uint32_t historySamples = 0;
uint32_t historyCadenceMinutes = kBm2HistoryCadenceMinutes;
MonitorProtocol historyProtocol = MonitorProtocol::None;
float historyLatestVoltage = 0.0f;
float historyMinimumVoltage = 0.0f;
float historyMaximumVoltage = 0.0f;
float historyMinimumCrankVoltage = 0.0f;
uint32_t historyBelow118Samples = 0;
uint32_t historyBelow120Samples = 0;
bool historyReceiving = false;
bool historySecondCommandPending = false;
bool historyComplete = false;
uint32_t disconnectLastAttemptMs = 0;
uint32_t disconnectAttempts = 0;
uint8_t staleDisconnectFailures = 0;
uint32_t bleStackRecoveries = 0;
uint8_t consecutiveLowAlarmCycles = 0;
uint32_t lastLowAlarmSampleMs = 0;
uint8_t consecutiveHighAlarmCycles = 0;
bool lowAlarmQualified = false;
bool highAlarmQualified = false;
char historyMessage[80] = "not requested";
AutoDiagnosticPhase autoPhase = AutoDiagnosticPhase::WaitingForScan;
MonitorProtocol autoProtocol = MonitorProtocol::None;
uint8_t autoConnectionAttempts = 0;
uint32_t autoConnectionStartedMs = 0;
uint32_t autoCompletedMs = 0;
uint32_t autoNextAttemptMs = 0;
uint32_t autoNotificationBaseline = 0;
bool autoHistoryRequested = false;
char autoMessage[112] = "waiting for BM2/BM6; close the smartphone app so the monitor is available";
struct PairingCandidate {
    char address[24];
    char name[40];
    char protocol[8];
    int rssi;
    uint8_t addressType;
    uint32_t lastSeenMs;
};
PairingCandidate pairingCandidates[kMaximumPairingCandidates]{};
size_t pairingCandidateCount = 0;
volatile bool pairingWindowActive = false;
uint32_t pairingWindowStartedMs = 0;
portMUX_TYPE stateMux = portMUX_INITIALIZER_UNLOCKED;

bool addressMatchesBinding(const String &address)
{
    const auto &binding = c6ConfigLocalPeripheral(C6LocalPeripheralSlot::BoardBattery);
    return !binding.address.isEmpty() && address.equalsIgnoreCase(binding.address);
}

void rememberPairingCandidate(const String &address, const String &name,
    const char *protocol, int rssi, uint8_t addressType)
{
    portENTER_CRITICAL(&stateMux);
    size_t index = pairingCandidateCount;
    for (size_t candidate = 0; candidate < pairingCandidateCount; ++candidate) {
        if (strcasecmp(pairingCandidates[candidate].address, address.c_str()) == 0) {
            index = candidate;
            break;
        }
    }
    if (index == pairingCandidateCount) {
        if (pairingCandidateCount >= kMaximumPairingCandidates) {
            portEXIT_CRITICAL(&stateMux);
            return;
        }
        ++pairingCandidateCount;
    }
    PairingCandidate &entry = pairingCandidates[index];
    strlcpy(entry.address, address.c_str(), sizeof(entry.address));
    strlcpy(entry.name, name.c_str(), sizeof(entry.name));
    strlcpy(entry.protocol, protocol, sizeof(entry.protocol));
    entry.rssi = rssi;
    entry.addressType = addressType;
    entry.lastSeenMs = millis();
    portEXIT_CRITICAL(&stateMux);
}

const char *autoPhaseName(AutoDiagnosticPhase phase)
{
    switch (phase) {
        case AutoDiagnosticPhase::WaitingForScan: return "waiting_for_scan";
        case AutoDiagnosticPhase::CandidateFound: return "candidate_found";
        case AutoDiagnosticPhase::Connecting: return "connecting";
        case AutoDiagnosticPhase::Capturing: return "capturing";
        case AutoDiagnosticPhase::RequestingHistory: return "requesting_history";
        case AutoDiagnosticPhase::Complete: return "complete";
        case AutoDiagnosticPhase::Failed: return "failed";
    }
    return "unknown";
}

String jsonEscape(const char *value)
{
    String escaped;
    for (const char *cursor = value; cursor && *cursor; ++cursor) {
        if (*cursor == '\\' || *cursor == '"') escaped += '\\';
        if (static_cast<uint8_t>(*cursor) >= 0x20) escaped += *cursor;
    }
    return escaped;
}

bool decodeAdvertisement(const String &manufacturerData, float &voltage, uint8_t &charge)
{
    // Arduino BLE returns the manufacturer identifier plus its 14 data bytes.
    // A BM2 advertisement therefore forms exactly one AES-128-CBC block.
    if (manufacturerData.length() != 16) return false;

    uint8_t input[16];
    uint8_t output[16];
    uint8_t iv[16] = {};
    memcpy(input, manufacturerData.c_str(), sizeof(input));

    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    const int keyResult = mbedtls_aes_setkey_dec(&aes, kBm2Key, 128);
    const int decryptResult = keyResult == 0
        ? mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, sizeof(input), iv, input, output)
        : keyResult;
    mbedtls_aes_free(&aes);
    if (decryptResult != 0) return false;

    voltage = static_cast<float>((static_cast<uint16_t>(output[6]) << 8) | output[7]) / 100.0f;
    charge = output[8];
    return voltage >= 6.0f && voltage <= 18.0f && charge <= 100;
}

bool decryptBlock(const uint8_t key[16], const uint8_t *input, size_t length, uint8_t output[16])
{
    if (!input || length != 16) return false;
    uint8_t iv[16] = {};
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    const int keyResult = mbedtls_aes_setkey_dec(&aes, key, 128);
    const int decryptResult = keyResult == 0
        ? mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, length, iv, input, output)
        : keyResult;
    mbedtls_aes_free(&aes);
    return decryptResult == 0;
}

bool decryptIndependentBlocks(const uint8_t key[16], const uint8_t *input,
                              size_t length, uint8_t *output)
{
    if (!input || !output || !length || length % 16 != 0 ||
        length > kMaximumNotificationLength) return false;
    for (size_t offset = 0; offset < length; offset += 16) {
        if (!decryptBlock(key, input + offset, 16, output + offset)) return false;
    }
    return true;
}

bool encryptCommand(const uint8_t key[16], const uint8_t *input, size_t length, uint8_t output[16])
{
    if (!input || length == 0 || length > 16) return false;
    uint8_t padded[16] = {};
    uint8_t iv[16] = {};
    memcpy(padded, input, length);
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    const int keyResult = mbedtls_aes_setkey_enc(&aes, key, 128);
    const int encryptResult = keyResult == 0
        ? mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_ENCRYPT, sizeof(padded), iv, padded, output)
        : keyResult;
    mbedtls_aes_free(&aes);
    return encryptResult == 0;
}

bool writeEncryptedCommand(const uint8_t *command, size_t length)
{
    uint8_t encrypted[16];
    return writeCharacteristic && encryptCommand(kBm2Key, command, length, encrypted) &&
        writeCharacteristic->writeValue(encrypted, sizeof(encrypted), false);
}

bool writeBm6EncryptedCommand(const uint8_t *command, size_t length)
{
    uint8_t encrypted[16];
    return writeCharacteristic && encryptCommand(kBm6Key, command, length, encrypted) &&
        writeCharacteristic->writeValue(encrypted, sizeof(encrypted), false);
}

uint32_t decodeThreeBytes(const uint8_t *value)
{
    return (static_cast<uint32_t>(value[0]) << 16) |
        (static_cast<uint32_t>(value[1]) << 8) | value[2];
}

uint16_t nibbleValue(const uint8_t *value, size_t startNibble, size_t nibbleCount)
{
    uint16_t result = 0;
    for (size_t i = 0; i < nibbleCount; ++i) {
        const size_t nibble = startNibble + i;
        const uint8_t part = nibble % 2 == 0 ? value[nibble / 2] >> 4 : value[nibble / 2] & 0x0F;
        result = static_cast<uint16_t>((result << 4) | part);
    }
    return result;
}

void normalizeHistoryOrder()
{
    // Physical BM2 qualification with 2,048 samples showed that E3 returns
    // newest first. All downstream consumers use oldest-to-newest order so
    // timestamps, latestVoltage and display history remain consistent.
    const size_t sampleCount = historyDataLength / 4U;
    uint8_t temporary[4];
    for (size_t left = 0; left < sampleCount / 2U; ++left) {
        const size_t right = sampleCount - 1U - left;
        memcpy(temporary, &historyData[left * 4U], sizeof(temporary));
        memcpy(&historyData[left * 4U], &historyData[right * 4U], sizeof(temporary));
        memcpy(&historyData[right * 4U], temporary, sizeof(temporary));
    }
}

void summarizeHistory()
{
    historySamples = historyDataLength / 4;
    historyLatestVoltage = 0.0f;
    historyMinimumVoltage = 0.0f;
    historyMaximumVoltage = 0.0f;
    historyMinimumCrankVoltage = 0.0f;
    historyBelow118Samples = 0;
    historyBelow120Samples = 0;
    uint32_t validVoltageSamples = 0;
    for (uint32_t i = 0; i < historySamples; ++i) {
        const uint8_t *sample = &historyData[i * 4];
        const float voltage = nibbleValue(sample, 0, 3) / 100.0f;
        const float crank = nibbleValue(sample, 4, 3) / 100.0f;
        // BM6 uses 00000000 gap markers. Keep them in the timeline but never
        // interpret them as a physical 0 V sample.
        if (voltage < 6.0f || voltage > 18.0f) continue;
        if (!validVoltageSamples || voltage < historyMinimumVoltage) historyMinimumVoltage = voltage;
        if (!validVoltageSamples || voltage > historyMaximumVoltage) historyMaximumVoltage = voltage;
        if (historyProtocol == MonitorProtocol::Bm2 && crank >= 6.0f && crank <= 18.0f &&
            (historyMinimumCrankVoltage == 0.0f || crank < historyMinimumCrankVoltage)) {
            historyMinimumCrankVoltage = crank;
        }
        if (voltage < 11.8f) ++historyBelow118Samples;
        if (voltage < 12.0f) ++historyBelow120Samples;
        historyLatestVoltage = voltage;
        ++validVoltageSamples;
    }
    historyComplete = true;
    const uint16_t liveCentiV = static_cast<uint16_t>(lroundf(lastVoltage * 100.0f));
    if (lastSeenMs && lastSeenMs != lastLowAlarmSampleMs &&
        liveCentiV >= 600U && liveCentiV <= 1800U) {
        if (lastLowAlarmSampleMs && lastSeenMs - lastLowAlarmSampleMs > 5U * 60U * 1000U)
            consecutiveLowAlarmCycles = 0;
        lastLowAlarmSampleMs = lastSeenMs;
        if (liveCentiV < 1200U) {
            lowAlarmQualified = true;
        } else if (liveCentiV < 1250U) {
            consecutiveLowAlarmCycles = min<uint8_t>(consecutiveLowAlarmCycles + 1U, 3U);
            if (consecutiveLowAlarmCycles >= 3U) lowAlarmQualified = true;
        } else {
            consecutiveLowAlarmCycles = 0;
            if (liveCentiV >= 1270U) lowAlarmQualified = false;
        }
    }
    if (liveCentiV > 1440U) {
        consecutiveHighAlarmCycles = min<uint8_t>(consecutiveHighAlarmCycles + 1U, 3U);
    } else if (liveCentiV <= 1420U) {
        consecutiveHighAlarmCycles = 0;
        highAlarmQualified = false;
    }
    if (consecutiveHighAlarmCycles >= 3U) highAlarmQualified = true;
    snprintf(historyMessage, sizeof(historyMessage), "complete: %lu samples (%lu min)",
             static_cast<unsigned long>(historySamples),
             static_cast<unsigned long>(historySamples * historyCadenceMinutes));
    Serial.printf("%s history complete: samples=%lu valid=%lu span=%lu min latest=%.2f V min=%.2f V max=%.2f V minCrank=%.2f V below11.8=%lu min\n",
                  historyProtocol == MonitorProtocol::Bm6 ? "BM6" : "BM2",
                  static_cast<unsigned long>(historySamples),
                  static_cast<unsigned long>(validVoltageSamples),
                  static_cast<unsigned long>(historySamples * historyCadenceMinutes), historyLatestVoltage,
                  historyMinimumVoltage, historyMaximumVoltage, historyMinimumCrankVoltage,
                  static_cast<unsigned long>(historyBelow118Samples * historyCadenceMinutes));
    const time_t nowUtc = time(nullptr);
    if ((historyProtocol == MonitorProtocol::Bm2 || historyProtocol == MonitorProtocol::Bm6) &&
        nowUtc >= 1700000000 && historySamples) {
        static uint16_t supplyHistoryCentiV[sizeof(historyData) / 4];
        const size_t bounded = min<size_t>(historySamples, sizeof(supplyHistoryCentiV) / sizeof(supplyHistoryCentiV[0]));
        for (size_t index = 0; index < bounded; ++index) {
            supplyHistoryCentiV[index] = nibbleValue(&historyData[index * 4U], 0, 3);
        }
        const size_t imported = c6OfflineCacheImportSupplyHistory(
            supplyHistoryCentiV, bounded, static_cast<uint32_t>(nowUtc),
            historyProtocol == MonitorProtocol::Bm6
                ? C6SupplyHistorySource::Bm6 : C6SupplyHistorySource::Bm2);
        Serial.printf("%s history cloud queue: imported=%lu samples\n",
                      historyProtocol == MonitorProtocol::Bm6 ? "BM6" : "BM2",
                      static_cast<unsigned long>(imported));
    }
}

void notifyCallback(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool)
{
    uint8_t decoded[kMaximumNotificationLength];
    const uint8_t *key = connectedProtocol == MonitorProtocol::Bm6 ? kBm6Key : kBm2Key;
    const bool decrypted = connectedProtocol == MonitorProtocol::Bm6
        ? decryptIndependentBlocks(key, data, length, decoded)
        : length == 16 && decryptBlock(key, data, length, decoded);
    if (!decrypted) return;

    if (connectedProtocol == MonitorProtocol::Bm6) {
        if (decoded[0] == 0xD1 && decoded[1] == 0x55 && decoded[2] == 0x05) {
            historyExpectedSamples =
                (static_cast<uint32_t>(decoded[3]) << 8) | decoded[4];
            historyDataLength = 0;
            historyReceiving = true;
            strlcpy(historyMessage, "BM6 history receiving", sizeof(historyMessage));
            Serial.printf("BM6 history transfer started: %lu samples\n",
                          static_cast<unsigned long>(historyExpectedSamples));
            return;
        }
        if (historyReceiving && !(decoded[0] == 0xD1 && decoded[1] == 0x55)) {
            // BM6 may place its terminator after history bytes in the same
            // decrypted notification, so it is not necessarily at offset 0.
            size_t terminatorOffset = length;
            for (size_t offset = 0; offset + 6 <= length; ++offset) {
                if (decoded[offset] == 0xFF && decoded[offset + 1] == 0xFE &&
                    decoded[offset + 2] == 0xFE) {
                    terminatorOffset = offset;
                    break;
                }
            }
            const size_t room = kHistoryBufferSize - historyDataLength;
            const size_t copyLength = min(terminatorOffset, room);
            memcpy(&historyData[historyDataLength], decoded, copyLength);
            historyDataLength += copyLength;
            if (terminatorOffset < length) {
                historyReceiving = false;
                const uint32_t framedSize = decodeThreeBytes(&decoded[terminatorOffset + 3]);
                const size_t usefulSize = framedSize >= 9 ? framedSize - 9 : 0;
                if (usefulSize < historyDataLength) historyDataLength = usefulSize;
                historyDataLength -= historyDataLength % 4;
                normalizeHistoryOrder();
                summarizeHistory();
            } else if (copyLength < length) {
                historyReceiving = false;
                strlcpy(historyMessage, "BM6 history buffer overflow", sizeof(historyMessage));
            }
            return;
        }
        if (decoded[0] != 0xD1 || decoded[1] != 0x55 || decoded[2] != 0x07) return;
        const uint16_t voltageCentiV =
            (static_cast<uint16_t>(decoded[7]) << 8) | decoded[8];
        const float voltage = voltageCentiV / 100.0f;
        const int temperature = decoded[3] == 0x01 ? -static_cast<int>(decoded[4]) : decoded[4];
        const uint8_t chargingStatus = decoded[5];
        const uint8_t soc = decoded[6];
        const uint16_t voltageRiseEvents =
            (static_cast<uint16_t>(decoded[9]) << 8) | decoded[10];
        const uint16_t voltageDropEvents =
            (static_cast<uint16_t>(decoded[11]) << 8) | decoded[12];
        if (voltage < 6.0f || voltage > 18.0f || soc > 100 || temperature < -60 || temperature > 100) return;
        portENTER_CRITICAL(&stateMux);
        ++notifications;
        ++decodedFrames;
        lastSeenMs = millis();
        lastVoltage = voltage;
        lastCharge = soc;
        lastTemperatureC = static_cast<float>(temperature);
        lastTemperatureValid = true;
        strlcpy(lastAddress, bm6CandidateAddress, sizeof(lastAddress));
        strlcpy(lastName, "BM6", sizeof(lastName));
        strlcpy(connectionMessage, "BM6 FFF4 notification received", sizeof(connectionMessage));
        portEXIT_CRITICAL(&stateMux);
        Serial.printf("BM6 FFF4: voltage=%.2f V temperature=%d C soc=%u%% chargingStatus=%u voltageRiseEvents=%u voltageDropEvents=%u",
                      voltage, temperature, static_cast<unsigned>(soc),
                      static_cast<unsigned>(chargingStatus),
                      static_cast<unsigned>(voltageRiseEvents),
                      static_cast<unsigned>(voltageDropEvents));
#if defined(MOT_BLE_SENSOR_DISCOVERY)
        Serial.print(" plaintext=");
        for (size_t index = 0; index < sizeof(decoded); ++index) {
            Serial.printf("%02X", decoded[index]);
        }
#endif
        Serial.println();
        return;
    }

    if (decoded[0] == 0xE7) {
        const uint32_t expected = decodeThreeBytes(&decoded[1]);
        historyExpectedSamples = expected;
        historyRequestedSamples = expected < kMaximumHistorySamples ? expected : kMaximumHistorySamples;
        historyCountReceivedMs = millis();
        historySecondCommandPending = historyRequestedSamples > 0;
        historyComplete = expected == 0;
        strlcpy(historyMessage,
                expected == 0 ? "complete: no stored samples" :
                expected <= kMaximumHistorySamples ? "count received; awaiting data request" :
                "count received; bounded data request pending",
                sizeof(historyMessage));
        Serial.printf("BM2 history count: %lu samples; requesting %lu\n",
                      static_cast<unsigned long>(expected),
                      static_cast<unsigned long>(historyRequestedSamples));
        return;
    }
    if (decoded[0] == 0xFF && decoded[1] == 0xFF && decoded[2] == 0xFE) {
        historyDataLength = 0;
        historyReceiving = true;
        strlcpy(historyMessage, "receiving", sizeof(historyMessage));
        Serial.println("BM2 history transfer started");
        return;
    }
    if (historyReceiving) {
        if (decoded[0] == 0xFF && decoded[1] == 0xFE && decoded[2] == 0xFE) {
            historyReceiving = false;
            const uint32_t framedSize = decodeThreeBytes(&decoded[3]);
            const size_t usefulSize = framedSize >= 9 ? framedSize - 9 : 0;
            if (usefulSize < historyDataLength) historyDataLength = usefulSize;
            historyDataLength -= historyDataLength % 4;
            normalizeHistoryOrder();
            summarizeHistory();
            return;
        }
        const size_t room = kHistoryBufferSize - historyDataLength;
        const size_t copyLength = length < room ? length : room;
        memcpy(&historyData[historyDataLength], decoded, copyLength);
        historyDataLength += copyLength;
        if (copyLength < length) {
            historyReceiving = false;
            strlcpy(historyMessage, "history buffer overflow", sizeof(historyMessage));
        }
        return;
    }
    if (decoded[0] != 0xF5) return;

    const uint16_t packed = (static_cast<uint16_t>(decoded[1]) << 8) | decoded[2];
    const float voltage = static_cast<float>(packed >> 4) / 100.0f;
    if (voltage < 6.0f || voltage > 18.0f) return;

    portENTER_CRITICAL(&stateMux);
    ++notifications;
    ++decodedFrames;
    lastSeenMs = millis();
    lastVoltage = voltage;
    lastCharge = 0;
    lastTemperatureValid = false;
    strlcpy(lastAddress, lastCandidateAddress, sizeof(lastAddress));
    strlcpy(lastName, lastCandidateName, sizeof(lastName));
    strlcpy(connectionMessage, "FFF4 voltage notification received", sizeof(connectionMessage));
    portEXIT_CRITICAL(&stateMux);
    Serial.printf("BM2 FFF4 voltage: %.2f V\n", voltage);
}

class Bm2ClientCallbacks final : public BLEClientCallbacks {
public:
    void onDisconnect(BLEClient *) override
    {
        portENTER_CRITICAL(&stateMux);
        subscribed = false;
        writeCharacteristic = nullptr;
        connectedProtocol = MonitorProtocol::None;
        disconnectLastAttemptMs = 0;
        staleDisconnectFailures = 0;
        strlcpy(connectionMessage, "disconnected", sizeof(connectionMessage));
        portEXIT_CRITICAL(&stateMux);
        Serial.println("BM2 GATT disconnected");
    }
};

Bm2ClientCallbacks clientCallbacks;

String lowerCopy(String value)
{
    value.toLowerCase();
    return value;
}

String hexBytes(const String &value)
{
    static const char digits[] = "0123456789ABCDEF";
    String out;
    const size_t length = value.length() > 32 ? 32 : value.length();
    out.reserve(length * 2);
    for (size_t i = 0; i < length; ++i) {
        const uint8_t byte = static_cast<uint8_t>(value.charAt(i));
        out += digits[byte >> 4];
        out += digits[byte & 0x0F];
    }
    return out;
}

class Bm2AdvertisedDeviceCallbacks final : public BLEAdvertisedDeviceCallbacks {
public:
    void onResult(BLEAdvertisedDevice device) override
    {
        portENTER_CRITICAL(&stateMux);
        ++advertisements;
        portEXIT_CRITICAL(&stateMux);
        const String address = device.getAddress().toString();
        const String name = device.haveName() ? device.getName() : String("unknown");
        const String manufacturerData = device.haveManufacturerData()
            ? device.getManufacturerData() : String();
        const bool advertisesFbb0 = device.isAdvertisingService(BLEUUID("fbb0"));
        c6TpmsDecodeAdvertisement(manufacturerData, name, address, device.getRSSI(),
                                  advertisesFbb0);
#ifdef MOT_BLE_SENSOR_DISCOVERY
        // Discovery images retain the complete passive evidence needed to add a
        // new BatMon or TPMS family later.  This does not make the device a
        // pairing candidate and never changes the persisted assignment registry.
        const bool advertisesFff0ForDiscovery =
            device.isAdvertisingService(BLEUUID("fff0"));
        const String discoveryManufacturerHex = hexBytes(manufacturerData);
        bool printDiscovery = false;
        portENTER_CRITICAL(&stateMux);
        printDiscovery = strcmp(lastDiscoveryAddress, address.c_str()) != 0 ||
            strcmp(lastDiscoveryName, name.c_str()) != 0 ||
            strcmp(lastDiscoveryManufacturerHex,
                   discoveryManufacturerHex.c_str()) != 0 ||
            lastDiscoveryAdvertisesFff0 != advertisesFff0ForDiscovery;
        strlcpy(lastDiscoveryAddress, address.c_str(), sizeof(lastDiscoveryAddress));
        strlcpy(lastDiscoveryName, name.c_str(), sizeof(lastDiscoveryName));
        strlcpy(lastDiscoveryManufacturerHex, discoveryManufacturerHex.c_str(),
                sizeof(lastDiscoveryManufacturerHex));
        lastDiscoveryAdvertisesFff0 = advertisesFff0ForDiscovery;
        portEXIT_CRITICAL(&stateMux);
        if (printDiscovery) {
            Serial.printf("BLE_SENSOR_RAW address=%s addressType=%u name=%s rssi=%d fff0=%s fbb0=%s manufacturerLen=%u manufacturer=%s\n",
                          address.c_str(),
                          static_cast<unsigned>(device.getAddressType()),
                          name.c_str(), device.getRSSI(),
                          advertisesFff0ForDiscovery ? "yes" : "no",
                          advertisesFbb0 ? "yes" : "no",
                          static_cast<unsigned>(manufacturerData.length()),
                          discoveryManufacturerHex.c_str());
        }
#endif
        const bool selectedMonitor = addressMatchesBinding(address);
#if !defined(MOT_BLE_SENSOR_DISCOVERY)
        if (!pairingWindowActive && !selectedMonitor) return;
#endif
        const String lowerName = lowerCopy(name);
        const bool advertisesFff0 = device.isAdvertisingService(BLEUUID("fff0"));
        const bool likelyName = lowerName.indexOf("battery") >= 0 ||
            lowerName.indexOf("ancel") >= 0 || lowerName.indexOf("bm2") >= 0 ||
            lowerName.indexOf("bm6") >= 0;
        const bool bm6Name = lowerName == "bm6" || lowerName.startsWith("bm6 ");
        const bool assignedAsBm6 = selectedMonitor &&
            c6ConfigLocalPeripheral(C6LocalPeripheralSlot::BoardBattery).protocol == "bm6";
        const bool effectiveBm6 =
#if defined(MOT_BLE_SENSOR_DISCOVERY)
            bm6Name || assignedAsBm6 ||
            (address == "3c:ab:72:ea:95:68" && advertisesFff0);
#else
            pairingWindowActive ? bm6Name : assignedAsBm6;
#endif
        // Some BM2-family firmware exposes FFF0 only after connection and
        // advertises merely as "Battery Monitor". Retain that named candidate;
        // connectMonitor still rejects it unless FFF0/FFF4 are really present.
        const bool bm2GattCandidate = !effectiveBm6 && (advertisesFff0 || likelyName)
#if defined(MOT_BLE_SENSOR_DISCOVERY)
            && (selectedMonitor || pairingWindowActive)
#endif
            ;
        const bool candidate = likelyName || advertisesFff0 || manufacturerData.length() == 16;

        // The local chooser lists only devices that advertise the known service
        // or a BM-family name. A coincidental 16-byte manufacturer field alone
        // is sufficient for passive diagnosis, but never for user assignment.
        if (pairingWindowActive && (likelyName || advertisesFff0)) {
            rememberPairingCandidate(address, name, bm6Name ? "bm6" : "bm2",
                                     device.getRSSI(), device.getAddressType());
        }

        if (candidate) {
            const String manufacturerHex = hexBytes(manufacturerData);
            bool printCandidate = false;
            portENTER_CRITICAL(&stateMux);
            ++candidateFrames;
            printCandidate = strcmp(lastCandidateAddress, address.c_str()) != 0 ||
                strcmp(lastCandidateName, name.c_str()) != 0 ||
                strcmp(lastCandidateManufacturerHex, manufacturerHex.c_str()) != 0 ||
                lastCandidateAdvertisesFff0 != advertisesFff0;
            strlcpy(lastCandidateAddress, address.c_str(), sizeof(lastCandidateAddress));
            strlcpy(lastCandidateName, name.c_str(), sizeof(lastCandidateName));
            strlcpy(lastCandidateManufacturerHex, manufacturerHex.c_str(),
                    sizeof(lastCandidateManufacturerHex));
            lastCandidateManufacturerLength = manufacturerData.length();
            lastCandidateAdvertisesFff0 = advertisesFff0;
            lastCandidateAddressType = device.getAddressType();
            if (effectiveBm6 && selectedMonitor) {
                strlcpy(bm6CandidateAddress, address.c_str(), sizeof(bm6CandidateAddress));
                bm6CandidateAddressType = device.getAddressType();
            } else if (bm2GattCandidate && selectedMonitor) {
                // Automatic acquisition is authoritative only for the exact
                // persisted binding. Pairing candidates remain isolated in
                // pairingCandidates until the user explicitly binds one.
                strlcpy(bm2CandidateAddress, address.c_str(), sizeof(bm2CandidateAddress));
                bm2CandidateAddressType = device.getAddressType();
            }
            portEXIT_CRITICAL(&stateMux);
            if (printCandidate) {
                Serial.printf("BM2 candidate: address=%s name=%s rssi=%d fff0=%s manufacturerLen=%u manufacturer=%s\n",
                              address.c_str(), name.c_str(), device.getRSSI(),
                              advertisesFff0 ? "yes" : "no",
                              static_cast<unsigned>(manufacturerData.length()),
                              manufacturerHex.c_str());
            }
        }

        // Discovery must never make an unassigned nearby monitor authoritative.
        if (!selectedMonitor) return;

        if (!device.haveManufacturerData()) return;

        float voltage = 0.0f;
        uint8_t charge = 0;
        if (!decodeAdvertisement(manufacturerData, voltage, charge)) {
            if (likelyName) {
                portENTER_CRITICAL(&stateMux);
                ++rejectedFrames;
                portEXIT_CRITICAL(&stateMux);
            }
            return;
        }

        portENTER_CRITICAL(&stateMux);
        ++decodedFrames;
        lastSeenMs = millis();
        lastVoltage = voltage;
        lastCharge = charge;
        lastTemperatureValid = false;
        lastRssi = device.getRSSI();
        strlcpy(lastAddress, address.c_str(), sizeof(lastAddress));
        strlcpy(lastName, name.c_str(), sizeof(lastName));
        portEXIT_CRITICAL(&stateMux);

        Serial.printf("BM2 decoded: address=%s name=%s rssi=%d voltage=%.2f V charge=%u%%\n",
                      address.c_str(), name.c_str(), device.getRSSI(), voltage,
                      static_cast<unsigned>(charge));
    }
};

Bm2AdvertisedDeviceCallbacks advertisedDeviceCallbacks;

bool scanBlockedByOta()
{
    return c6DisplayWifiOtaExclusiveMode() || c6RemoteOtaPriorityPending();
}

bool scanMemoryHealthy(size_t minimumFreeHeap, size_t minimumLargestBlock)
{
    return ESP.getFreeHeap() >= minimumFreeHeap &&
        heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= minimumLargestBlock;
}

bool startScanSlice()
{
    if (!scanner || scanner->isScanning() || !scanSessionActive) return false;
    if (scanBlockedByOta()) {
        ++scanOtaDeferrals;
        return false;
    }
    if (!scanMemoryHealthy(kScanStartMinimumFreeHeap,
                           kScanStartMinimumLargestBlock)) {
        ++scanMemoryDeferrals;
        return false;
    }
    const uint32_t now = millis();
    const uint32_t remainingMs = static_cast<int32_t>(scanSessionDeadlineMs - now) > 0
        ? scanSessionDeadlineMs - now : 0;
    if (!remainingMs) return false;
    const uint32_t remainingSeconds = (remainingMs + 999U) / 1000U;
    const uint32_t sliceSeconds = remainingSeconds < kScanSliceSeconds
        ? remainingSeconds : kScanSliceSeconds;
    scanner->clearResults();
    // Deliberately do not provide BLEScan's by-value completion callback. It
    // copies the complete result map on the NimBLE host task and can terminate
    // the firmware when fragmented heap cannot satisfy that copy.
    if (!scanner->start(sliceSeconds, nullptr, false)) return false;
    ++scanSlices;
    return true;
}
}

void c6Bm2DiagSetup()
{
    BLEDevice::init("");
    scanner = BLEDevice::getScan();
    scanner->setActiveScan(true);
    scanner->setInterval(kBleScanIntervalMs);
    scanner->setWindow(kBleScanWindowMs);
    // One callback per BLE identity in a scan is enough for the latest-value
    // snapshot and avoids the Arduino BLE duplicate payload accumulator growing
    // until it starves TLS and Display BLE on a busy radio channel.
    scanner->setAdvertisedDeviceCallbacks(&advertisedDeviceCallbacks, false, true);
    Serial.println("BM2/BM6 auto diagnostic ready: close the smartphone app; results appear in local Runtime diagnostics");
}

bool c6Bm2DiagStartScan(uint32_t durationSeconds)
{
    if (!scanner || scanner->isScanning() || scanSessionActive ||
        (client && client->isConnected())) return false;
    if (durationSeconds == 0) durationSeconds = kScanDurationSeconds;
    lastScanAttemptMs = millis();
    if (scanBlockedByOta()) {
        ++scanOtaDeferrals;
        Serial.println("BM2 scan deferred: OTA has BLE/network priority");
        return false;
    }
    if (!scanMemoryHealthy(kScanStartMinimumFreeHeap,
                           kScanStartMinimumLargestBlock)) {
        ++scanMemoryDeferrals;
        Serial.printf("BM2 scan deferred: heap free=%u largest=%u\n",
                      static_cast<unsigned>(ESP.getFreeHeap()),
                      static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
        return false;
    }
    scanner->clearResults();
    scanSessionActive = true;
    scanSessionDeadlineMs = millis() + durationSeconds * 1000U;
    if (!startScanSlice()) {
        scanSessionActive = false;
        scanSessionDeadlineMs = 0;
        return false;
    }
    lastScanStartMs = millis();
    ++scanStarts;
    Serial.printf("BM2 active identification scan started for %lu seconds in %lu-second bounded slices\n",
                  static_cast<unsigned long>(durationSeconds),
                  static_cast<unsigned long>(kScanSliceSeconds));
    return true;
}

bool connectMonitor(const char *address, uint8_t addressType, MonitorProtocol protocol)
{
    c6Bm2DiagStopScan();
    if (!client) {
        client = BLEDevice::createClient();
        client->setClientCallbacks(&clientCallbacks);
    }
    if (client->isConnected()) client->disconnect();

    const char *label = protocol == MonitorProtocol::Bm6 ? "BM6" : "BM2";
    Serial.printf("%s GATT connecting to %s\n", label, address);
    if (!client->connect(BLEAddress(String(address), addressType), addressType, kConnectTimeoutMs)) {
        ++connectionFailures;
        strlcpy(connectionMessage, "GATT connection failed", sizeof(connectionMessage));
        return false;
    }
    BLERemoteService *service = client->getService(kBm2ServiceUuid);
    BLERemoteCharacteristic *notify = service ? service->getCharacteristic(kBm2NotifyUuid) : nullptr;
    writeCharacteristic = service ? service->getCharacteristic(kBm2WriteUuid) : nullptr;
    if (!notify || !notify->canNotify()) {
        ++connectionFailures;
        strlcpy(connectionMessage, "FFF4 notify characteristic unavailable", sizeof(connectionMessage));
        client->disconnect();
        return false;
    }
#if defined(CONFIG_NIMBLE_ENABLED)
    subscribed = notify->subscribe(true, notifyCallback, true);
#else
    notify->registerForNotify(notifyCallback, true);
    subscribed = true;
#endif
    if (!subscribed) {
        ++connectionFailures;
        strlcpy(connectionMessage, "FFF4 subscription failed", sizeof(connectionMessage));
        client->disconnect();
        return false;
    }
    connectedProtocol = protocol;
    lastTemperatureValid = false;
    if (protocol == MonitorProtocol::Bm6) {
        const uint8_t activation[16] = {0xD1, 0x55, 0x07};
        uint8_t encrypted[16];
        if (!writeCharacteristic || !writeCharacteristic->canWrite() ||
            !encryptCommand(kBm6Key, activation, sizeof(activation), encrypted) ||
            !writeCharacteristic->writeValue(encrypted, sizeof(encrypted), true)) {
            ++connectionFailures;
            strlcpy(connectionMessage, "BM6 activation failed", sizeof(connectionMessage));
            client->disconnect();
            return false;
        }
        strlcpy(connectionMessage, "BM6 activated; awaiting FFF4", sizeof(connectionMessage));
        Serial.println("BM6 GATT connected; activation query sent and FFF4 subscribed");
    } else {
        strlcpy(connectionMessage, "BM2 connected; awaiting FFF4 voltage", sizeof(connectionMessage));
        Serial.println("BM2 GATT connected; subscribed to FFF4 without writing commands");
    }
    return true;
}

bool c6Bm2DiagConnect()
{
    char address[sizeof(lastCandidateAddress)];
    uint8_t addressType;
    portENTER_CRITICAL(&stateMux);
    strlcpy(address, bm2CandidateAddress, sizeof(address));
    addressType = bm2CandidateAddressType;
    ++connectionAttempts;
    portEXIT_CRITICAL(&stateMux);
    if (!address[0]) {
        strlcpy(connectionMessage, "no scanned BM2 candidate", sizeof(connectionMessage));
        Serial.println("BM2 connect requires a scanned Battery Monitor/FFF0 candidate");
        return false;
    }
    return connectMonitor(address, addressType, MonitorProtocol::Bm2);
}

bool c6Bm6DiagConnect()
{
    char address[sizeof(bm6CandidateAddress)];
    uint8_t addressType;
    portENTER_CRITICAL(&stateMux);
    strlcpy(address, bm6CandidateAddress, sizeof(address));
    addressType = bm6CandidateAddressType;
    ++connectionAttempts;
    portEXIT_CRITICAL(&stateMux);
    if (!address[0]) {
        strlcpy(connectionMessage, "no scanned BM6 candidate", sizeof(connectionMessage));
        Serial.println("BM6 connect requires a scanned device named BM6");
        return false;
    }
    return connectMonitor(address, addressType, MonitorProtocol::Bm6);
}

void c6Bm2DiagDisconnect()
{
    if (client && client->isConnected()) {
        const int disconnectResult = client->disconnect();
        disconnectLastAttemptMs = millis();
        ++disconnectAttempts;
        if (disconnectResult != 0) {
            // The GATT session is still live. Keep its protocol,
            // characteristic and subscription so the next bounded capture can
            // reuse it instead of entering a protocol-less stale state.
            strlcpy(connectionMessage, "disconnect failed; live session retained",
                    sizeof(connectionMessage));
            return;
        }
        strlcpy(connectionMessage, "disconnect requested", sizeof(connectionMessage));
        return;
    }
    subscribed = false;
    writeCharacteristic = nullptr;
    connectedProtocol = MonitorProtocol::None;
    strlcpy(connectionMessage, "disconnected", sizeof(connectionMessage));
}

bool c6Bm2DiagRequestHistory()
{
    if (connectedProtocol != MonitorProtocol::Bm2 || !client || !client->isConnected() || !subscribed || !writeCharacteristic ||
        !writeCharacteristic->canWrite()) {
        strlcpy(historyMessage, "connect first or FFF3 unavailable", sizeof(historyMessage));
        return false;
    }
    const uint8_t request[] = {0xE7, 0x01};
    historyDataLength = 0;
    historyExpectedSamples = 0;
    historyRequestedSamples = 0;
    historySamples = 0;
    historyReceiving = false;
    historySecondCommandPending = false;
    historyComplete = false;
    historyProtocol = MonitorProtocol::Bm2;
    historyCadenceMinutes = kBm2HistoryCadenceMinutes;
    strlcpy(historyMessage, "requesting count", sizeof(historyMessage));
    if (!writeEncryptedCommand(request, sizeof(request))) {
        strlcpy(historyMessage, "count request failed", sizeof(historyMessage));
        return false;
    }
    Serial.println("BM2 history count requested (no configuration write)");
    return true;
}

bool c6Bm6DiagRequestHistory()
{
    if (connectedProtocol != MonitorProtocol::Bm6 || !client || !client->isConnected() ||
        !subscribed || !writeCharacteristic || !writeCharacteristic->canWrite()) {
        strlcpy(historyMessage, "connect BM6 first or FFF3 unavailable", sizeof(historyMessage));
        return false;
    }
    const uint16_t requested = static_cast<uint16_t>(min<uint32_t>(
        kMaximumBm6HistorySamples, UINT16_MAX));
    const uint8_t request[16] = {
        0xD1, 0x55, 0x05, 0x00, 0x00, 0x00, 0x00,
        static_cast<uint8_t>(requested >> 8),
        static_cast<uint8_t>(requested),
    };
    historyDataLength = 0;
    historyExpectedSamples = requested;
    historyRequestedSamples = requested;
    historySamples = 0;
    historyReceiving = false;
    historySecondCommandPending = false;
    historyComplete = false;
    historyProtocol = MonitorProtocol::Bm6;
    historyCadenceMinutes = kBm6HistoryCadenceMinutes;
    strlcpy(historyMessage, "requesting BM6 history", sizeof(historyMessage));
    if (!writeBm6EncryptedCommand(request, sizeof(request))) {
        strlcpy(historyMessage, "BM6 history request failed", sizeof(historyMessage));
        return false;
    }
    Serial.printf("BM6 history requested: %u samples (read only)\n",
                  static_cast<unsigned>(requested));
    return true;
}

void c6Bm2DiagDumpHistory()
{
    if (!historyComplete) {
        Serial.println("BM2 history is not complete");
        return;
    }
    const uint32_t now = static_cast<uint32_t>(time(nullptr));
    Serial.println("BM2_HISTORY index,utc,voltage_v,min_crank_v,type");
    for (uint32_t i = 0; i < historySamples; ++i) {
        const uint8_t *sample = &historyData[i * 4];
        const float voltage = nibbleValue(sample, 0, 3) / 100.0f;
        const float crank = nibbleValue(sample, 4, 3) / 100.0f;
        const uint8_t type = static_cast<uint8_t>(nibbleValue(sample, 7, 1));
        const uint32_t ageSeconds =
            (historySamples - 1 - i) * historyCadenceMinutes * 60U;
        Serial.printf("BM2_HISTORY %lu,%lu,%.2f,%.2f,%u\n",
                      static_cast<unsigned long>(i),
                      static_cast<unsigned long>(now > ageSeconds ? now - ageSeconds : 0),
                      voltage, crank, static_cast<unsigned>(type));
    }
}

void c6Bm2DiagStopScan()
{
    const bool wasActive = scanSessionActive || (scanner && scanner->isScanning());
    scanSessionActive = false;
    scanSessionDeadlineMs = 0;
    if (scanner) {
        if (scanner->isScanning()) scanner->stop();
        scanner->clearResults();
    }
    if (wasActive) {
        c6DisplayBleResumeAdvertising();
        Serial.println("BM2 passive BLE scan stopped");
    }
}

void c6Bm2DiagLoop()
{
    const uint32_t now = millis();
    if (scanSessionActive) {
        if (scanBlockedByOta()) {
            ++scanOtaDeferrals;
            c6Bm2DiagStopScan();
            strlcpy(autoMessage, "BLE scan stopped: OTA priority", sizeof(autoMessage));
            return;
        }
        if (!scanMemoryHealthy(kScanStopMinimumFreeHeap,
                               kScanStopMinimumLargestBlock)) {
            ++scanMemoryStops;
            Serial.printf("BM2 scan stopped: heap guard free=%u largest=%u\n",
                          static_cast<unsigned>(ESP.getFreeHeap()),
                          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
            c6Bm2DiagStopScan();
            strlcpy(autoMessage, "BLE scan stopped: heap guard", sizeof(autoMessage));
            return;
        }
        if (!scanner->isScanning()) {
            scanner->clearResults();
            if (static_cast<int32_t>(now - scanSessionDeadlineMs) >= 0) {
                scanSessionActive = false;
                scanSessionDeadlineMs = 0;
                c6DisplayBleResumeAdvertising();
                Serial.println("BM2 active identification scan completed");
            } else if (!startScanSlice()) {
                ++scanMemoryStops;
                c6Bm2DiagStopScan();
                strlcpy(autoMessage, "BLE scan stopped: slice restart failed",
                        sizeof(autoMessage));
                return;
            }
        }
    }
    if (pairingWindowActive) {
        if (now - pairingWindowStartedMs >= kPairingWindowMs) {
            pairingWindowActive = false;
            c6Bm2DiagStopScan();
            strlcpy(autoMessage, "local battery-monitor pairing window expired",
                    sizeof(autoMessage));
        }
        return;
    }
    // Bluedroid reports disconnect completion asynchronously. A missed or
    // failed close event previously left isConnected() true while no protocol
    // session existed, permanently blocking every later scan. Retry the close
    // until the transport really becomes idle; never scan/connect over a stale
    // GATT session.
    if (client && client->isConnected() && connectedProtocol == MonitorProtocol::None) {
        if (disconnectLastAttemptMs == 0 || now - disconnectLastAttemptMs >= kDisconnectRetryMs) {
            const int result = client->disconnect();
            disconnectLastAttemptMs = now;
            ++disconnectAttempts;
            // A successful disconnect request is only an asynchronous request;
            // it is not proof that the client left the connected state.  Count
            // every retry until onDisconnect actually confirms closure.  The
            // previous result-based reset could alternate 0/error forever and
            // was observed 76 times on B.025 without reaching recovery.
            ++staleDisconnectFailures;
            strlcpy(connectionMessage,
                    result == 0 ? "stale GATT disconnect retried" : "stale GATT disconnect retry failed",
                    sizeof(connectionMessage));
            Serial.printf("BM2 stale GATT disconnect retry: result=%d attempt=%lu\n",
                          result, static_cast<unsigned long>(disconnectAttempts));
            if (staleDisconnectFailures >= kMaximumStaleDisconnectFailures) {
                Serial.println("BM2 stale GATT client: rebuilding shared BLE stack");
                BLEDevice::deinit(false);
                delay(100);
                client = nullptr;
                scanner = nullptr;
                writeCharacteristic = nullptr;
                subscribed = false;
                connectedProtocol = MonitorProtocol::None;
                disconnectLastAttemptMs = 0;
                staleDisconnectFailures = 0;
                ++bleStackRecoveries;
                c6DisplayBleSetup();
                c6Bm2DiagSetup();
                autoPhase = AutoDiagnosticPhase::WaitingForScan;
                autoProtocol = MonitorProtocol::None;
                autoConnectionAttempts = 0;
                autoNextAttemptMs = millis();
                strlcpy(autoMessage, "BLE stack recovered; BM2/BM6 rescan due",
                        sizeof(autoMessage));
                strlcpy(connectionMessage, "BLE stack recovered", sizeof(connectionMessage));
            }
        }
        return;
    }
    if (c6ConfigLocalPeripheral(C6LocalPeripheralSlot::BoardBattery).address.isEmpty() &&
        !c6TpmsDiagnosticEnabled())
        return;
    if ((autoPhase == AutoDiagnosticPhase::Complete ||
         autoPhase == AutoDiagnosticPhase::Failed) && autoCompletedMs &&
        now - autoCompletedMs >= kAutoRefreshIntervalMs) {
        const bool retryAfterFailure = autoPhase == AutoDiagnosticPhase::Failed;
        autoConnectionAttempts = 0;
        if (client && client->isConnected() && subscribed &&
            connectedProtocol != MonitorProtocol::None) {
            autoPhase = AutoDiagnosticPhase::Capturing;
            autoProtocol = connectedProtocol;
            autoConnectionStartedMs = now;
            autoNotificationBaseline = notifications;
            autoHistoryRequested = false;
            strlcpy(autoMessage, "scheduled refresh reusing live BM2/BM6 session",
                    sizeof(autoMessage));
        } else {
            autoPhase = AutoDiagnosticPhase::WaitingForScan;
            autoProtocol = MonitorProtocol::None;
            autoNextAttemptMs = now;
            strlcpy(autoMessage,
                    retryAfterFailure ?
                        "scheduled retry after failed BM2/BM6 cycle" :
                        "scheduled BM2/BM6 refresh due",
                    sizeof(autoMessage));
        }
    }
    if (historySecondCommandPending && now - historyCountReceivedMs >= kHistorySecondCommandDelayMs) {
        historySecondCommandPending = false;
        const uint8_t request[] = {
            0xE3, 0x00, 0x00,
            static_cast<uint8_t>(historyRequestedSamples >> 24),
            static_cast<uint8_t>(historyRequestedSamples >> 16),
            static_cast<uint8_t>(historyRequestedSamples >> 8),
            static_cast<uint8_t>(historyRequestedSamples),
        };
        if (writeEncryptedCommand(request, sizeof(request))) {
            strlcpy(historyMessage, "data requested", sizeof(historyMessage));
            Serial.printf("BM2 history data requested: %lu samples (read only)\n",
                          static_cast<unsigned long>(historyRequestedSamples));
        } else {
            strlcpy(historyMessage, "data request failed", sizeof(historyMessage));
        }
    }
    const bool connected = client && client->isConnected();
    if (connected && (autoPhase == AutoDiagnosticPhase::Capturing ||
                      autoPhase == AutoDiagnosticPhase::RequestingHistory)) {
        const bool receivedNotification = notifications > autoNotificationBaseline;
        if (autoProtocol == MonitorProtocol::Bm2 && !autoHistoryRequested &&
            now - autoConnectionStartedMs >= kAutoHistoryDelayMs) {
            autoHistoryRequested = true;
            if (c6Bm2DiagRequestHistory()) {
                autoPhase = AutoDiagnosticPhase::RequestingHistory;
                strlcpy(autoMessage, "BM2 live capture active; bounded history query in progress", sizeof(autoMessage));
            } else {
                strlcpy(autoMessage, "BM2 live capture active; history query could not start", sizeof(autoMessage));
            }
        }
        if (autoProtocol == MonitorProtocol::Bm6 && receivedNotification &&
            !autoHistoryRequested && now - autoConnectionStartedMs >= kAutoHistoryDelayMs) {
            autoHistoryRequested = true;
            if (c6Bm6DiagRequestHistory()) {
                autoPhase = AutoDiagnosticPhase::RequestingHistory;
                strlcpy(autoMessage, "BM6 live capture active; bounded history query in progress", sizeof(autoMessage));
            } else {
                strlcpy(autoMessage, "BM6 live capture active; history query could not start", sizeof(autoMessage));
            }
        }
        const bool bm2Done = autoProtocol == MonitorProtocol::Bm2 &&
            autoHistoryRequested && historyComplete;
        const bool bm6Done = autoProtocol == MonitorProtocol::Bm6 &&
            autoHistoryRequested && historyComplete;
        if (bm2Done || bm6Done) {
            autoPhase = AutoDiagnosticPhase::Complete;
            autoCompletedMs = now;
            strlcpy(autoMessage,
                    bm2Done ? "BM2 live values and bounded history captured; connection released" :
                              "BM6 live values and bounded history captured; connection released",
                    sizeof(autoMessage));
            c6Bm2DiagDisconnect();
            Serial.println(autoMessage);
            return;
        }
        if (now - autoConnectionStartedMs >= kAutoCaptureTimeoutMs) {
            autoPhase = receivedNotification ? AutoDiagnosticPhase::Complete : AutoDiagnosticPhase::Failed;
            autoCompletedMs = now;
            strlcpy(autoMessage,
                    receivedNotification ? "live values captured; diagnostic window ended and connection released" :
                                           "no valid notification within 60 seconds; close the smartphone app and reboot to retry",
                    sizeof(autoMessage));
            c6Bm2DiagDisconnect();
            Serial.println(autoMessage);
            return;
        }
        return;
    }
    if (!scanner || scanner->isScanning() || connected) return;

    if (autoPhase != AutoDiagnosticPhase::Complete && autoPhase != AutoDiagnosticPhase::Failed &&
        autoConnectionAttempts < kAutoMaximumConnectionAttempts &&
        now >= autoNextAttemptMs &&
        (bm6CandidateAddress[0] || bm2CandidateAddress[0])) {
        autoPhase = AutoDiagnosticPhase::CandidateFound;
        autoProtocol = bm6CandidateAddress[0] ? MonitorProtocol::Bm6 : MonitorProtocol::Bm2;
        ++autoConnectionAttempts;
        autoNotificationBaseline = notifications;
        autoHistoryRequested = false;
        autoPhase = AutoDiagnosticPhase::Connecting;
        strlcpy(autoMessage,
                autoProtocol == MonitorProtocol::Bm6 ? "BM6 found; opening bounded diagnostic connection" :
                                                       "BM2 found; opening bounded diagnostic connection",
                sizeof(autoMessage));
        if (autoProtocol == MonitorProtocol::Bm2) ++connectionAttempts;
        const bool connectedNow = autoProtocol == MonitorProtocol::Bm6
            ? c6Bm6DiagConnect() : connectMonitor(bm2CandidateAddress, bm2CandidateAddressType, MonitorProtocol::Bm2);
        if (connectedNow) {
            autoConnectionStartedMs = millis();
            autoPhase = AutoDiagnosticPhase::Capturing;
            strlcpy(autoMessage,
                    autoProtocol == MonitorProtocol::Bm6 ? "BM6 connected; collecting live values" :
                                                           "BM2 connected; collecting live values before history query",
                    sizeof(autoMessage));
        } else if (autoConnectionAttempts >= kAutoMaximumConnectionAttempts) {
            autoPhase = AutoDiagnosticPhase::Failed;
            autoCompletedMs = millis();
            strlcpy(autoMessage,
                    "connection failed three times; close the smartphone app and reboot to retry",
                    sizeof(autoMessage));
        } else {
            autoPhase = AutoDiagnosticPhase::WaitingForScan;
            autoNextAttemptMs = millis() + kScanIntervalMs;
            strlcpy(autoMessage,
                    "connection failed; monitor may be in use by the smartphone app; retrying after next scan",
                    sizeof(autoMessage));
        }
        return;
    }
    const bool retryWindowOpen = lastScanAttemptMs == 0 ||
        now - lastScanAttemptMs >= kScanRetryAfterDeferralMs;
    const bool firstScanDue = scanStarts == 0 && now >= kInitialScanDelayMs &&
        retryWindowOpen;
    const bool repeatScanDue = autoPhase != AutoDiagnosticPhase::Complete &&
        autoPhase != AutoDiagnosticPhase::Failed && scanStarts > 0 &&
        now - lastScanStartMs >= kScanIntervalMs && retryWindowOpen;
    if (firstScanDue || repeatScanDue) c6Bm2DiagStartScan();
}

String c6Bm2DiagStatusJson()
{
    uint32_t localAdvertisements;
    uint32_t localDecodedFrames;
    uint32_t localRejectedFrames;
    uint32_t localCandidateFrames;
    uint32_t localLastSeenMs;
    float localVoltage;
    uint8_t localCharge;
    int localRssi;
    char localAddress[sizeof(lastAddress)];
    char localName[sizeof(lastName)];
    char localCandidateAddress[sizeof(lastCandidateAddress)];
    char localCandidateName[sizeof(lastCandidateName)];
    char localCandidateManufacturerHex[sizeof(lastCandidateManufacturerHex)];
    size_t localCandidateManufacturerLength;
    bool localCandidateAdvertisesFff0;
    uint32_t localConnectionAttempts;
    uint32_t localConnectionFailures;
    uint32_t localNotifications;
    bool localSubscribed;
    char localConnectionMessage[sizeof(connectionMessage)];
    char localHistoryMessage[sizeof(historyMessage)];
    portENTER_CRITICAL(&stateMux);
    localAdvertisements = advertisements;
    localDecodedFrames = decodedFrames;
    localRejectedFrames = rejectedFrames;
    localCandidateFrames = candidateFrames;
    localLastSeenMs = lastSeenMs;
    localVoltage = lastVoltage;
    localCharge = lastCharge;
    localRssi = lastRssi;
    strlcpy(localAddress, lastAddress, sizeof(localAddress));
    strlcpy(localName, lastName, sizeof(localName));
    strlcpy(localCandidateAddress, lastCandidateAddress, sizeof(localCandidateAddress));
    strlcpy(localCandidateName, lastCandidateName, sizeof(localCandidateName));
    strlcpy(localCandidateManufacturerHex, lastCandidateManufacturerHex,
            sizeof(localCandidateManufacturerHex));
    localCandidateManufacturerLength = lastCandidateManufacturerLength;
    localCandidateAdvertisesFff0 = lastCandidateAdvertisesFff0;
    localConnectionAttempts = connectionAttempts;
    localConnectionFailures = connectionFailures;
    localNotifications = notifications;
    localSubscribed = subscribed;
    strlcpy(localConnectionMessage, connectionMessage, sizeof(localConnectionMessage));
    strlcpy(localHistoryMessage, historyMessage, sizeof(localHistoryMessage));
    portEXIT_CRITICAL(&stateMux);

    String out = "{\"enabled\":true,\"scanning\":";
    out += scanner && scanner->isScanning() ? "true" : "false";
    out += ",\"scanStarts\":" + String(scanStarts);
    out += ",\"scanSlices\":" + String(scanSlices);
    out += ",\"scanSessionActive\":" + String(scanSessionActive ? "true" : "false");
    out += ",\"scanMemoryDeferrals\":" + String(scanMemoryDeferrals);
    out += ",\"scanMemoryStops\":" + String(scanMemoryStops);
    out += ",\"scanOtaDeferrals\":" + String(scanOtaDeferrals);
    out += ",\"advertisements\":" + String(localAdvertisements);
    out += ",\"decodedFrames\":" + String(localDecodedFrames);
    out += ",\"rejectedNamedFrames\":" + String(localRejectedFrames);
    out += ",\"candidateFrames\":" + String(localCandidateFrames);
    out += ",\"candidateAddress\":\"" + jsonEscape(localCandidateAddress) + "\"";
    out += ",\"candidateName\":\"" + jsonEscape(localCandidateName) + "\"";
    out += ",\"candidateAdvertisesFff0\":" + String(localCandidateAdvertisesFff0 ? "true" : "false");
    out += ",\"candidateManufacturerLength\":" + String(localCandidateManufacturerLength);
    out += ",\"candidateManufacturerHex\":\"" + jsonEscape(localCandidateManufacturerHex) + "\"";
    const bool protocolConnected = client && client->isConnected() &&
        connectedProtocol != MonitorProtocol::None;
    out += ",\"connected\":" + String(protocolConnected ? "true" : "false");
    out += ",\"subscribed\":" + String(localSubscribed ? "true" : "false");
    out += ",\"connectionAttempts\":" + String(localConnectionAttempts);
    out += ",\"connectionFailures\":" + String(localConnectionFailures);
    out += ",\"disconnectAttempts\":" + String(disconnectAttempts);
    out += ",\"bleStackRecoveries\":" + String(bleStackRecoveries);
    out += ",\"notifications\":" + String(localNotifications);
    out += ",\"connectionMessage\":\"" + jsonEscape(localConnectionMessage) + "\"";
    out += ",\"protocol\":\"";
    out += connectedProtocol == MonitorProtocol::Bm6 ? "bm6" :
        connectedProtocol == MonitorProtocol::Bm2 ? "bm2" : "none";
    out += "\"";
    out += ",\"autoDiagnostic\":{";
    out += "\"phase\":\"" + String(autoPhaseName(autoPhase)) + "\"";
    out += ",\"protocol\":\"";
    out += autoProtocol == MonitorProtocol::Bm6 ? "bm6" :
        autoProtocol == MonitorProtocol::Bm2 ? "bm2" : "none";
    out += "\"";
    out += ",\"attempts\":" + String(autoConnectionAttempts);
    out += ",\"maximumAttempts\":" + String(kAutoMaximumConnectionAttempts);
    out += ",\"captureTimeoutSeconds\":" + String(kAutoCaptureTimeoutMs / 1000);
    out += ",\"refreshIntervalSeconds\":" + String(kAutoRefreshIntervalMs / 1000);
    out += ",\"completedAgeMs\":" + String(autoCompletedMs ? millis() - autoCompletedMs : 0);
    out += ",\"exclusiveConnectionRequired\":true";
    out += ",\"message\":\"" + jsonEscape(autoMessage) + "\"}";
    const auto &binding = c6ConfigLocalPeripheral(C6LocalPeripheralSlot::BoardBattery);
    out += ",\"binding\":{";
    out += "\"assigned\":" + String(binding.address.isEmpty() ? "false" : "true");
    out += ",\"address\":\"" + jsonEscape(binding.address.c_str()) + "\"";
    out += ",\"protocol\":\"" + jsonEscape(binding.protocol.c_str()) + "\"}";
    out += ",\"pairing\":" + c6Bm2PairingJson();
    out += ",\"bm2CandidateAddress\":\"" + jsonEscape(bm2CandidateAddress) + "\"";
    out += ",\"bm6CandidateAddress\":\"" + jsonEscape(bm6CandidateAddress) + "\"";
    out += ",\"history\":{";
    out += "\"complete\":" + String(historyComplete ? "true" : "false");
    out += ",\"receiving\":" + String(historyReceiving ? "true" : "false");
    out += ",\"expectedSamples\":" + String(historyExpectedSamples);
    out += ",\"requestedSamples\":" + String(historyRequestedSamples);
    out += ",\"windowTruncated\":" + String(historyExpectedSamples > historyRequestedSamples ? "true" : "false");
    out += ",\"sampleOrder\":\"oldest_to_newest\"";
    out += ",\"samples\":" + String(historySamples);
    out += ",\"cadenceMinutes\":" + String(historyCadenceMinutes);
    out += ",\"spanMinutes\":" + String(historySamples * historyCadenceMinutes);
    out += ",\"latestVoltageV\":" + String(historyLatestVoltage, 2);
    out += ",\"minimumVoltageV\":" + String(historyMinimumVoltage, 2);
    out += ",\"maximumVoltageV\":" + String(historyMaximumVoltage, 2);
    out += ",\"minimumCrankVoltageV\":" + String(historyMinimumCrankVoltage, 2);
    out += ",\"minimumCrankVoltageValid\":" + String(historyMinimumCrankVoltage >= 6.0f ? "true" : "false");
    out += ",\"minutesBelow11_8V\":" + String(historyBelow118Samples * historyCadenceMinutes);
    out += ",\"minutesBelow12_0V\":" + String(historyBelow120Samples * historyCadenceMinutes);
    out += ",\"message\":\"" + jsonEscape(localHistoryMessage) + "\"}";
    out += ",\"detected\":" + String(localDecodedFrames ? "true" : "false");
    out += ",\"address\":\"" + jsonEscape(localAddress) + "\"";
    out += ",\"name\":\"" + jsonEscape(localName) + "\"";
    out += ",\"rssi\":" + String(localRssi);
    out += ",\"voltageV\":" + String(localVoltage, 2);
    out += ",\"chargePercent\":" + String(localCharge);
    out += ",\"temperatureValid\":" + String(lastTemperatureValid ? "true" : "false");
    out += ",\"temperatureC\":" + String(lastTemperatureC, 1);
    out += ",\"lastSeenAgeMs\":" + String(localLastSeenMs ? millis() - localLastSeenMs : 0) + "}";
    return out;
}

String c6Bm2PairingJson()
{
    PairingCandidate candidates[kMaximumPairingCandidates];
    size_t count;
    bool active;
    uint32_t started;
    portENTER_CRITICAL(&stateMux);
    count = pairingCandidateCount;
    memcpy(candidates, pairingCandidates, sizeof(candidates));
    active = pairingWindowActive;
    started = pairingWindowStartedMs;
    portEXIT_CRITICAL(&stateMux);
    String out = "{\"active\":" + String(active ? "true" : "false");
    const uint32_t elapsed = active ? millis() - started : 0;
    out += ",\"remainingSeconds\":" +
        String(active && elapsed < kPairingWindowMs ? (kPairingWindowMs - elapsed) / 1000U : 0);
    out += ",\"candidates\":[";
    for (size_t index = 0; index < count; ++index) {
        if (index) out += ',';
        out += "{\"address\":\"" + jsonEscape(candidates[index].address) + "\"";
        out += ",\"name\":\"" + jsonEscape(candidates[index].name) + "\"";
        out += ",\"protocol\":\"" + jsonEscape(candidates[index].protocol) + "\"";
        out += ",\"rssi\":" + String(candidates[index].rssi);
        out += ",\"ageMs\":" + String(millis() - candidates[index].lastSeenMs) + "}";
    }
    out += "]}";
    return out;
}

bool c6Bm2PairingStart()
{
    c6Bm2DiagDisconnect();
    c6Bm2DiagStopScan();
    portENTER_CRITICAL(&stateMux);
    pairingCandidateCount = 0;
    memset(pairingCandidates, 0, sizeof(pairingCandidates));
    bm2CandidateAddress[0] = '\0';
    bm6CandidateAddress[0] = '\0';
    pairingWindowActive = true;
    pairingWindowStartedMs = millis();
    portEXIT_CRITICAL(&stateMux);
    strlcpy(autoMessage, "local battery-monitor pairing scan active", sizeof(autoMessage));
    const bool started = c6Bm2DiagStartScan(kPairingWindowMs / 1000U);
    if (!started) pairingWindowActive = false;
    return started;
}

bool c6Bm2PairingBind(const String &addressValue, const String &protocolValue,
    String &error)
{
    String address = addressValue;
    String protocol = protocolValue;
    address.trim(); address.toLowerCase();
    protocol.trim(); protocol.toLowerCase();
    PairingCandidate selected{};
    bool found = false;
    portENTER_CRITICAL(&stateMux);
    if (pairingWindowActive) {
        for (size_t index = 0; index < pairingCandidateCount; ++index) {
            if (address.equalsIgnoreCase(pairingCandidates[index].address) &&
                protocol.equalsIgnoreCase(pairingCandidates[index].protocol)) {
                selected = pairingCandidates[index];
                found = true;
                break;
            }
        }
    }
    portEXIT_CRITICAL(&stateMux);
    if (!found) {
        error = "candidate was not observed in the active local pairing window";
        return false;
    }
    if (protocol != "bm2" && protocol != "bm6") {
        error = "unsupported battery-monitor protocol";
        return false;
    }
    if (!c6ConfigSetLocalPeripheral(C6LocalPeripheralSlot::BoardBattery,
                                    address, protocol)) {
        error = "invalid BLE identity";
        return false;
    }
    c6Bm2DiagStopScan();
    portENTER_CRITICAL(&stateMux);
    pairingWindowActive = false;
    strlcpy(lastCandidateAddress, selected.address, sizeof(lastCandidateAddress));
    strlcpy(lastCandidateName, selected.name, sizeof(lastCandidateName));
    lastCandidateAddressType = selected.addressType;
    strlcpy(bm2CandidateAddress, protocol == "bm2" ? selected.address : "",
            sizeof(bm2CandidateAddress));
    bm2CandidateAddressType = selected.addressType;
    strlcpy(bm6CandidateAddress, protocol == "bm6" ? selected.address : "",
            sizeof(bm6CandidateAddress));
    bm6CandidateAddressType = selected.addressType;
    autoPhase = AutoDiagnosticPhase::WaitingForScan;
    autoProtocol = MonitorProtocol::None;
    autoConnectionAttempts = 0;
    autoNextAttemptMs = millis();
    portEXIT_CRITICAL(&stateMux);
    strlcpy(autoMessage, "battery monitor assigned locally; validation pending",
            sizeof(autoMessage));
    return true;
}

void c6Bm2PairingUnbind()
{
    c6Bm2DiagDisconnect();
    c6Bm2DiagStopScan();
    c6ConfigClearLocalPeripheral(C6LocalPeripheralSlot::BoardBattery);
    portENTER_CRITICAL(&stateMux);
    pairingWindowActive = false;
    bm2CandidateAddress[0] = '\0';
    bm6CandidateAddress[0] = '\0';
    lastSeenMs = 0;
    historyComplete = false;
    historySamples = 0;
    lastLowAlarmSampleMs = 0;
    consecutiveLowAlarmCycles = 0;
    lowAlarmQualified = false;
    highAlarmQualified = false;
    autoPhase = AutoDiagnosticPhase::WaitingForScan;
    autoConnectionAttempts = 0;
    portEXIT_CRITICAL(&stateMux);
    strlcpy(autoMessage, "battery monitor unassigned; start local pairing",
            sizeof(autoMessage));
}

void c6Bm2DiagPrintStatus()
{
    Serial.println("BM2: " + c6Bm2DiagStatusJson());
}

C6BoardNetworkDisplaySnapshot c6Bm2DiagDisplaySnapshot()
{
    constexpr uint32_t kCurrentMs = 5U * 60U * 1000U;
    constexpr uint32_t kRetainedMs = 60U * 60U * 1000U;
    C6BoardNetworkDisplaySnapshot snapshot{};
    portENTER_CRITICAL(&stateMux);
    const uint32_t seenMs = lastSeenMs;
    const float voltage = lastVoltage;
    const float temperature = lastTemperatureC;
    const bool temperatureValid = lastTemperatureValid;
    const bool complete = historyComplete;
    const uint32_t samples = historySamples;
    const float minimum = historyMinimumVoltage;
    const float maximum = historyMaximumVoltage;
    snapshot.lowAlarmQualified = lowAlarmQualified;
    snapshot.highAlarmQualified = highAlarmQualified;
    const uint32_t ageMs = seenMs ? millis() - seenMs : UINT32_MAX;
    if (seenMs && ageMs <= kRetainedMs && voltage >= 6.0f && voltage <= 18.0f) {
        snapshot.voltageValid = true;
        snapshot.voltageStale = ageMs > kCurrentMs;
        snapshot.voltageCentiV = static_cast<uint16_t>(lroundf(voltage * 100.0f));
        snapshot.sourceAgeSeconds = static_cast<uint16_t>(min<uint32_t>(
            ageMs / 1000U, UINT16_MAX));
    }
    // Only the qualified BM6 D1 55 07 live decoder sets
    // lastTemperatureValid. BM2 and history frames therefore never leak a
    // guessed temperature into the productive data path.
    if (seenMs && ageMs <= kRetainedMs && temperatureValid &&
        temperature >= -60.0f && temperature <= 100.0f) {
        snapshot.temperatureValid = true;
        snapshot.temperatureStale = ageMs > kCurrentMs;
        snapshot.temperatureDeciC = static_cast<int16_t>(lroundf(temperature * 10.0f));
    }
    if (complete && samples && minimum >= 6.0f && maximum <= 18.0f) {
        snapshot.boundsValid = true;
        snapshot.minimumCentiV = static_cast<uint16_t>(lroundf(minimum * 100.0f));
        snapshot.maximumCentiV = static_cast<uint16_t>(lroundf(maximum * 100.0f));
        snapshot.historyCadenceMinutes = static_cast<uint8_t>(
            min<uint32_t>(historyCadenceMinutes, UINT8_MAX));
        snapshot.historyCount = static_cast<uint8_t>(min<uint32_t>(samples, 12U));
        const uint32_t first = samples > snapshot.historyCount ? samples - snapshot.historyCount : 0U;
        for (uint8_t index = 0; index < snapshot.historyCount; ++index) {
            const uint8_t *sample = &historyData[(first + index) * 4U];
            const float value = nibbleValue(sample, 0, 3) / 100.0f;
            if (value >= 6.0f && value <= 18.0f)
                snapshot.historyCentiV[index] = static_cast<uint16_t>(lroundf(value * 100.0f));
        }
        snapshot.historyValid = snapshot.historyCount > 1;
    }
    portEXIT_CRITICAL(&stateMux);
    return snapshot;
}

#else

void c6Bm2DiagSetup() {}
void c6Bm2DiagLoop() {}
bool c6Bm2DiagStartScan(uint32_t) { return false; }
void c6Bm2DiagStopScan() {}
bool c6Bm2DiagConnect() { return false; }
bool c6Bm6DiagConnect() { return false; }
void c6Bm2DiagDisconnect() {}
bool c6Bm2DiagRequestHistory() { return false; }
bool c6Bm6DiagRequestHistory() { return false; }
void c6Bm2DiagDumpHistory() {}
String c6Bm2DiagStatusJson() { return "{\"enabled\":false}"; }
String c6Bm2PairingJson() { return "{\"active\":false,\"remainingSeconds\":0,\"candidates\":[]}"; }
bool c6Bm2PairingStart() { return false; }
bool c6Bm2PairingBind(const String &, const String &, String &error) { error = "feature unavailable"; return false; }
void c6Bm2PairingUnbind() {}
void c6Bm2DiagPrintStatus() { Serial.println("BM2 diagnostic is not included in this firmware build"); }
C6BoardNetworkDisplaySnapshot c6Bm2DiagDisplaySnapshot() { return {}; }

#endif
