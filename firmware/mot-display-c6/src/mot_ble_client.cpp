#include "mot_ble_client.h"
#ifdef MOT_DISPLAY_SD_EXPORT
#ifdef MOT_DISPLAY_S3_185C
#include <SD_MMC.h>
#else
#include <SD.h>
#include <SPI.h>
#endif
#include <atomic>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#endif

#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <BLEDevice.h>
#include <BLERemoteCharacteristic.h>
#include <BLERemoteService.h>
#include <BLEScan.h>
#include <BLESecurity.h>
#include <Preferences.h>
#include <Update.h>
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
#include <HTTPClient.h>
#include <WiFi.h>
#endif
#include <cstring>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>

#if defined(CONFIG_NIMBLE_ENABLED)
#include "host/ble_store.h"
#include "host/ble_hs.h"
#elif defined(CONFIG_BLUEDROID_ENABLED)
#include <esp_gattc_api.h>
#endif

namespace {
constexpr uint32_t kScanRetryMs = 5000;
constexpr uint32_t kPacketStaleMs = 2500;
constexpr uint32_t kScanDurationSeconds = 3;
constexpr uint32_t kEspImageSha256Bytes = 32;
#ifdef MOT_DISPLAY_FIRMWARE_VERSION
static_assert(sizeof(MOT_DISPLAY_FIRMWARE_VERSION) <=
                  MotDisplayBle::kOtaVersionBytes,
              "Display firmware version exceeds BLE OTA contract");
#endif
#ifndef MOT_DISPLAY_INITIAL_PAIRING_MS
#define MOT_DISPLAY_INITIAL_PAIRING_MS 120000
#endif
constexpr uint32_t kInitialPairingWindowMs = MOT_DISPLAY_INITIAL_PAIRING_MS;
constexpr char kPreferencesNamespace[] = "mot-display";
constexpr char kPeerAddressKey[] = "peer";
constexpr char kRemoteOtaSigningKeyId[] = "mot-remote-ota-p256-v1";
#ifndef MOT_REMOTE_OTA_DISPLAY_BOARD
#define MOT_REMOTE_OTA_DISPLAY_BOARD "waveshare-esp32-s3-touch-lcd-185c"
#endif
#ifndef MOT_REMOTE_OTA_DISPLAY_CHIP
#define MOT_REMOTE_OTA_DISPLAY_CHIP "ESP32-S3"
#endif
#ifndef MOT_REMOTE_OTA_DISPLAY_PARTITION
#define MOT_REMOTE_OTA_DISPLAY_PARTITION "esp32-s3-default-16mb-v1"
#endif
#ifndef MOT_REMOTE_OTA_DISPLAY_FLASH_SIZE
#define MOT_REMOTE_OTA_DISPLAY_FLASH_SIZE 16777216U
#endif
constexpr char kRemoteOtaDisplayBoard[] = MOT_REMOTE_OTA_DISPLAY_BOARD;
constexpr char kRemoteOtaDisplayChip[] = MOT_REMOTE_OTA_DISPLAY_CHIP;
constexpr char kRemoteOtaDisplayPartition[] = MOT_REMOTE_OTA_DISPLAY_PARTITION;
constexpr uint32_t kRemoteOtaDisplayFlashSize = MOT_REMOTE_OTA_DISPLAY_FLASH_SIZE;
constexpr char kRemoteOtaSigningPublicKey[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEMWhKe/WQGZbVfkFfB7/r+uvUdkzt\n"
    "7Ch0mNkhn7z+XRirArpnfKfS3dmPv1WBHTvRVBWfFH+G8s7aFFbu9pYw3w==\n"
    "-----END PUBLIC KEY-----\n";

BLEAdvertisedDevice *candidate = nullptr;
BLEClient *client = nullptr;
BLERemoteCharacteristic *telemetryCharacteristic = nullptr;
BLERemoteCharacteristic *statusCharacteristic = nullptr;
BLERemoteCharacteristic *extendedTelemetryCharacteristic = nullptr;
BLERemoteCharacteristic *drivingStatusCharacteristic = nullptr;
BLERemoteCharacteristic *presentationConfigCharacteristic = nullptr;
BLERemoteCharacteristic *chargeSummaryCharacteristic = nullptr;
BLERemoteCharacteristic *journeyAltitudeCharacteristic = nullptr;
BLERemoteCharacteristic *locationCharacteristic = nullptr;
BLERemoteCharacteristic *vehicleBoardNetworkCharacteristic = nullptr;
BLERemoteCharacteristic *vehicleBoardTemperatureCharacteristic = nullptr;
BLERemoteCharacteristic *vehicleIna226VoltageCharacteristic = nullptr;
uint16_t vehicleIna226Mv = 0;
uint16_t vehicleIna226StartMv = 0;
uint16_t lastVehicleIna226StartMv = 0;
bool vehicleIna226StartLow = false;
uint32_t vehicleIna226At = 0;
BLERemoteCharacteristic *softwareVersionsCharacteristic = nullptr;
BLERemoteCharacteristic *rangeEstimateCharacteristic = nullptr;
BLERemoteCharacteristic *otaManifestCharacteristic = nullptr;
BLERemoteCharacteristic *otaControlCharacteristic = nullptr;
BLERemoteCharacteristic *otaDataCharacteristic = nullptr;
BLERemoteCharacteristic *otaDataV2Characteristic = nullptr;
BLERemoteCharacteristic *otaSignedManifestV2Characteristic = nullptr;
BLERemoteCharacteristic *otaPrivateWifiCharacteristic = nullptr;
BLERemoteCharacteristic *displayIdentityCharacteristic = nullptr;
#ifdef MOT_DISPLAY_SD_EXPORT
std::atomic<BLERemoteCharacteristic *> sdExportPeer{nullptr};
std::atomic<BLERemoteCharacteristic *> sdExportFastPeer{nullptr};
std::atomic<BLERemoteCharacteristic *> sdExportRequestPeer{nullptr};
std::atomic<BLERemoteCharacteristic *> sdFileRequestPeer{nullptr};
std::atomic<BLERemoteCharacteristic *> sdFileReplyPeer{nullptr};
std::atomic<bool> sdFilePending{false};
std::atomic<uint32_t> sdFileLastSeenMs{0};
std::atomic<MotSdExportState> sdExportState{MotSdExportState::Idle};
std::atomic<bool> autoSdExport{false};
std::atomic<uint32_t> sdFaultAt{0};
std::atomic<uint32_t> sdProgressAt{0}, sdStartedAt{0};
std::atomic<bool> sdCanceled{false}, sdCleaningUp{false};
// The SDMMC driver can DMA from this internal buffer even though its worker
// stack is allocated in PSRAM.
DRAM_ATTR alignas(4) uint8_t sdIoBuffer[512];
mbedtls_sha256_context sdReceivedHash;
bool sdHashActive = false;
constexpr uint32_t kSdIdleTimeoutMs = 15000;
#ifdef MOT_DISPLAY_S3_185C
auto &sdCard = SD_MMC;
#else
auto &sdCard = SD;
SPIClass sdExportBus(HSPI);
#endif

void unmountEventSd(bool mounted)
{
    if (mounted) sdCard.end();
#ifndef MOT_DISPLAY_S3_185C
    sdExportBus.end();
#endif
}
bool sdMounted = false;
int sdOutput = -1;
std::atomic<const char *> sdFailureReason{"none"};
std::atomic<int> sdIoError{0};
std::atomic<uint32_t> sdReadBackBytes{0};
constexpr char kEventSdMount[] = "/sd-event";

void sdFailure(const char *reason, int error = 0)
{
    sdIoError.store(error);
    sdFailureReason.store(reason);
}
char sdPartPath[64]{}, sdFinalPath[64]{};
uint8_t sdExpectedHash[32]{};
uint32_t sdId = 0, sdPosition = 0, sdTotal = 0, sdRequestAt = 0;
bool sdWaiting = false;

#ifdef CONFIG_NIMBLE_ENABLED
StaticSemaphore_t sdFastReadSemaphoreStorage;
SemaphoreHandle_t sdFastReadSemaphore = nullptr;
portMUX_TYPE sdFastReadMux = portMUX_INITIALIZER_UNLOCKED;
uint32_t sdFastReadToken = 0;
MotDisplayBle::FastEventExportPage sdFastReadResult{};
bool sdFastReadValid = false;
ble_gap_conn_desc sdDefaultConnection{};
BLEClient *sdTunedClient = nullptr;

int receiveSdPage(uint16_t, const ble_gatt_error *error, ble_gatt_attr *attr, void *arg)
{
    const auto token = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(arg));
    portENTER_CRITICAL(&sdFastReadMux);
    const bool current = token == sdFastReadToken;
    if (current) {
        sdFastReadValid = error->status == 0 && attr && attr->om &&
            OS_MBUF_PKTLEN(attr->om) == sizeof(sdFastReadResult) &&
            os_mbuf_copydata(attr->om, 0, sizeof(sdFastReadResult), &sdFastReadResult) == 0;
    }
    portEXIT_CRITICAL(&sdFastReadMux);
    if (current) xSemaphoreGive(sdFastReadSemaphore);
    return 0;
}

bool readFastSdPage(BLERemoteCharacteristic *peer, MotDisplayBle::FastEventExportPage &page)
{
    if (!sdFastReadSemaphore) sdFastReadSemaphore = xSemaphoreCreateBinaryStatic(&sdFastReadSemaphoreStorage);
    xSemaphoreTake(sdFastReadSemaphore, 0);
    portENTER_CRITICAL(&sdFastReadMux);
    const auto token = ++sdFastReadToken;
    sdFastReadValid = false;
    portEXIT_CRITICAL(&sdFastReadMux);
    auto *bleClient = peer->getRemoteService()->getClient();
    // The Arduino NimBLE wrapper assumes a single mbuf when copying a GATT
    // read. A single ATT reply may still span multiple NimBLE buffers.
    if (ble_gattc_read(bleClient->getConnId(), peer->getHandle(), receiveSdPage,
                      reinterpret_cast<void *>(static_cast<uintptr_t>(token))) != 0) return false;
    const bool completed = xSemaphoreTake(sdFastReadSemaphore, pdMS_TO_TICKS(1800)) == pdTRUE;
    portENTER_CRITICAL(&sdFastReadMux);
    const bool valid = completed && sdFastReadValid;
    if (valid) page = sdFastReadResult;
    ++sdFastReadToken;
    portEXIT_CRITICAL(&sdFastReadMux);
    return valid;
}
#else
bool readFastSdPage(BLERemoteCharacteristic *peer, MotDisplayBle::FastEventExportPage &page)
{
    const auto value = peer->readValue();
    if (value.length() != sizeof(page)) return false;
    memcpy(&page, value.c_str(), sizeof(page));
    return true;
}
#endif

void finishSdExport(MotSdExportState result)
{
    sdCleaningUp.store(true);
    sdExportState.store(result);
#ifdef CONFIG_NIMBLE_ENABLED
    if (sdTunedClient && sdTunedClient->isConnected()) {
        sdTunedClient->updateConnParams(sdDefaultConnection.conn_itvl, sdDefaultConnection.conn_itvl,
            sdDefaultConnection.conn_latency, sdDefaultConnection.supervision_timeout);
    }
    sdTunedClient = nullptr;
#endif
    if (result == MotSdExportState::Saved) sdFaultAt.store(0);
    else {
        sdFaultAt.store(millis());
        Serial.printf("SD export: stopped state=%u offset=%lu reason=%s errno=%d fileBytes=%lu\n",
            static_cast<unsigned>(result), static_cast<unsigned long>(sdPosition),
            sdFailureReason.load(), sdIoError.load(), static_cast<unsigned long>(sdReadBackBytes.load()));
    }
    if (sdHashActive) {
        mbedtls_sha256_free(&sdReceivedHash);
        sdHashActive = false;
    }
    if (sdOutput >= 0) {
        close(sdOutput);
        sdOutput = -1;
    }
    if (sdMounted) {
        if (result != MotSdExportState::Saved && sdPartPath[0]) sdCard.remove(sdPartPath);
    }
    unmountEventSd(sdMounted);
    sdMounted = false;
    sdPartPath[0] = '\0';
    sdId = sdPosition = sdTotal = 0;
    sdWaiting = false;
    sdCanceled.store(false);
    sdCleaningUp.store(false);
}

bool verifySdExport()
{
    char path[80];
    snprintf(path, sizeof(path), "%s%s", kEventSdMount, sdPartPath);
    const int file = open(path, O_RDONLY);
    if (file < 0) { sdFailure("open read-back", errno); return false; }
    struct stat statBuffer{};
    if (fstat(file, &statBuffer) != 0) {
        sdFailure("stat read-back", errno);
        close(file);
        return false;
    }
    sdReadBackBytes.store(statBuffer.st_size);
    if (statBuffer.st_size != sdTotal) {
        sdFailure("file size");
        close(file);
        return false;
    }
    mbedtls_sha256_context hash;
    mbedtls_sha256_init(&hash);
    bool ok = mbedtls_sha256_starts(&hash, 0) == 0;
    uint8_t digest[32]{};
    size_t read = 0;
    while (ok && read < sdTotal) {
        const auto count = ::read(file, sdIoBuffer, min<size_t>(sizeof(sdIoBuffer), sdTotal - read));
        if (count <= 0) {
            sdFailure("read back", count < 0 ? errno : 0);
            ok = false;
        } else {
            ok = mbedtls_sha256_update(&hash, sdIoBuffer, count) == 0;
            read += count;
        }
    }
    ok = ok && read == sdTotal && mbedtls_sha256_finish(&hash, digest) == 0;
    mbedtls_sha256_free(&hash);
    close(file);
    if (ok && memcmp(digest, sdExpectedHash, sizeof(digest)) == 0) return true;
    if (strcmp(sdFailureReason.load(), "none") == 0) sdFailure("card SHA-256");
    return false;
}

bool sdSpace(uint64_t &total, uint64_t &free)
{
    total = sdCard.totalBytes();
    const uint64_t used = sdCard.usedBytes();
    if (!total || used > total) return false;
    free = total - used;
    return true;
}

bool removeOldestSdEvent()
{
    auto root = sdCard.open("/");
    if (!root || !root.isDirectory()) return false;
    String oldest;
    time_t oldestWrite = 0;
    for (auto file = root.openNextFile(); file; file = root.openNextFile()) {
        const char *name = file.name();
        if (!file.isDirectory() && name && MotDisplayBle::isSdEventFileName(name, strlen(name))) {
            const auto written = file.getLastWrite();
            // Compare embedded UTC timestamps when both files have one.
            const bool bothStamped = oldest.length() && oldest[4] != 'U' && name[4] != 'U';
            if (!oldest.length() || (bothStamped ? oldest.compareTo(name) > 0 :
                (written && oldestWrite && written < oldestWrite))) {
                oldest = name;
                oldestWrite = written;
            }
        }
        file.close();
    }
    root.close();
    if (!oldest.length() || !sdCard.remove(("/" + oldest).c_str())) return false;
    Serial.printf("SD export: rotated %s\n", oldest.c_str());
    return true;
}

MotSdExportState startSdFile(const MotDisplayBle::FastEventExportPage &page)
{
    char stamp[32];
    struct tm parts{};
    const auto utc = static_cast<time_t>(page.markUtc);
    if (utc >= 1700000000 && gmtime_r(&utc, &parts))
        strftime(stamp, sizeof(stamp), "%Y%m%dT%H%M%SZ", &parts);
    else
        snprintf(stamp, sizeof(stamp), "UNSYNCED-%010lu", static_cast<unsigned long>(millis()));
    const auto interval = MotDisplayBle::recorderIntervalMs(page.reserved);
    if (interval)
        snprintf(sdFinalPath, sizeof(sdFinalPath), "/MOT-%s-%08lx-%ums.csv", stamp,
            static_cast<unsigned long>(sdId), unsigned(interval));
    else
        snprintf(sdFinalPath, sizeof(sdFinalPath), "/MOT-%s-%08lx.csv", stamp,
            static_cast<unsigned long>(sdId));
    if (sdCard.exists(sdFinalPath)) return MotSdExportState::Failed;
    uint64_t total = 0, free = 0;
    if (!sdSpace(total, free)) return MotSdExportState::Failed;
    Serial.printf("SD export: free=%llu bytes, CSV=%lu bytes\n",
        static_cast<unsigned long long>(free), static_cast<unsigned long>(page.total));
    while (free < page.total) {
        if (!removeOldestSdEvent()) return MotSdExportState::Full;
        const uint64_t before = free;
        if (!sdSpace(total, free)) return MotSdExportState::Failed;
        if (free <= before) return MotSdExportState::Full;
    }
    const int len = snprintf(sdPartPath, sizeof(sdPartPath), "%s.part", sdFinalPath);
    if (len <= 0 || size_t(len) >= sizeof(sdPartPath) || sdCard.exists(sdPartPath)) {
        sdPartPath[0] = '\0';
        return MotSdExportState::Failed;
    }
    char path[80];
    snprintf(path, sizeof(path), "%s%s", kEventSdMount, sdPartPath);
    sdOutput = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (sdOutput < 0) sdFailure("open partial file", errno);
    return sdOutput >= 0 ? MotSdExportState::Writing : MotSdExportState::Failed;
}

bool mountEventSd()
{
#ifdef MOT_DISPLAY_S3_185C
    return sdCard.setPins(14, 17, 16) && sdCard.begin(kEventSdMount, true, false, 4000, 2);
#else
    constexpr uint32_t frequencies[] = {1000000, 400000};
    for (const uint32_t frequency : frequencies) {
        sdCard.end();
        sdExportBus.end();
        delay(20);
        const bool busReady = sdExportBus.begin(40, 41, 39, 38);
        const bool mounted = busReady &&
            sdCard.begin(38, sdExportBus, frequency, kEventSdMount, 2, false);
        Serial.printf("Recorder SD: SPI=%lu Hz bus=%s mount=%s\n",
            static_cast<unsigned long>(frequency), busReady ? "ready" : "failed",
            mounted ? "ready" : "failed");
        if (mounted) return true;
        sdCard.end();
        sdExportBus.end();
        delay(80);
    }
    return false;
#endif
}

uint8_t listSdEvent(const MotDisplayBle::SdFileRequest &request, MotDisplayBle::SdFileReply &reply)
{
    auto root = sdCard.open("/");
    if (!root || !root.isDirectory()) return MotDisplayBle::kSdIoError;
    uint32_t index = 0;
    for (auto file = root.openNextFile(); file; file = root.openNextFile()) {
        const char *name = file.name();
        const size_t length = name ? strlen(name) : 0;
        if (!file.isDirectory() && file.size() && file.size() <= MotDisplayBle::kEventExportMaxSize &&
            MotDisplayBle::isSdEventFileName(name, length) && index++ == request.position) {
            memcpy(reply.data, name, length);
            reply.count = length;
            reply.total = file.size();
            return MotDisplayBle::kSdOk;
        }
        file.close();
    }
    return MotDisplayBle::kSdEnd;
}

uint8_t accessSdEvent(const MotDisplayBle::SdFileRequest &request, MotDisplayBle::SdFileReply &reply)
{
    using namespace MotDisplayBle;
    if (request.operation == kSdList) return listSdEvent(request, reply);
    if (request.operation == kSdSpace) {
        uint64_t values[2]{};
        if (!sdSpace(values[0], values[1])) return kSdIoError;
        memcpy(reply.data, values, sizeof(values));
        reply.count = sizeof(values);
        return kSdOk;
    }
    const size_t length = strnlen(request.name, sizeof(request.name));
    if (length >= sizeof(request.name) || !isSdEventFileName(request.name, length)) return kSdMissing;
    char path[kSdFileNameSize + 1];
    snprintf(path, sizeof(path), "/%s", request.name);
    auto file = sdCard.open(path, FILE_READ);
    if (!file || file.isDirectory()) return kSdMissing;
    if (request.operation == kSdDelete) {
        file.close();
        return sdCard.remove(path) ? kSdOk : kSdIoError;
    }
    if (request.operation != kSdRead || !file.size() || file.size() > kEventExportMaxSize ||
        request.position >= file.size() || !file.seek(request.position)) return kSdIoError;
    reply.total = file.size();
    const size_t count = std::min<size_t>(sizeof(reply.data), reply.total - request.position);
    if (file.read(reply.data, count) != count) return kSdIoError;
    reply.count = count;
    return kSdOk;
}

void pollSdFiles()
{
    auto *requestPeer = sdFileRequestPeer.load();
    auto *replyPeer = sdFileReplyPeer.load();
    if (!requestPeer || !replyPeer) return;
    if (!sdFilePending.exchange(false)) return;
    static uint32_t lastId = 0;
    const auto bytes = requestPeer->readValue();
    MotDisplayBle::SdFileRequest request{};
    if (bytes.length() != sizeof(request)) return;
    memcpy(&request, bytes.c_str(), sizeof(request));
    if (!request.id || request.id == lastId) return;
    lastId = request.id;
    MotDisplayBle::SdFileReply reply{};
    reply.id = request.id;
    if (sdExportState.load() == MotSdExportState::Writing) {
        reply.status = MotDisplayBle::kSdBusy;
    } else {
        const bool mounted = mountEventSd();
        reply.status = mounted ? accessSdEvent(request, reply) : static_cast<uint8_t>(MotDisplayBle::kSdNoCard);
        unmountEventSd(mounted);
    }
    replyPeer->writeValue(reinterpret_cast<uint8_t *>(&reply),
                          offsetof(MotDisplayBle::SdFileReply, data) + reply.count, true);
}

void pollSdExport()
{
    if (sdExportState.load() != MotSdExportState::Writing) return;
    if (sdCanceled.load()) { finishSdExport(MotSdExportState::Failed); return; }
    auto *writer = sdExportRequestPeer.load();
    auto *peer = writer ? sdExportFastPeer.load() : nullptr;
    const bool fast = peer != nullptr;
    if (!peer) peer = sdExportPeer.load();
    if (!writer) writer = peer;
    if (!peer || !writer) { finishSdExport(MotSdExportState::Failed); return; }
    const auto now = millis();
    if (!sdMounted) {
        if (!mountEventSd()) {
            finishSdExport(MotSdExportState::NoCard);
            return;
        }
        sdMounted = true;
#ifdef CONFIG_NIMBLE_ENABLED
        if (fast) {
            auto *bleClient = peer->getRemoteService()->getClient();
            if (!ble_gap_conn_find(bleClient->getConnId(), &sdDefaultConnection) &&
                sdDefaultConnection.conn_itvl > 16 && bleClient->updateConnParams(12, 16, 0, 400))
                sdTunedClient = bleClient;
        }
#endif
        do { sdId = esp_random(); } while (!sdId);
        sdProgressAt = millis();
    }
    const auto idleFor = static_cast<int32_t>(now - sdProgressAt.load());
    if (idleFor >= static_cast<int32_t>(kSdIdleTimeoutMs)) {
        sdFailure("BLE page timeout");
        finishSdExport(MotSdExportState::Failed);
        return;
    }
    if (!sdWaiting) {
        MotDisplayBle::FastEventExportRequest request{sdId, sdPosition};
        const size_t requestSize = fast ? sizeof(request) : sizeof(MotDisplayBle::EventExportRequest);
        if (!writer->writeValue(reinterpret_cast<uint8_t *>(&request), requestSize, true))
            Serial.println("SD export: BLE page request failed");
        sdRequestAt = millis();
        sdWaiting = true;
        return;
    }
    MotDisplayBle::FastEventExportPage page{};
    bool received = false;
    if (fast) {
        received = readFastSdPage(peer, page);
    } else {
        const auto value = peer->readValue();
        MotDisplayBle::EventExportPage legacy{};
        if (value.length() == sizeof(legacy)) {
            memcpy(&legacy, value.c_str(), sizeof(legacy));
            page.id = legacy.id;
            page.offset = legacy.offset;
            page.total = legacy.total;
            page.markUtc = legacy.markUtc;
            page.reserved = legacy.reserved[0];
            page.count = legacy.count;
            page.valid = legacy.valid;
            memcpy(page.hash, legacy.hash, sizeof(page.hash));
            memcpy(page.data, legacy.data, sizeof(legacy.data));
            received = true;
        }
    }
    if (sdCanceled.load()) { finishSdExport(MotSdExportState::Failed); return; }
    if (fast && received &&
        page.crc16 != MotDisplayBle::crc16Ccitt(reinterpret_cast<const uint8_t *>(&page),
            offsetof(MotDisplayBle::FastEventExportPage, crc16))) {
        Serial.printf("SD export: BLE page CRC mismatch at %lu\n", static_cast<unsigned long>(sdPosition));
        sdWaiting = false;
        return;
    }
    if (!received || page.id != sdId || page.offset != sdPosition) {
        // Always attempt the read before retransmitting. Other BLE polls may
        // consume the retry interval between sending a request and reading it.
        if (millis() - sdRequestAt >= 750U) sdWaiting = false;
        return;
    }
    if (!page.valid || !page.total || page.total > MotDisplayBle::kEventExportMaxSize ||
        page.offset >= page.total || page.count != min<uint32_t>(
            fast ? MotDisplayBle::kFastEventExportPageSize : MotDisplayBle::kEventExportPageSize,
            page.total - page.offset)) {
        finishSdExport(sdPosition ? MotSdExportState::Failed : MotSdExportState::NoArchive);
        return;
    }
    if (!sdTotal) {
        sdTotal = page.total;
        Serial.printf("SD export: %lu bytes via %u-byte BLE pages\n",
            static_cast<unsigned long>(sdTotal), static_cast<unsigned>(
                fast ? MotDisplayBle::kFastEventExportPageSize : MotDisplayBle::kEventExportPageSize));
        memcpy(sdExpectedHash, page.hash, sizeof(sdExpectedHash));
        mbedtls_sha256_init(&sdReceivedHash);
        sdHashActive = true;
        if (mbedtls_sha256_starts(&sdReceivedHash, 0)) {
            finishSdExport(MotSdExportState::Failed);
            return;
        }
        const auto opened = startSdFile(page);
        if (opened != MotSdExportState::Writing) { finishSdExport(opened); return; }
        if (sdCanceled.load()) { finishSdExport(MotSdExportState::Failed); return; }
    }
    if (sdTotal != page.total || memcmp(sdExpectedHash, page.hash, sizeof(sdExpectedHash))) {
        Serial.println("SD export: adapter archive changed");
        finishSdExport(MotSdExportState::Failed);
        return;
    }
    memcpy(sdIoBuffer, page.data, page.count);
    if (mbedtls_sha256_update(&sdReceivedHash, sdIoBuffer, page.count) ||
        write(sdOutput, sdIoBuffer, page.count) != page.count) {
        sdFailure("write or hash page", errno);
        uint64_t total = 0, free = 0;
        finishSdExport(sdSpace(total, free) && free < page.count
            ? MotSdExportState::Full : MotSdExportState::Failed);
        return;
    }
    sdPosition += page.count;
    sdProgressAt = millis();
    sdWaiting = false;
    if (sdPosition == sdTotal) {
        uint8_t received[32]{};
        if (mbedtls_sha256_finish(&sdReceivedHash, received) ||
            memcmp(received, sdExpectedHash, sizeof(received))) {
            Serial.printf("SD export: SHA-256 received %02x%02x%02x%02x expected %02x%02x%02x%02x\n",
                received[0], received[1], received[2], received[3],
                sdExpectedHash[0], sdExpectedHash[1], sdExpectedHash[2], sdExpectedHash[3]);
            sdFailure("BLE SHA-256");
            finishSdExport(MotSdExportState::Failed);
            return;
        }
        const int flushError = fsync(sdOutput) != 0 ? errno : 0;
        const int closeError = close(sdOutput) != 0 ? errno : 0;
        sdOutput = -1;
        if (flushError || closeError) {
            sdFailure(flushError ? "flush" : "close", flushError ? flushError : closeError);
            finishSdExport(MotSdExportState::Failed);
            return;
        }
        const bool digestOk = verifySdExport();
        const bool verified = digestOk && !sdCanceled.load() && !sdCard.exists(sdFinalPath) && sdCard.rename(sdPartPath, sdFinalPath);
        if (digestOk && !verified) sdFailure("rename", errno);
        if (verified) Serial.printf("SD export: saved %s bytes=%lu durationMs=%lu\n",
            sdFinalPath, static_cast<unsigned long>(sdTotal),
            static_cast<unsigned long>(millis() - sdStartedAt.load()));
        finishSdExport(verified ? MotSdExportState::Saved : MotSdExportState::Failed);
    }
}
#endif
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
BLERemoteCharacteristic *eventMarkCharacteristic = nullptr;
BLERemoteCharacteristic *eventMarkCommandCharacteristic = nullptr;
BLERemoteCharacteristic *recorderIntervalPeer = nullptr;
std::atomic<uint16_t> recorderInterval{0};
std::atomic<uint16_t> requestedInterval{0};
constexpr uint16_t kEnableAfterInterval = 0x8000;
std::atomic<uint32_t> intervalEnableAck{0};
portMUX_TYPE eventMarkMux = portMUX_INITIALIZER_UNLOCKED;
MotEventMarkState eventMarkState = MotEventMarkState::Idle;
uint32_t eventMarkId = 0, eventMarkSentId = 0, eventMarkStartedMs = 0;
uint32_t eventMarkLastPollMs = 0, eventMarkLastSendMs = 0;
uint8_t eventMarkCommand = MotDisplayBle::kEventMarkRequest;
bool recorderEnabled = false;
uint32_t recorderPhaseSeenMs = 0;
MotDisplayBle::EventRecorderPhase recorderPhase = MotDisplayBle::kRecorderIdle;
#endif
bool remoteSignedManifestRequired = false;
volatile bool connected = false;
volatile bool connectPending = false;
volatile bool connectWorkerRunning = false;
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
volatile bool pollWorkerRunning = false;
volatile bool pollIoActive = false;
#endif
volatile bool scanRunning = false;
volatile bool forgetPairingPending = false;
volatile bool securityResetPending = false;
volatile bool peerAddressPersistPending = false;
bool pairingMode = false;
bool securityRecoveryAttempted = false;
uint32_t pairingDeadlineMs = 0;
String boundPeerAddress;
Preferences preferences;
uint32_t lastScanMs = 0;
uint32_t lastExtendedPollMs = 0;
uint32_t lastOptionalPollMs = 0;
uint32_t lastBasePollMs = 0;
uint32_t lastDrivingPollMs = 0;
constexpr uint32_t kDrivingPollIntervalMs = 250;
constexpr uint32_t kDrivingNotificationFallbackMs = 750;
uint32_t lastDrivingNotificationMs = 0;
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
constexpr uint32_t kSensorPollIntervalMs = 15000;
constexpr uint32_t kSensorRecordFreshMs = 25000;
uint32_t lastBoardNetworkPollMs = 0;
uint32_t lastBoardTemperaturePollMs = 0;
constexpr uint8_t kAllVehicleVersionFlags = MotDisplayBle::kVcuSoftwareVersionValid |
    MotDisplayBle::kIpcSoftwareVersionValid | MotDisplayBle::kBduSoftwareVersionValid;
#endif
uint32_t lastStatusPollMs = 0;
uint32_t lastManifestPollMs = 0;
uint8_t optionalPollIndex = 0;
constexpr uint32_t kOptionalPollIntervalMs = 450;
constexpr uint8_t kOptionalPollSlots = 9;
// A complete polling round plus headroom for other reads on the same link.
constexpr uint32_t kOptionalRecordFreshMs =
    kOptionalPollIntervalMs * kOptionalPollSlots + 2400;
MotDisplayBle::TelemetryV1 latestPacket{};
uint32_t latestPacketMs = 0;
MotDisplayBle::StatusV1 latestStatus{};
uint32_t latestStatusMs = 0;
MotDisplayBle::ExtendedTelemetryV1 latestExtended{};
uint32_t latestExtendedMs = 0;
MotDisplayBle::DrivingStatusV1 latestDriving{};
uint32_t latestDrivingMs = 0;
MotDisplayBle::PresentationConfigV1 latestPresentationConfig{};
uint32_t latestPresentationConfigMs = 0;
MotDisplayBle::ChargeSummaryV1 latestChargeSummary{};
uint32_t latestChargeSummaryMs = 0;
MotDisplayBle::JourneyAltitudeV1 latestJourneyAltitude{};
uint32_t latestJourneyAltitudeMs = 0;
MotDisplayBle::LocationV1 latestLocation{};
uint32_t latestLocationMs = 0;
MotDisplayBle::VehicleBoardNetworkV1 latestVehicleBoardNetwork{};
uint32_t latestVehicleBoardNetworkMs = 0;
MotDisplayBle::VehicleBoardTemperatureV1 latestVehicleBoardTemperature{};
uint32_t latestVehicleBoardTemperatureMs = 0;
MotDisplayBle::SoftwareVersionsV1 latestSoftwareVersions{};
uint32_t latestSoftwareVersionsMs = 0;
MotDisplayBle::RangeEstimateV1 latestRangeEstimate{};
uint32_t latestRangeEstimateMs = 0;
MotDisplayBle::DisplayOtaManifestV1 latestOtaManifest{};
bool latestOtaManifestValid = false;
char latestOtaOfferedVersion[MotDisplayBle::kOtaVersionBytes]{};
portMUX_TYPE packetMux = portMUX_INITIALIZER_UNLOCKED;
char adapterFirmwareVersion[MotDisplayBle::kAdapterFirmwareVersionBytes]{};
const char *statusText = "SUCHE MOT";
volatile bool otaRunning = false;
volatile bool bleReleasedForWifiOta = false;
volatile uint8_t otaProgress = 0;
const char *otaStatusText = "KEIN UPDATE";
String otaRequestedTarget;
String otaCurrentVersion;
char configuredDisplayTarget[MotDisplayBle::kDisplayIdentityTargetBytes]{};
char configuredDisplayVersion[MotDisplayBle::kOtaVersionBytes]{};

#if defined(MOT_DISPLAY_PRIVATE_WIFI_OTA) && \
    defined(MOT_DISPLAY_PRIVATE_WIFI_OTA_RESTART_HANDOFF)
constexpr uint32_t kPrivateWifiHandoffMagic = 0x4D4F544FU;
struct PrivateWifiOtaHandoff {
    uint32_t magic;
    MotDisplayBle::DisplayOtaManifestV1 manifest;
    MotDisplayBle::DisplayOtaSignedManifestV2 signedRelease;
    MotDisplayBle::DisplayOtaPrivateWifiV1 grant;
    uint32_t checksum;
};
// This record must survive ESP.restart() without being reinitialized by the
// startup runtime. Its own magic, structural validation and checksum reject
// cold-boot garbage before it can be consumed.
RTC_NOINIT_ATTR PrivateWifiOtaHandoff privateWifiHandoff;

uint32_t privateWifiHandoffChecksum(const PrivateWifiOtaHandoff &handoff)
{
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&handoff.manifest);
    const size_t length = sizeof(handoff.manifest) + sizeof(handoff.signedRelease) +
        sizeof(handoff.grant);
    uint32_t hash = 2166136261U;
    for (size_t index = 0; index < length; ++index) {
        hash ^= bytes[index];
        hash *= 16777619U;
    }
    return hash;
}

bool privateWifiHandoffValid(const PrivateWifiOtaHandoff &handoff)
{
    return handoff.magic == kPrivateWifiHandoffMagic &&
        handoff.checksum == privateWifiHandoffChecksum(handoff) &&
        MotDisplayBle::valid(handoff.manifest) &&
        MotDisplayBle::valid(handoff.signedRelease) &&
        MotDisplayBle::valid(handoff.grant) &&
        handoff.manifest.imageSize == handoff.signedRelease.imageSize &&
        handoff.manifest.imageSize == handoff.grant.imageSize;
}

void savePrivateWifiHandoff(
    const MotDisplayBle::DisplayOtaManifestV1 &manifest,
    const MotDisplayBle::DisplayOtaSignedManifestV2 &signedRelease,
    const MotDisplayBle::DisplayOtaPrivateWifiV1 &grant)
{
    privateWifiHandoff.magic = 0;
    privateWifiHandoff.manifest = manifest;
    privateWifiHandoff.signedRelease = signedRelease;
    privateWifiHandoff.grant = grant;
    privateWifiHandoff.checksum = privateWifiHandoffChecksum(privateWifiHandoff);
    privateWifiHandoff.magic = kPrivateWifiHandoffMagic;
}
#endif

String digestHex(const uint8_t digest[MotDisplayBle::kOtaSha256Bytes])
{
    char value[(MotDisplayBle::kOtaSha256Bytes * 2) + 1]{};
    for (size_t index = 0; index < MotDisplayBle::kOtaSha256Bytes; ++index)
        snprintf(value + (index * 2), 3, "%02x", digest[index]);
    return String(value);
}

bool verifyRemoteSignedManifest(
    const MotDisplayBle::DisplayOtaSignedManifestV2 &release,
    const MotDisplayBle::DisplayOtaManifestV1 &transport,
    const String &requestedTarget, const String &currentVersion)
{
    if (!MotDisplayBle::valid(release) ||
        currentVersion != release.predecessor ||
        transport.imageSize != release.imageSize ||
        MotDisplayBle::displayTargetHash(requestedTarget.c_str()) !=
            transport.targetHash ||
        MotDisplayBle::displayTargetHash(release.firmwareVersion) !=
            transport.firmwareVersionHash ||
        release.signingKeyIdHash !=
            MotDisplayBle::displayTargetHash(kRemoteOtaSigningKeyId))
        return false;
    String canonical = "MOT-REMOTE-OTA-V2\n";
    canonical += "schemaVersion=2\noperation=display-update\n";
    canonical += "target=" + requestedTarget + "\n";
    canonical += "board=" + String(kRemoteOtaDisplayBoard) + "\n";
    canonical += "chip=" + String(kRemoteOtaDisplayChip) + "\n";
    canonical += "flashSize=" + String(kRemoteOtaDisplayFlashSize) + "\n";
    canonical += "partitionSchema=" + String(kRemoteOtaDisplayPartition) + "\n";
    canonical += "predecessor=" + String(release.predecessor) + "\n";
    canonical += "version=" + String(release.firmwareVersion) + "\n";
    canonical += "size=" + String(release.imageSize) + "\n";
    canonical += "sha256=" + digestHex(release.sha256) + "\n";
    uint8_t digest[32]{};
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if (mbedtls_sha256(
            reinterpret_cast<const unsigned char *>(canonical.c_str()),
            canonical.length(), digest, 0) != 0)
        return false;
#else
    mbedtls_sha256(reinterpret_cast<const unsigned char *>(canonical.c_str()),
                   canonical.length(), digest, 0);
#endif
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const int parsed = mbedtls_pk_parse_public_key(
        &key, reinterpret_cast<const unsigned char *>(kRemoteOtaSigningPublicKey),
        sizeof(kRemoteOtaSigningPublicKey));
    const int verified = parsed == 0 ? mbedtls_pk_verify(
        &key, MBEDTLS_MD_SHA256, digest, sizeof(digest), release.signature,
        release.signatureLength) : -1;
    mbedtls_pk_free(&key);
    return verified == 0;
}

bool readOtaManifest(MotDisplayBle::DisplayOtaManifestV1 &manifest)
{
    if (!connected || !otaManifestCharacteristic || !otaManifestCharacteristic->canRead())
        return false;
    const auto value = otaManifestCharacteristic->readValue();
    if (value.length() != sizeof(manifest)) return false;
    memcpy(&manifest, value.c_str(), sizeof(manifest));
    return MotDisplayBle::valid(manifest) &&
        (manifest.flags & MotDisplayBle::kOtaManifestAvailable) &&
        manifest.imageSize > 0 && manifest.chunkSize > 0 &&
        manifest.chunkSize <= MotDisplayBle::kOtaChunkBytes;
}

bool readOtaOfferedVersion(char *version, size_t length)
{
    if (!version || length == 0 || !connected ||
        !otaSignedManifestV2Characteristic ||
        !otaSignedManifestV2Characteristic->canRead()) return false;
    const auto value = otaSignedManifestV2Characteristic->readValue();
    MotDisplayBle::DisplayOtaSignedManifestV2 release{};
    if (value.length() != sizeof(release)) return false;
    memcpy(&release, value.c_str(), sizeof(release));
    if (!MotDisplayBle::valid(release) || release.firmwareVersion[0] == '\0')
        return false;
    strlcpy(version, release.firmwareVersion, length);
    return true;
}

void acceptOtaManifest(const uint8_t *data, size_t length)
{
    MotDisplayBle::DisplayOtaManifestV1 manifest{};
    const bool valid = data && length == sizeof(manifest);
    if (valid) memcpy(&manifest, data, sizeof(manifest));
    const bool accepted = valid && MotDisplayBle::valid(manifest) &&
        (manifest.flags & MotDisplayBle::kOtaManifestAvailable) &&
        manifest.imageSize > 0 && manifest.chunkSize > 0 &&
        manifest.chunkSize <= MotDisplayBle::kOtaChunkBytes;
    bool changed = false;
    portENTER_CRITICAL(&packetMux);
    changed = latestOtaManifestValid != accepted ||
        (accepted && (latestOtaManifest.targetHash != manifest.targetHash ||
                      latestOtaManifest.firmwareVersionHash !=
                          manifest.firmwareVersionHash ||
                      latestOtaManifest.imageSize != manifest.imageSize));
    latestOtaManifest = manifest;
    latestOtaManifestValid = accepted;
    if (!accepted) latestOtaOfferedVersion[0] = '\0';
    portEXIT_CRITICAL(&packetMux);
    if (!changed) return;
    if (accepted) {
        Serial.printf("BLE: display OTA offer target=%08lx version=%08lx (%lu bytes)\n",
                      static_cast<unsigned long>(manifest.targetHash),
                      static_cast<unsigned long>(manifest.firmwareVersionHash),
                      static_cast<unsigned long>(manifest.imageSize));
    } else {
        Serial.println("BLE: no valid display OTA offer");
    }
}

void otaManifestNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                     size_t length, bool)
{
    acceptOtaManifest(data, length);
}

#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
bool runPrivateWifiOta(
    const MotDisplayBle::DisplayOtaManifestV1 &manifest,
    const MotDisplayBle::DisplayOtaSignedManifestV2 &signedRelease,
    const MotDisplayBle::DisplayOtaPrivateWifiV1 &grant)
{
    otaStatusText = "WLAN VERBINDET";
    Serial.printf("Display private WiFi OTA: connecting ssid=%s passwordBytes=%u host=%u.%u.%u.%u:%u\n",
                  grant.ssid, static_cast<unsigned>(strnlen(grant.password, sizeof(grant.password))),
                  grant.host[0], grant.host[1], grant.host[2], grant.host[3], grant.port);
    // Start from a fully clean STA state after the preceding BLE-only boot.
    // Persisted STA state or modem sleep can otherwise make the first private
    // AP association fail silently on the S3.
    WiFi.disconnect(true, true);
    delay(250);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(grant.ssid, grant.password);
    const uint32_t connectStartedMs = millis();
    uint32_t lastConnectLogMs = connectStartedMs;
    while (WiFi.status() != WL_CONNECTED && millis() - connectStartedMs < 20000U) {
        if (millis() - lastConnectLogMs >= 2000U) {
            lastConnectLogMs = millis();
            Serial.printf("Display private WiFi OTA: waiting status=%d elapsed=%lu\n",
                          static_cast<int>(WiFi.status()),
                          static_cast<unsigned long>(millis() - connectStartedMs));
        }
        delay(50);
    }
    if (WiFi.status() != WL_CONNECTED) {
        otaStatusText = "WLAN VERBINDUNG FEHLER";
        Serial.printf("Display private WiFi OTA: connect failed status=%d\n",
                      static_cast<int>(WiFi.status()));
        WiFi.disconnect(true, false);
        return false;
    }
    Serial.printf("Display private WiFi OTA: connected ip=%s rssi=%d\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());

    char url[160]{};
    snprintf(url, sizeof(url), "http://%u.%u.%u.%u:%u/api/remote-ota/display.bin?token=%s",
             grant.host[0], grant.host[1], grant.host[2], grant.host[3],
             grant.port, grant.token);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    const bool httpStarted = http.begin(url);
    const int httpCode = httpStarted ? http.GET() : -1;
    const int httpSize = httpStarted ? http.getSize() : -1;
    if (!httpStarted || httpCode != HTTP_CODE_OK ||
        httpSize != static_cast<int>(manifest.imageSize)) {
        otaStatusText = "WLAN DOWNLOAD FEHLER";
        Serial.printf("Display private WiFi OTA: HTTP failed begin=%s code=%d size=%d expected=%lu\n",
                      httpStarted ? "yes" : "no", httpCode, httpSize,
                      static_cast<unsigned long>(manifest.imageSize));
        http.end();
        WiFi.disconnect(true, false);
        return false;
    }
    if (!Update.begin(manifest.imageSize, U_FLASH)) {
        otaStatusText = "OTA PARTITION FEHLT";
        Serial.printf("Display private WiFi OTA: Update.begin failed error=%u %s\n",
                      Update.getError(), Update.errorString());
        http.end();
        WiFi.disconnect(true, false);
        return false;
    }

    mbedtls_sha256_context imageSha{};
    mbedtls_sha256_context artifactSha{};
    mbedtls_sha256_init(&imageSha);
    mbedtls_sha256_init(&artifactSha);
    bool ok = mbedtls_sha256_starts(&imageSha, 0) == 0 &&
        mbedtls_sha256_starts(&artifactSha, 0) == 0;
    const uint32_t imageDigestOffset = manifest.imageSize - kEspImageSha256Bytes;
    uint8_t expectedDigest[kEspImageSha256Bytes]{};
    uint32_t expectedDigestBytes = 0;
    uint32_t offset = 0;
    // NetworkClient::write(Stream&) on the adapter emits 1360-byte chunks.
    // Do not wait for a full 4096-byte read here: on the S3 that can leave the
    // sender blocked after exactly 3 * 1360 bytes while this receiver waits
    // for the remaining 16 bytes. Consume whatever TCP has made available.
    constexpr size_t kWifiOtaReadBytes = 1024;
    constexpr uint32_t kWifiOtaIdleTimeoutMs = 10000U;
    auto *buffer = static_cast<uint8_t *>(malloc(kWifiOtaReadBytes));
    if (!buffer) ok = false;
    WiFiClient *stream = http.getStreamPtr();
    otaStatusText = "UPDATE VIA PRIVAT-WLAN";
    uint32_t lastDataMs = millis();
    while (ok && offset < manifest.imageSize) {
        const int available = stream->available();
        if (available <= 0) {
            if (!http.connected() ||
                millis() - lastDataMs >= kWifiOtaIdleTimeoutMs) {
                otaStatusText = "WLAN DOWNLOAD UNTERBROCHEN";
                ok = false;
                break;
            }
            delay(2);
            continue;
        }
        const size_t wanted = min<size_t>(
            kWifiOtaReadBytes,
            min<size_t>(static_cast<size_t>(available), manifest.imageSize - offset));
        const int received = stream->read(buffer, wanted);
        if (received <= 0) {
            delay(2);
            continue;
        }
        const size_t count = static_cast<size_t>(received);
        lastDataMs = millis();
        if (Update.write(buffer, count) != count ||
            mbedtls_sha256_update(&artifactSha, buffer, count) != 0) {
            otaStatusText = "FLASH SCHREIBFEHLER";
            ok = false;
            break;
        }
        const uint32_t hashLength = offset < imageDigestOffset
            ? min<uint32_t>(count, imageDigestOffset - offset) : 0U;
        if (hashLength && mbedtls_sha256_update(&imageSha, buffer, hashLength) != 0) {
            otaStatusText = "IMAGE HASH FEHLER";
            ok = false;
            break;
        }
        if (offset + count > imageDigestOffset) {
            const uint32_t digestStart = max<uint32_t>(offset, imageDigestOffset);
            const uint32_t sourceOffset = digestStart - offset;
            const uint32_t destinationOffset = digestStart - imageDigestOffset;
            const uint32_t digestLength = count - sourceOffset;
            if (destinationOffset != expectedDigestBytes ||
                destinationOffset + digestLength > sizeof(expectedDigest)) {
                otaStatusText = "IMAGE HASH FORMATFEHLER";
                ok = false;
                break;
            }
            memcpy(expectedDigest + destinationOffset, buffer + sourceOffset,
                   digestLength);
            expectedDigestBytes += digestLength;
        }
        offset += count;
        otaProgress = static_cast<uint8_t>((offset * 100ULL) / manifest.imageSize);
        delay(1);
    }
    free(buffer);
    uint8_t imageDigest[kEspImageSha256Bytes]{};
    uint8_t artifactDigest[MotDisplayBle::kOtaSha256Bytes]{};
    if (ok && (mbedtls_sha256_finish(&imageSha, imageDigest) != 0 ||
               mbedtls_sha256_finish(&artifactSha, artifactDigest) != 0)) {
        otaStatusText = "HASH ABSCHLUSS FEHLER";
        ok = false;
    }
    mbedtls_sha256_free(&imageSha);
    mbedtls_sha256_free(&artifactSha);
    http.end();
    WiFi.disconnect(true, false);
    if (ok && memcmp(artifactDigest, signedRelease.sha256,
                     sizeof(artifactDigest)) != 0) {
        otaStatusText = "RELEASE HASH UNGUELTIG";
        ok = false;
    }
    if (ok && (expectedDigestBytes != sizeof(expectedDigest) ||
               memcmp(imageDigest, expectedDigest, sizeof(imageDigest)) != 0)) {
        otaStatusText = "IMAGE HASH UNGUELTIG";
        ok = false;
    }
    if (ok && (!Update.end(true) || !Update.isFinished())) {
        otaStatusText = "UPDATE ABSCHLUSS FEHLER";
        ok = false;
    }
    if (!ok) Update.abort();
    Serial.printf("Display private WiFi OTA: bytes=%lu result=%s\n",
                  static_cast<unsigned long>(offset), ok ? "ok" : otaStatusText);
    return ok;
}

#endif

void otaWorker(void *)
{
    MotDisplayBle::DisplayOtaManifestV1 manifest{};
    bool manifestValid = false;
    portENTER_CRITICAL(&packetMux);
    manifest = latestOtaManifest;
    manifestValid = latestOtaManifestValid;
    portEXIT_CRITICAL(&packetMux);
    bool updateStarted = false;
    bool ok = manifestValid &&
        MotDisplayBle::displayTargetHash(otaRequestedTarget.c_str()) ==
            manifest.targetHash &&
        MotDisplayBle::displayTargetHash(otaCurrentVersion.c_str()) !=
            manifest.firmwareVersionHash &&
        manifest.imageSize > kEspImageSha256Bytes;
    MotDisplayBle::DisplayOtaSignedManifestV2 signedRelease{};
    const bool remoteSignedRelease = remoteSignedManifestRequired;
    if (ok && remoteSignedRelease && !otaSignedManifestV2Characteristic) {
        ok = false;
        otaStatusText = "SIGNATUR FEHLT";
    }
    if (ok && remoteSignedRelease) {
        const auto value = otaSignedManifestV2Characteristic->readValue();
        if (value.length() == sizeof(signedRelease))
            memcpy(&signedRelease, value.c_str(), sizeof(signedRelease));
        if (value.length() != sizeof(signedRelease) ||
            !verifyRemoteSignedManifest(
                signedRelease, manifest, otaRequestedTarget, otaCurrentVersion)) {
            ok = false;
            otaStatusText = "SIGNATUR UNGUELTIG";
        }
    }
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
    if (ok && remoteSignedRelease && otaPrivateWifiCharacteristic) {
        MotDisplayBle::DisplayOtaPrivateWifiV1 wifiGrant{};
        String value;
        for (uint8_t attempt = 0; attempt < 20; ++attempt) {
            value = otaPrivateWifiCharacteristic->readValue();
            if (value.length() == sizeof(wifiGrant)) {
                memcpy(&wifiGrant, value.c_str(), sizeof(wifiGrant));
                if (MotDisplayBle::valid(wifiGrant) &&
                    wifiGrant.imageSize == manifest.imageSize) break;
            }
            delay(250);
        }
        Serial.printf("Display private WiFi OTA: grant read bytes=%u\n",
                      static_cast<unsigned>(value.length()));
        if (value.length() == sizeof(wifiGrant))
            memcpy(&wifiGrant, value.c_str(), sizeof(wifiGrant));
        if (value.length() == sizeof(wifiGrant) &&
            MotDisplayBle::valid(wifiGrant) &&
            wifiGrant.imageSize == manifest.imageSize) {
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA_RESTART_HANDOFF
            // S3 Long can reset inside Bluedroid deinit after the enlarged
            // production GATT database is active. Preserve only the already
            // authenticated short-lived local grant in RTC memory and enter a
            // fresh boot that never initializes BLE before starting WiFi.
            savePrivateWifiHandoff(manifest, signedRelease, wifiGrant);
            otaStatusText = "UPDATE WIRD VORBEREITET";
            Serial.println("Display private WiFi OTA: clean restart handoff armed");
            delay(250);
            ESP.restart();
#else
            // The 1.85C does not have enough internal RAM for the discovered
            // encrypted GATT database and the WiFi driver at the same time.
            // All control material is local now, so hand the radio and its
            // controller memory from BLE to WiFi before starting HTTP.
            bleReleasedForWifiOta = true;
            if (client && client->isConnected()) client->disconnect();
            const uint32_t disconnectStartedMs = millis();
            while ((connected || pollWorkerRunning) &&
                   millis() - disconnectStartedMs < 3000U)
                delay(20);
            BLEDevice::deinit(true);
            client = nullptr;
            delay(100);
            Serial.printf("Display private WiFi OTA: BLE released internalHeap=%u\n",
                          static_cast<unsigned>(
                              heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
            const bool wifiOk = runPrivateWifiOta(manifest, signedRelease, wifiGrant);
            otaRunning = false;
            if (wifiOk) {
                otaProgress = 100;
                otaStatusText = "UPDATE OK - NEUSTART";
                delay(500);
                ESP.restart();
            }
            delay(3000);
            // BLE controller memory was intentionally released and cannot be
            // reinitialized in this boot. Restart to restore the offer and
            // normal telemetry after any WiFi/HTTP failure.
            ESP.restart();
#endif
        }
        Serial.printf(
            "Display private WiFi OTA: invalid grant bytes=%u valid=%s image=%lu expected=%lu; using BLE fallback\n",
            static_cast<unsigned>(value.length()),
            value.length() == sizeof(wifiGrant) && MotDisplayBle::valid(wifiGrant)
                ? "yes" : "no",
            static_cast<unsigned long>(wifiGrant.imageSize),
            static_cast<unsigned long>(manifest.imageSize));
    }
#endif
    if (!ok) otaStatusText = "UPDATE NICHT VERFUEGBAR";
    if (ok && !Update.begin(manifest.imageSize, U_FLASH)) {
        ok = false;
        otaStatusText = "OTA PARTITION FEHLT";
    } else if (ok) {
        updateStarted = true;
        otaStatusText = "UPDATE LAEUFT";
    }

    mbedtls_sha256_context sha{};
    mbedtls_sha256_context artifactSha{};
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_init(&artifactSha);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if (ok && mbedtls_sha256_starts(&sha, 0) != 0) {
        ok = false;
        otaStatusText = "HASH START FEHLER";
    }
    if (ok && remoteSignedRelease &&
        mbedtls_sha256_starts(&artifactSha, 0) != 0) {
        ok = false;
        otaStatusText = "RELEASE HASH START FEHLER";
    }
#else
    if (ok) mbedtls_sha256_starts(&sha, 0);
#endif
    const uint32_t imageDigestOffset = manifest.imageSize - kEspImageSha256Bytes;
    uint8_t expectedDigest[kEspImageSha256Bytes]{};
    uint32_t expectedDigestBytes = 0;
    const bool useV2 = otaDataV2Characteristic && otaDataV2Characteristic->canRead();
    const uint16_t transferChunkSize = useV2
        ? MotDisplayBle::kOtaV2ChunkBytes : manifest.chunkSize;
    Serial.printf("BLE: display OTA transfer protocol=%s chunk=%u mtu=%u\n",
                  useV2 ? "v2" : "v1", transferChunkSize,
                  client ? client->getMTU() : 0U);
    uint32_t offset = 0;
    while (ok && offset < manifest.imageSize) {
        MotDisplayBle::DisplayOtaControlV1 request{};
        request.magic = MotDisplayBle::kMagic;
        request.version = MotDisplayBle::kProtocolVersion;
        request.command = useV2 ? MotDisplayBle::kOtaReadChunkV2
                                : MotDisplayBle::kOtaReadChunk;
        request.offset = offset;
        request.requestedLength = static_cast<uint16_t>(min<uint32_t>(
            transferChunkSize, manifest.imageSize - offset));
        MotDisplayBle::seal(request);
        otaControlCharacteristic->writeValue(
            reinterpret_cast<uint8_t *>(&request), sizeof(request), true);
        const auto value = (useV2 ? otaDataV2Characteristic
                                  : otaDataCharacteristic)->readValue();
        MotDisplayBle::DisplayOtaChunkV2 chunkV2{};
        MotDisplayBle::DisplayOtaChunkV1 chunkV1{};
        const size_t expectedRecordSize = useV2 ? sizeof(chunkV2) : sizeof(chunkV1);
        if (value.length() != expectedRecordSize) {
            Serial.printf("BLE: OTA data length error offset=%lu got=%u expected=%u\n",
                          static_cast<unsigned long>(offset),
                          static_cast<unsigned>(value.length()),
                          static_cast<unsigned>(expectedRecordSize));
            ok = false;
            otaStatusText = "BLE DATENFEHLER";
            break;
        }
        uint8_t *chunkData = nullptr;
        uint32_t chunkOffset = 0;
        uint16_t chunkLength = 0;
        bool chunkValid = false;
        if (useV2) {
            memcpy(&chunkV2, value.c_str(), sizeof(chunkV2));
            chunkValid = MotDisplayBle::valid(chunkV2);
            chunkOffset = chunkV2.offset;
            chunkLength = chunkV2.length;
            chunkData = chunkV2.data;
        } else {
            memcpy(&chunkV1, value.c_str(), sizeof(chunkV1));
            chunkValid = MotDisplayBle::valid(chunkV1);
            chunkOffset = chunkV1.offset;
            chunkLength = chunkV1.length;
            chunkData = chunkV1.data;
        }
        if (!chunkValid || chunkOffset != offset ||
            chunkLength != request.requestedLength || chunkLength > transferChunkSize) {
            const uint16_t receivedCrc = useV2 ? chunkV2.crc16 : chunkV1.crc16;
            MotDisplayBle::DisplayOtaChunkV2 chunkV2ForCrc = chunkV2;
            chunkV2ForCrc.crc16 = 0;
            const uint16_t computedCrc = useV2
                ? MotDisplayBle::crc16Ccitt(
                    reinterpret_cast<const uint8_t *>(&chunkV2ForCrc),
                    sizeof(chunkV2ForCrc))
                : MotDisplayBle::crc16Ccitt(
                    reinterpret_cast<const uint8_t *>(&chunkV1),
                    offsetof(MotDisplayBle::DisplayOtaChunkV1, crc16));
            const uint16_t payloadCrc = MotDisplayBle::crc16Ccitt(chunkData, chunkLength);
            Serial.printf("BLE: OTA record error offset=%lu valid=%s recordOffset=%lu "
                          "length=%u requested=%u max=%u magic=%04x version=%u "
                          "receivedCrc=%04x computedCrc=%04x payloadCrc=%04x\n",
                          static_cast<unsigned long>(offset), chunkValid ? "yes" : "no",
                          static_cast<unsigned long>(chunkOffset), chunkLength,
                          request.requestedLength, transferChunkSize,
                          useV2 ? chunkV2.magic : chunkV1.magic,
                          useV2 ? chunkV2.version : chunkV1.version,
                          receivedCrc, computedCrc, payloadCrc);
            ok = false;
            otaStatusText = "BLE PRUEFUNG FEHLER";
            break;
        }
        if (Update.write(chunkData, chunkLength) != chunkLength) {
            Serial.printf("BLE: OTA flash write error offset=%lu length=%u error=%u\n",
                          static_cast<unsigned long>(offset), chunkLength,
                          static_cast<unsigned>(Update.getError()));
            ok = false;
            otaStatusText = "FLASH SCHREIBFEHLER";
            break;
        }
        bool artifactHashFailed = false;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        artifactHashFailed = remoteSignedRelease &&
            mbedtls_sha256_update(&artifactSha, chunkData, chunkLength) != 0;
#else
        if (remoteSignedRelease)
            mbedtls_sha256_update(&artifactSha, chunkData, chunkLength);
#endif
        if (artifactHashFailed) {
            ok = false;
            otaStatusText = "RELEASE HASH FEHLER";
            break;
        }
        const uint32_t hashLength = offset < imageDigestOffset
            ? min<uint32_t>(chunkLength, imageDigestOffset - offset)
            : 0U;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        if (hashLength && mbedtls_sha256_update(&sha, chunkData, hashLength) != 0) {
            ok = false;
            otaStatusText = "HASH SCHREIBFEHLER";
            break;
        }
#else
        if (hashLength) mbedtls_sha256_update(&sha, chunkData, hashLength);
#endif
        if (offset + chunkLength > imageDigestOffset) {
            const uint32_t digestStart = max<uint32_t>(offset, imageDigestOffset);
            const uint32_t sourceOffset = digestStart - offset;
            const uint32_t destinationOffset = digestStart - imageDigestOffset;
            const uint32_t digestLength = chunkLength - sourceOffset;
            if (destinationOffset != expectedDigestBytes ||
                destinationOffset + digestLength > sizeof(expectedDigest)) {
                ok = false;
                otaStatusText = "IMAGE HASH FORMATFEHLER";
                break;
            }
            memcpy(expectedDigest + destinationOffset, chunkData + sourceOffset,
                   digestLength);
            expectedDigestBytes += digestLength;
        }
        offset += chunkLength;
        otaProgress = static_cast<uint8_t>((offset * 100ULL) / manifest.imageSize);
        delay(1);
    }

    uint8_t digest[MotDisplayBle::kOtaSha256Bytes]{};
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if (ok && mbedtls_sha256_finish(&sha, digest) != 0) {
        ok = false;
        otaStatusText = "HASH ABSCHLUSS FEHLER";
    }
#else
    if (ok) mbedtls_sha256_finish(&sha, digest);
#endif
    mbedtls_sha256_free(&sha);
    uint8_t artifactDigest[MotDisplayBle::kOtaSha256Bytes]{};
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    const bool artifactFinishFailed = ok && remoteSignedRelease &&
        mbedtls_sha256_finish(&artifactSha, artifactDigest) != 0;
#else
    const bool artifactFinishFailed = false;
    if (ok && remoteSignedRelease)
        mbedtls_sha256_finish(&artifactSha, artifactDigest);
#endif
    if (artifactFinishFailed) {
        ok = false;
        otaStatusText = "RELEASE HASH ABSCHLUSS FEHLER";
    }
    mbedtls_sha256_free(&artifactSha);
    if (ok && remoteSignedRelease &&
        memcmp(artifactDigest, signedRelease.sha256, sizeof(artifactDigest)) != 0) {
        ok = false;
        otaStatusText = "RELEASE HASH UNGUELTIG";
    }
    if (ok && (expectedDigestBytes != sizeof(expectedDigest) ||
               memcmp(digest, expectedDigest, sizeof(digest)) != 0)) {
        ok = false;
        otaStatusText = "IMAGE HASH UNGUELTIG";
    }
    if (ok && (!Update.end(true) || !Update.isFinished())) {
        ok = false;
        otaStatusText = "UPDATE ABSCHLUSS FEHLER";
    }
    if (!ok && updateStarted) Update.abort();
    if (!ok) {
        Serial.printf("BLE: display OTA aborted offset=%lu progress=%u status=%s\n",
                      static_cast<unsigned long>(offset), otaProgress, otaStatusText);
        // Keep the full-screen result visible long enough to be readable.
        delay(3000);
    }
    otaRunning = false;
    if (ok) {
        otaProgress = 100;
        otaStatusText = "UPDATE OK - NEUSTART";
        delay(500);
        ESP.restart();
    }
    vTaskDelete(nullptr);
}

bool clearStoredBonds()
{
#if defined(CONFIG_NIMBLE_ENABLED)
    const int result = ble_store_clear();
    Serial.printf("BLE: local bond store clear rc=%d\n", result);
    return result == 0;
#else
    const int count = esp_ble_get_bond_device_num();
    if (count <= 0) {
        Serial.println("BLE: Bluedroid bond store already empty");
        return true;
    }
    auto *devices = static_cast<esp_ble_bond_dev_t *>(
        calloc(static_cast<size_t>(count), sizeof(esp_ble_bond_dev_t)));
    if (!devices) {
        Serial.println("BLE: Bluedroid bond-store reset allocation failed");
        return false;
    }
    int listed = count;
    esp_err_t result = esp_ble_get_bond_device_list(&listed, devices);
    bool ok = result == ESP_OK;
    for (int i = 0; ok && i < listed; ++i) {
        result = esp_ble_remove_bond_device(devices[i].bd_addr);
        if (result != ESP_OK) ok = false;
    }
    free(devices);
    Serial.printf("BLE: Bluedroid bond store cleared count=%d ok=%s rc=%d\n",
                  listed, ok ? "yes" : "no", static_cast<int>(result));
    return ok;
#endif
}

bool addressAllowed(BLEAdvertisedDevice &device)
{
    if (boundPeerAddress.length()) {
        return String(device.getAddress().toString().c_str()).equalsIgnoreCase(boundPeerAddress);
    }
    return pairingMode && static_cast<int32_t>(pairingDeadlineMs - millis()) > 0;
}

void acceptPacket(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::TelemetryV1)) return;
    MotDisplayBle::TelemetryV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) {
        Serial.println("BLE: invalid display packet rejected");
        return;
    }
    portENTER_CRITICAL(&packetMux);
    latestPacket = packet;
    latestPacketMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void notificationCallback(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool)
{
    acceptPacket(data, length);
}

void acceptStatus(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::StatusV1)) return;
    MotDisplayBle::StatusV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) {
        Serial.println("BLE: invalid status packet rejected");
        return;
    }
    portENTER_CRITICAL(&packetMux);
    latestStatus = packet;
    latestStatusMs = millis();
    portEXIT_CRITICAL(&packetMux);
#ifdef MOT_DISPLAY_SD_EXPORT
    if ((packet.flags2 & MotDisplayBle::kSdFileRequestPending) && sdFileRequestPeer.load()) {
        sdFileLastSeenMs.store(millis());
        sdFilePending.store(true);
    }
#endif
}

void statusNotificationCallback(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool)
{
    acceptStatus(data, length);
}

void acceptExtended(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::ExtendedTelemetryV1)) return;
    MotDisplayBle::ExtendedTelemetryV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) {
        Serial.println("BLE: invalid extended display packet rejected");
        return;
    }
    portENTER_CRITICAL(&packetMux);
    latestExtended = packet;
    latestExtendedMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void extendedNotificationCallback(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool)
{
    acceptExtended(data, length);
}

void acceptChargeSummary(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::ChargeSummaryV1)) return;
    MotDisplayBle::ChargeSummaryV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) {
        Serial.println("BLE: invalid charge summary rejected");
        return;
    }
    portENTER_CRITICAL(&packetMux);
    latestChargeSummary = packet;
    latestChargeSummaryMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void chargeSummaryNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                       size_t length, bool)
{
    acceptChargeSummary(data, length);
}

void acceptJourneyAltitude(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::JourneyAltitudeV1)) return;
    MotDisplayBle::JourneyAltitudeV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) {
        Serial.println("BLE: invalid journey altitude rejected");
        return;
    }
    portENTER_CRITICAL(&packetMux);
    latestJourneyAltitude = packet;
    latestJourneyAltitudeMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void journeyAltitudeNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                         size_t length, bool)
{
    acceptJourneyAltitude(data, length);
}

void acceptLocation(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::LocationV1)) return;
    MotDisplayBle::LocationV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) {
        Serial.println("BLE: invalid location packet rejected");
        return;
    }
    portENTER_CRITICAL(&packetMux);
    latestLocation = packet;
    latestLocationMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void locationNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                  size_t length, bool)
{
    acceptLocation(data, length);
}

void acceptVehicleBoardNetwork(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::VehicleBoardNetworkV1)) return;
    MotDisplayBle::VehicleBoardNetworkV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet) ||
        packet.historyCount > MotDisplayBle::kBoardVoltageHistorySamples) return;
    portENTER_CRITICAL(&packetMux);
    latestVehicleBoardNetwork = packet;
    latestVehicleBoardNetworkMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void vehicleBoardNetworkNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                             size_t length, bool)
{
    acceptVehicleBoardNetwork(data, length);
}

void acceptVehicleIna226(const uint8_t *data, size_t length)
{
    if (!data || length != 2) return;
    const uint16_t mv = data[0] | (uint16_t(data[1]) << 8);
    portENTER_CRITICAL(&packetMux);
    vehicleIna226Mv = (mv >= 6000 && mv <= 18000) ? mv : 0;
    vehicleIna226At = millis();
    portEXIT_CRITICAL(&packetMux);
}

void acceptVehicleBoardTemperature(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::VehicleBoardTemperatureV1)) return;
    MotDisplayBle::VehicleBoardTemperatureV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) return;
    portENTER_CRITICAL(&packetMux);
    latestVehicleBoardTemperature = packet;
    latestVehicleBoardTemperatureMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void acceptSoftwareVersions(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::SoftwareVersionsV1)) return;
    MotDisplayBle::SoftwareVersionsV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) return;
    portENTER_CRITICAL(&packetMux);
    latestSoftwareVersions = packet;
    latestSoftwareVersionsMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void softwareVersionsNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                          size_t length, bool)
{
    acceptSoftwareVersions(data, length);
}

void acceptRangeEstimate(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::RangeEstimateV1)) return;
    MotDisplayBle::RangeEstimateV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet) || packet.targetSocPercent > 50 ||
        packet.confidencePercent > 100) return;
    portENTER_CRITICAL(&packetMux);
    latestRangeEstimate = packet;
    latestRangeEstimateMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void acceptDriving(const uint8_t *data, size_t length, bool notified = false)
{
    if (!data || length != sizeof(MotDisplayBle::DrivingStatusV1)) return;
    MotDisplayBle::DrivingStatusV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) return;
    portENTER_CRITICAL(&packetMux);
    latestDriving = packet;
    latestDrivingMs = millis();
    if (notified) lastDrivingNotificationMs = latestDrivingMs;
    portEXIT_CRITICAL(&packetMux);
}

void drivingNotificationCallback(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool)
{
    acceptDriving(data, length, true);
}

void acceptPresentationConfig(const uint8_t *data, size_t length)
{
    if (!data || length != sizeof(MotDisplayBle::PresentationConfigV1)) return;
    MotDisplayBle::PresentationConfigV1 packet{};
    memcpy(&packet, data, sizeof(packet));
    if (!MotDisplayBle::valid(packet)) return;
    portENTER_CRITICAL(&packetMux);
    latestPresentationConfig = packet;
    latestPresentationConfigMs = millis();
    portEXIT_CRITICAL(&packetMux);
}

void presentationConfigNotificationCallback(BLERemoteCharacteristic *, uint8_t *data,
                                              size_t length, bool)
{
    acceptPresentationConfig(data, length);
}


class ClientCallbacks final : public BLEClientCallbacks {
    void onConnect(BLEClient *) override {}

    void onDisconnect(BLEClient *) override
    {
        connected = false;
        portENTER_CRITICAL(&packetMux);
        latestOtaManifestValid = false;
        adapterFirmwareVersion[0] = '\0';
        latestSoftwareVersionsMs = 0;
        lastDrivingNotificationMs = 0;
        latestDrivingMs = 0;
        portEXIT_CRITICAL(&packetMux);
        telemetryCharacteristic = nullptr;
        statusCharacteristic = nullptr;
        extendedTelemetryCharacteristic = nullptr;
        drivingStatusCharacteristic = nullptr;
        presentationConfigCharacteristic = nullptr;
        chargeSummaryCharacteristic = nullptr;
        journeyAltitudeCharacteristic = nullptr;
        locationCharacteristic = nullptr;
        vehicleBoardNetworkCharacteristic = nullptr;
        vehicleBoardTemperatureCharacteristic = nullptr;
        vehicleIna226VoltageCharacteristic = nullptr;
        portENTER_CRITICAL(&packetMux);
        vehicleIna226Mv = 0;
        vehicleIna226StartMv = 0;
        vehicleIna226StartLow = false;
        portEXIT_CRITICAL(&packetMux);
        softwareVersionsCharacteristic = nullptr;
        rangeEstimateCharacteristic = nullptr;
        otaManifestCharacteristic = nullptr;
        otaControlCharacteristic = nullptr;
        otaDataCharacteristic = nullptr;
        otaDataV2Characteristic = nullptr;
        otaSignedManifestV2Characteristic = nullptr;
        otaPrivateWifiCharacteristic = nullptr;
        remoteSignedManifestRequired = false;
        displayIdentityCharacteristic = nullptr;
#ifdef MOT_DISPLAY_SD_EXPORT
        sdExportPeer.store(nullptr);
        sdExportFastPeer.store(nullptr);
        sdExportRequestPeer.store(nullptr);
        sdFileRequestPeer.store(nullptr);
        sdFileReplyPeer.store(nullptr);
        sdFilePending.store(false);
        sdFileLastSeenMs.store(0);
#endif
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
        portENTER_CRITICAL(&eventMarkMux);
        eventMarkCharacteristic = nullptr;
        eventMarkCommandCharacteristic = nullptr;
        recorderIntervalPeer = nullptr;
        requestedInterval.store(0);
        intervalEnableAck.store(0);
        recorderInterval.store(0);
        recorderPhaseSeenMs = 0;
        if (eventMarkState == MotEventMarkState::Pending)
            eventMarkState = MotEventMarkState::TimedOut;
        portEXIT_CRITICAL(&eventMarkMux);
#endif
        statusText = "VERBINDUNG WEG";
        Serial.println("BLE: MOT disconnected");
    }
};

class ScanCallbacks final : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) override
    {
#ifdef MOT_DISPLAY_SCAN_DIAGNOSTICS
        Serial.printf("BLE scan: %s RSSI %d service=%s\n",
                      advertisedDevice.getAddress().toString().c_str(),
                      advertisedDevice.getRSSI(),
                      advertisedDevice.haveServiceUUID()
                          ? advertisedDevice.getServiceUUID().toString().c_str() : "-");
#endif
        if (!advertisedDevice.haveServiceUUID() ||
            !advertisedDevice.isAdvertisingService(BLEUUID(MotDisplayBle::kServiceUuid))) return;
        if (!addressAllowed(advertisedDevice)) return;
        BLEDevice::getScan()->stop();
        delete candidate;
        candidate = new BLEAdvertisedDevice(advertisedDevice);
        connectPending = true;
        scanRunning = false;
        statusText = "VERBINDE";
        Serial.printf("BLE: MOT found at %s, RSSI %d dBm\n",
                      candidate->getAddress().toString().c_str(), candidate->getRSSI());
    }
};

void scanComplete(BLEScanResults)
{
    scanRunning = false;
    Serial.println("BLE: asynchronous scan complete");
}

void startScan()
{
    if (!boundPeerAddress.length() &&
        (!pairingMode || static_cast<int32_t>(pairingDeadlineMs - millis()) <= 0)) {
        pairingMode = false;
        statusText = "KOPPELN ABGELAUFEN";
        return;
    }
    BLEScan *scanner = BLEDevice::getScan();
    scanner->clearResults();
    scanRunning = true;
    lastScanMs = millis();
    statusText = boundPeerAddress.length() ? "SUCHE GEKOPPELTES MOT" : "KOPPELBEREIT";
    Serial.println("BLE: scanning for MOT display service");
    if (!scanner->start(kScanDurationSeconds, scanComplete, false)) {
        scanRunning = false;
        statusText = "BLE-SUCHE FEHLER";
        Serial.println("BLE: asynchronous scan failed to start");
    }
}

bool connectToCandidate(BLEAdvertisedDevice *target)
{
    if (!target) return false;
    const String targetAddress = target->getAddress().toString().c_str();
    if (!client) {
        client = BLEDevice::createClient();
        client->setClientCallbacks(new ClientCallbacks());
    }
    if (!client->connect(target)) {
        delete target;
        statusText = "MOT NICHT ERREICHBAR";
        return false;
    }
    // The Arduino BLE scanner can accumulate several kilobytes of advertising
    // payload in this object. GATT discovery needs that heap for descriptors,
    // particularly now that the signed-manifest characteristic is present.
    // The peer address is all we need after connect(), so release both the
    // candidate and cached scan results before service discovery.
    delete target;
    BLEDevice::getScan()->clearResults();
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    if (!client->secureConnection()) {
        client->disconnect();
        if (!securityRecoveryAttempted) {
            securityRecoveryAttempted = true;
            securityResetPending = true;
            statusText = "KOPPLUNG WIRD ERNEUERT";
            Serial.println("BLE: security failed; scheduling clean bond-store recovery");
        } else {
            statusText = "KOPPLUNG FEHLER";
        }
        return false;
    }
    // secureConnection() confirms that the security procedure was started,
    // not that the controller has already completed link encryption.  After a
    // simultaneous adapter/display reboot, immediately issuing several reads
    // against encrypted characteristics can therefore hit Bluedroid's
    // "earlier enc was not done" path.  Let the bonded link settle before GATT
    // discovery; this is outside the realtime data path and happens only once
    // per connection.
    delay(500);
#endif
    // The Bluedroid connect event requests a larger MTU asynchronously. Do
    // not discover/read the 60-byte status and other extended records while
    // the link still reports the 23-byte default, otherwise they arrive
    // truncated and fail CRC validation.
    for (uint8_t attempt = 0; attempt < 10 && client->getMTU() <= 23; ++attempt)
        delay(50);
    if (client->getMTU() <= 23) {
        client->setMTU(517);
        delay(500);
    }
    Serial.printf("BLE: negotiated MTU=%u\n", client->getMTU());
    BLERemoteService *service = client->getService(BLEUUID(MotDisplayBle::kServiceUuid));
    if (!service) {
        client->disconnect();
        statusText = "FALSCHER DIENST";
        return false;
    }
    telemetryCharacteristic = service->getCharacteristic(BLEUUID(MotDisplayBle::kTelemetryUuid));
    statusCharacteristic = service->getCharacteristic(BLEUUID(MotDisplayBle::kStatusUuid));
    BLERemoteCharacteristic *capabilitiesCharacteristic =
        service->getCharacteristic(BLEUUID(MotDisplayBle::kCapabilitiesUuid));
    if (!telemetryCharacteristic || !telemetryCharacteristic->canNotify() ||
        !statusCharacteristic || !statusCharacteristic->canRead() ||
        !capabilitiesCharacteristic || !capabilitiesCharacteristic->canRead()) {
        client->disconnect();
        statusText = "FALSCHES PROTOKOLL";
        return false;
    }
    const auto capabilityValue = capabilitiesCharacteristic->readValue();
    MotDisplayBle::CapabilitiesV1 capabilities{};
    if (capabilityValue.length() != sizeof(capabilities)) {
        client->disconnect();
        statusText = "VERSION NICHT KOMPATIBEL";
        return false;
    }
    memcpy(&capabilities, capabilityValue.c_str(), sizeof(capabilities));
    constexpr uint16_t kRequiredFeatures = MotDisplayBle::kTelemetryV1Feature |
        MotDisplayBle::kStatusV1Feature | MotDisplayBle::kBondedEncryptionFeature;
    if (!MotDisplayBle::valid(capabilities) ||
        (capabilities.featureFlags & kRequiredFeatures) != kRequiredFeatures) {
        client->disconnect();
        statusText = "VERSION NICHT KOMPATIBEL";
        return false;
    }
#ifndef MOT_DISPLAY_PRIVATE_WIFI_OTA
    // Allocate the mandatory CCCD objects before optional characteristic
    // reads fragment the small internal heap. registerForNotify() reuses these
    // cached descriptors later instead of constructing a semaphore at the
    // lowest-memory point of service discovery.
    if (!telemetryCharacteristic->getDescriptor(BLEUUID(static_cast<uint16_t>(0x2902))) ||
        (statusCharacteristic->canNotify() &&
         !statusCharacteristic->getDescriptor(BLEUUID(static_cast<uint16_t>(0x2902))))) {
        client->disconnect();
        statusText = "BLE SPEICHER FEHLER";
        return false;
    }
#endif
    Serial.printf("BLE: capabilities features=0x%04x screens=0x%04x\n",
                  capabilities.featureFlags, capabilities.screenFlags);
    if (capabilities.featureFlags & MotDisplayBle::kExtendedTelemetryV1Feature) {
        extendedTelemetryCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kExtendedTelemetryUuid));
        if (extendedTelemetryCharacteristic && extendedTelemetryCharacteristic->canRead()) {
            const auto value = extendedTelemetryCharacteristic->readValue();
            acceptExtended(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (!extendedTelemetryCharacteristic || !extendedTelemetryCharacteristic->canRead())
            extendedTelemetryCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kDrivingStatusV1Feature) {
        drivingStatusCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kDrivingStatusUuid));
        if (drivingStatusCharacteristic && drivingStatusCharacteristic->canRead()) {
            const auto value = drivingStatusCharacteristic->readValue();
            acceptDriving(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        else drivingStatusCharacteristic = nullptr;
#ifndef MOT_DISPLAY_PRIVATE_WIFI_OTA
        if (drivingStatusCharacteristic && drivingStatusCharacteristic->canNotify())
            drivingStatusCharacteristic->registerForNotify(drivingNotificationCallback);
#endif
    }
    if (capabilities.featureFlags & MotDisplayBle::kPresentationConfigV1Feature) {
        presentationConfigCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kPresentationConfigUuid));
        if (presentationConfigCharacteristic && presentationConfigCharacteristic->canRead()) {
            const auto value = presentationConfigCharacteristic->readValue();
            acceptPresentationConfig(reinterpret_cast<const uint8_t *>(value.c_str()),
                                     value.length());
        }
        if (!presentationConfigCharacteristic || !presentationConfigCharacteristic->canRead() ||
            !presentationConfigCharacteristic->canWrite())
            presentationConfigCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kChargeSummaryV1Feature) {
        chargeSummaryCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kChargeSummaryUuid));
        if (chargeSummaryCharacteristic && chargeSummaryCharacteristic->canRead()) {
            const auto value = chargeSummaryCharacteristic->readValue();
            acceptChargeSummary(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (!chargeSummaryCharacteristic || !chargeSummaryCharacteristic->canRead())
            chargeSummaryCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kJourneyAltitudeV1Feature) {
        journeyAltitudeCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kJourneyAltitudeUuid));
        if (journeyAltitudeCharacteristic && journeyAltitudeCharacteristic->canRead()) {
            const auto value = journeyAltitudeCharacteristic->readValue();
            acceptJourneyAltitude(reinterpret_cast<const uint8_t *>(value.c_str()),
                                  value.length());
        }
        if (!journeyAltitudeCharacteristic || !journeyAltitudeCharacteristic->canRead())
            journeyAltitudeCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kLocationV1Feature) {
        locationCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kLocationUuid));
        if (locationCharacteristic && locationCharacteristic->canRead()) {
            const auto value = locationCharacteristic->readValue();
            acceptLocation(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (!locationCharacteristic || !locationCharacteristic->canRead())
            locationCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kVehicleBoardNetworkV1Feature) {
        vehicleBoardNetworkCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kVehicleBoardNetworkUuid));
        if (vehicleBoardNetworkCharacteristic && vehicleBoardNetworkCharacteristic->canRead()) {
            const auto value = vehicleBoardNetworkCharacteristic->readValue();
            acceptVehicleBoardNetwork(reinterpret_cast<const uint8_t *>(value.c_str()),
                                      value.length());
        }
        if (!vehicleBoardNetworkCharacteristic ||
            !vehicleBoardNetworkCharacteristic->canRead())
            vehicleBoardNetworkCharacteristic = nullptr;
    }
    // Additive characteristic without a feature bit: all 16 capability bits
    // were already allocated. Its absence is expected with older adapters.
    vehicleBoardTemperatureCharacteristic = service->getCharacteristic(
        BLEUUID(MotDisplayBle::kVehicleBoardTemperatureUuid));
    vehicleIna226VoltageCharacteristic = service->getCharacteristic(
        BLEUUID(MotDisplayBle::kVehicleIna226VoltageUuid));
    auto *obdStart = service->getCharacteristic(BLEUUID(MotDisplayBle::kVehicleIna226StartVoltageUuid));
    if (obdStart && obdStart->canRead()) {
        const auto value = obdStart->readValue();
        if (value.length() == 3) {
            const auto *data = reinterpret_cast<const uint8_t *>(value.c_str());
            const uint16_t mv = data[0] | (uint16_t(data[1]) << 8);
            if (mv >= 6000 && mv <= 18000 && data[2] <= 1) {
                portENTER_CRITICAL(&packetMux);
                vehicleIna226StartMv = mv;
                lastVehicleIna226StartMv = mv;
                vehicleIna226StartLow = data[2] == 1;
                portEXIT_CRITICAL(&packetMux);
            }
        }
    }
    if (vehicleBoardTemperatureCharacteristic &&
        vehicleBoardTemperatureCharacteristic->canRead()) {
        const auto value = vehicleBoardTemperatureCharacteristic->readValue();
        acceptVehicleBoardTemperature(reinterpret_cast<const uint8_t *>(value.c_str()),
                                      value.length());
    } else {
        vehicleBoardTemperatureCharacteristic = nullptr;
    }
    char versionBuffer[MotDisplayBle::kAdapterFirmwareVersionBytes]{};
    auto *adapterVersion = service->getCharacteristic(
        BLEUUID(MotDisplayBle::kAdapterFirmwareVersionUuid));
    if (adapterVersion && adapterVersion->canRead()) {
        const auto value = adapterVersion->readValue();
        const size_t length = value.length();
        if (length < sizeof(versionBuffer) && strlen(value.c_str()) == length &&
            strspn(value.c_str(), "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._") == length) {
            memcpy(versionBuffer, value.c_str(), length);
        }
    }
    portENTER_CRITICAL(&packetMux);
    memcpy(adapterFirmwareVersion, versionBuffer, sizeof(adapterFirmwareVersion));
    portEXIT_CRITICAL(&packetMux);
    if (capabilities.featureFlags & MotDisplayBle::kSoftwareVersionsV1Feature) {
        softwareVersionsCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kSoftwareVersionsUuid));
        if (softwareVersionsCharacteristic && softwareVersionsCharacteristic->canRead()) {
            const auto value = softwareVersionsCharacteristic->readValue();
            acceptSoftwareVersions(reinterpret_cast<const uint8_t *>(value.c_str()),
                                   value.length());
        }
        if (!softwareVersionsCharacteristic || !softwareVersionsCharacteristic->canRead())
            softwareVersionsCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kRangeEstimateV1Feature) {
        rangeEstimateCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kRangeEstimateUuid));
        if (rangeEstimateCharacteristic && rangeEstimateCharacteristic->canRead()) {
            const auto value = rangeEstimateCharacteristic->readValue();
            acceptRangeEstimate(reinterpret_cast<const uint8_t *>(value.c_str()),
                                value.length());
        }
        if (!rangeEstimateCharacteristic || !rangeEstimateCharacteristic->canRead())
            rangeEstimateCharacteristic = nullptr;
    }
    if (capabilities.featureFlags & MotDisplayBle::kDisplayOtaV1Feature) {
        otaManifestCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kOtaManifestUuid));
        otaControlCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kOtaControlUuid));
        otaDataCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kOtaDataUuid));
        otaDataV2Characteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kOtaDataV2Uuid));
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
        otaPrivateWifiCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kOtaPrivateWifiV1Uuid));
        if (!otaPrivateWifiCharacteristic || !otaPrivateWifiCharacteristic->canRead())
            otaPrivateWifiCharacteristic = nullptr;
#endif
        if (capabilities.featureFlags &
            MotDisplayBle::kDisplayOtaSignedManifestV2Feature) {
            remoteSignedManifestRequired = true;
            otaSignedManifestV2Characteristic = service->getCharacteristic(
                BLEUUID(MotDisplayBle::kOtaSignedManifestV2Uuid));
            if (!otaSignedManifestV2Characteristic ||
                !otaSignedManifestV2Characteristic->canRead())
                otaSignedManifestV2Characteristic = nullptr;
        }
        if (!otaManifestCharacteristic || !otaManifestCharacteristic->canNotify() ||
            !otaControlCharacteristic || !otaControlCharacteristic->canWrite() ||
            !otaDataCharacteristic || !otaDataCharacteristic->canRead()) {
            otaManifestCharacteristic = nullptr;
            otaControlCharacteristic = nullptr;
            otaDataCharacteristic = nullptr;
        }
        if (!otaDataV2Characteristic || !otaDataV2Characteristic->canRead())
            otaDataV2Characteristic = nullptr;
        Serial.printf("BLE: OTA characteristics manifest=%s control=%s data=%s dataV2=%s signedV2=%s wifi=%s\n",
                      otaManifestCharacteristic ? "yes" : "no",
                      otaControlCharacteristic ? "yes" : "no",
                      otaDataCharacteristic ? "yes" : "no",
                      otaDataV2Characteristic ? "yes" : "no",
                      otaSignedManifestV2Characteristic ? "yes" : "no",
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
                      otaPrivateWifiCharacteristic ? "dedicated-read" : "no");
#else
                      "no");
#endif
    }
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
    auto *intervalPeer = service->getCharacteristic(BLEUUID(MotDisplayBle::kRecorderIntervalUuid));
    auto *eventMarkPeer = service->getCharacteristic(BLEUUID(MotDisplayBle::kEventMarkUuid));
    auto *eventMarkWriter = service->getCharacteristic(BLEUUID(MotDisplayBle::kEventMarkCommandUuid));
    if (eventMarkWriter && !eventMarkWriter->canWrite()) eventMarkWriter = nullptr;
    if (!eventMarkWriter && eventMarkPeer && eventMarkPeer->canWrite()) eventMarkWriter = eventMarkPeer;
    if (eventMarkPeer && !eventMarkPeer->canRead()) eventMarkPeer = nullptr;
    portENTER_CRITICAL(&eventMarkMux);
    eventMarkCharacteristic = eventMarkPeer;
    eventMarkCommandCharacteristic = eventMarkWriter;
    recorderIntervalPeer = intervalPeer && intervalPeer->canRead() ? intervalPeer : nullptr;
    portEXIT_CRITICAL(&eventMarkMux);
    Serial.printf("BLE: recorder status=%s command=%s\n", eventMarkPeer ? "yes" : "no",
        !eventMarkWriter ? "missing" : eventMarkWriter == eventMarkPeer ? "shared" : "dedicated");
#endif
#ifdef MOT_DISPLAY_SD_EXPORT
    auto *exportPeer = service->getCharacteristic(BLEUUID(MotDisplayBle::kEventExportUuid));
    auto *exportWriter = service->getCharacteristic(BLEUUID(MotDisplayBle::kEventExportRequestUuid));
    sdExportRequestPeer.store(exportWriter && exportWriter->canWrite() ? exportWriter : nullptr);
    auto *fastExport = service->getCharacteristic(BLEUUID(MotDisplayBle::kEventExportFastUuid));
    sdExportFastPeer.store(fastExport && fastExport->canRead() &&
        client->getMTU() >= sizeof(MotDisplayBle::FastEventExportPage) + 1 ? fastExport : nullptr);
    sdExportPeer.store(exportPeer && exportPeer->canRead() && exportPeer->canWrite() ? exportPeer : nullptr);
    auto *requestPeer = service->getCharacteristic(BLEUUID(MotDisplayBle::kSdFileRequestUuid));
    auto *replyPeer = service->getCharacteristic(BLEUUID(MotDisplayBle::kSdFileReplyUuid));
    sdFileRequestPeer.store(requestPeer && requestPeer->canRead() ? requestPeer : nullptr);
    sdFileReplyPeer.store(replyPeer && replyPeer->canWrite() ? replyPeer : nullptr);
#endif
    if (capabilities.featureFlags & MotDisplayBle::kDisplayIdentityV1Feature) {
        displayIdentityCharacteristic = service->getCharacteristic(
            BLEUUID(MotDisplayBle::kDisplayIdentityUuid));
        if (!displayIdentityCharacteristic || !displayIdentityCharacteristic->canWrite()) {
            displayIdentityCharacteristic = nullptr;
        } else if (configuredDisplayTarget[0] && configuredDisplayVersion[0]) {
            MotDisplayBle::DisplayIdentityV1 identity{};
            identity.magic = MotDisplayBle::kMagic;
            identity.version = MotDisplayBle::kProtocolVersion;
            strlcpy(identity.target, configuredDisplayTarget, sizeof(identity.target));
            strlcpy(identity.firmwareVersion, configuredDisplayVersion,
                    sizeof(identity.firmwareVersion));
            MotDisplayBle::seal(identity);
            displayIdentityCharacteristic->writeValue(
                reinterpret_cast<uint8_t *>(&identity), sizeof(identity), true);
            Serial.printf("BLE: reported display identity %s / %s\n",
                          identity.target, identity.firmwareVersion);
        }
    }
    if (telemetryCharacteristic->canRead()) {
        const auto value = telemetryCharacteristic->readValue();
        acceptPacket(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
    }
#ifndef MOT_DISPLAY_PRIVATE_WIFI_OTA
    telemetryCharacteristic->registerForNotify(notificationCallback);
#endif
    // Do not depend on the first periodic notification for the status page.
    // Reading the characteristic once makes Wi-Fi/AWS/AP information
    // available immediately after reconnect, even if CCCD settling delays the
    // first notification.
    {
        const auto value = statusCharacteristic->readValue();
        acceptStatus(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
    }
#ifndef MOT_DISPLAY_PRIVATE_WIFI_OTA
    if (statusCharacteristic->canNotify())
        statusCharacteristic->registerForNotify(statusNotificationCallback);
#endif
    connected = true;
    securityRecoveryAttempted = false;
    if (!boundPeerAddress.length()) {
        boundPeerAddress = targetAddress;
        peerAddressPersistPending = true;
        pairingMode = false;
        Serial.printf("BLE: paired permanently with MOT %s\n", boundPeerAddress.c_str());
    }
    statusText = "MOT VERBUNDEN";
    Serial.println("BLE: MOT telemetry connected and subscribed");
    // Subscribe to the OTA offer only after the required telemetry path is
    // completely usable. The adapter sends the current manifest immediately;
    // doing this earlier can keep the connection worker inside the CCCD write
    // while notifications are already arriving, leaving the UI at VERBINDE.
    BLERemoteCharacteristic *manifestToSubscribe = otaManifestCharacteristic;
    if (manifestToSubscribe && client && client->isConnected()) {
#ifndef MOT_DISPLAY_PRIVATE_WIFI_OTA
        manifestToSubscribe->registerForNotify(otaManifestNotificationCallback);
        Serial.println("BLE: display OTA manifest subscribed");
#else
        MotDisplayBle::DisplayOtaManifestV1 currentManifest{};
        if (readOtaManifest(currentManifest))
            acceptOtaManifest(reinterpret_cast<const uint8_t *>(&currentManifest),
                              sizeof(currentManifest));
        Serial.println("BLE: display OTA manifest polling active");
#endif
    }
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
    if (connected && drivingStatusCharacteristic && drivingStatusCharacteristic->canNotify())
        drivingStatusCharacteristic->registerForNotify(drivingNotificationCallback);
#endif
    return true;
}

void connectWorker(void *)
{
    BLEAdvertisedDevice *target = candidate;
    candidate = nullptr;
    connectPending = false;
    connectToCandidate(target);
    connectWorkerRunning = false;
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
    vTaskDeleteWithCaps(nullptr);
#else
    vTaskDelete(nullptr);
#endif
}

#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
void pollRecorderInterval()
{
    static uint32_t lastPoll = 0, enableSentAt = 0;
    const auto now = millis();
    portENTER_CRITICAL(&eventMarkMux);
    auto *peer = recorderIntervalPeer;
    auto *writer = eventMarkCommandCharacteristic;
    portEXIT_CRITICAL(&eventMarkMux);
    if (!peer || !writer || now - lastPoll < 2000U) return;
    lastPoll = now;
    if (now - enableSentAt >= 8000U) intervalEnableAck.store(0);
    const auto requested = requestedInterval.exchange(0);
    if (requested) {
        MotDisplayBle::RecorderIntervalCommand command{};
        do { command.id = esp_random(); } while (!command.id);
        command.intervalMs = requested & ~kEnableAfterInterval;
        enableSentAt = now;
        intervalEnableAck.store(requested & kEnableAfterInterval ? command.id : 0);
        if (!writer->writeValue(reinterpret_cast<uint8_t *>(&command), sizeof(command), true))
            intervalEnableAck.store(0);
    }
    if (!connected) return;
    const auto value = peer->readValue();
    MotDisplayBle::RecorderIntervalStatus status{};
    if (value.length() != sizeof(status)) return;
    memcpy(&status, value.c_str(), sizeof(status));
    if (!connected || status.version != 1 || !MotDisplayBle::recorderIntervalCode(status.intervalMs)) return;
    recorderInterval.store(status.intervalMs);
    const auto enableAck = intervalEnableAck.exchange(0);
    if (enableAck && status.id == enableAck && status.applied && status.intervalMs == 500)
        motBleClientSetRecorderEnabled(true);
    else if (enableAck && status.id != enableAck)
        intervalEnableAck.store(enableAck);
}

void pollEventMark()
{
    portENTER_CRITICAL(&eventMarkMux);
    auto *peer = eventMarkCharacteristic;
    auto *writer = eventMarkCommandCharacteristic;
    const uint32_t id = eventMarkState == MotEventMarkState::Pending ? eventMarkId : 0;
    const bool firstSend = id && eventMarkSentId != id;
    const uint8_t command = eventMarkCommand;
    if (firstSend) eventMarkSentId = id;
    portEXIT_CRITICAL(&eventMarkMux);
    if (!peer || !writer || !connected) return;
    const auto send = [&] {
        MotDisplayBle::EventMarkV1 request{};
        request.id = id;
        request.result = command;
        if (!writer->writeValue(reinterpret_cast<uint8_t *>(&request), sizeof(request), true))
            Serial.println("BLE: recorder command write failed");
        eventMarkLastSendMs = millis();
    };
    if (firstSend) {
        send();
        return;
    }
    if (millis() - eventMarkLastPollMs < (id ? 120U : 500U)) return;
    const auto value = peer->readValue();
    eventMarkLastPollMs = millis();
    MotDisplayBle::EventMarkV1 ack{};
    if (value.length() == sizeof(ack)) memcpy(&ack, value.c_str(), sizeof(ack));
    if (id && (value.length() != sizeof(ack) || ack.id != id ||
               ack.result == command) && millis() - eventMarkLastSendMs >= 1500U) send();
    if (value.length() != sizeof(ack)) return;
    if (ack.version != 1 || (ack.flags & ~MotDisplayBle::kRecorderEnabledFlag) ||
        ack.recorderPhase > MotDisplayBle::kRecorderSaveFailed)
        return;
#ifdef MOT_DISPLAY_SD_EXPORT
    bool startAutomaticExport = false;
#endif
    portENTER_CRITICAL(&eventMarkMux);
    if ((!ack.id && ack.result == MotDisplayBle::kEventMarkRequest) ||
        ack.result == MotDisplayBle::kEventMarked || ack.result == MotDisplayBle::kEventNotArmed ||
        ack.result == MotDisplayBle::kRecorderSettingApplied || ack.result == MotDisplayBle::kRecorderSettingFailed) {
#ifdef MOT_DISPLAY_SD_EXPORT
        startAutomaticExport = autoSdExport.load() &&
            recorderPhase != MotDisplayBle::kRecorderSaved && ack.recorderPhase == MotDisplayBle::kRecorderSaved;
#endif
        recorderPhase = static_cast<MotDisplayBle::EventRecorderPhase>(ack.recorderPhase);
        recorderEnabled = (ack.flags & MotDisplayBle::kRecorderEnabledFlag) != 0;
        recorderPhaseSeenMs = millis();
    }
    if (id && ack.id == id && eventMarkState == MotEventMarkState::Pending && eventMarkId == id) {
        if (ack.result == MotDisplayBle::kEventMarked)
            eventMarkState = MotEventMarkState::Accepted;
        else if (ack.result == MotDisplayBle::kEventNotArmed)
            eventMarkState = MotEventMarkState::NotArmed;
        else if (ack.result == MotDisplayBle::kRecorderSettingApplied)
            eventMarkState = MotEventMarkState::SettingApplied;
        else if (ack.result == MotDisplayBle::kRecorderSettingFailed)
            eventMarkState = MotEventMarkState::SettingFailed;
    }
    portEXIT_CRITICAL(&eventMarkMux);
#ifdef MOT_DISPLAY_SD_EXPORT
    if (startAutomaticExport) motBleClientStartSdExport();
#endif
}
#endif
void pollWorker(void *)
{
    Serial.println("BLE: background polling worker active");
    while (connected) {
        if (otaRunning) {
            delay(20);
            continue;
        }
        const uint32_t now = millis();
        pollIoActive = true;
        bool bulkSdExport = false;
#ifdef MOT_DISPLAY_SD_EXPORT
        pollSdExport();
        if (sdExportFastPeer.load() && connected) pollSdExport();
        pollSdFiles();
        bulkSdExport = sdExportFastPeer.load() && sdExportState.load() == MotSdExportState::Writing;
#endif
#ifdef MOT_DISPLAY_EVENTLOG_BENCH
        pollEventMark();
        if (!bulkSdExport && connected) pollRecorderInterval();
#endif
        portENTER_CRITICAL(&packetMux);
        const uint32_t drivingNotificationMs = lastDrivingNotificationMs;
        portEXIT_CRITICAL(&packetMux);
        if (drivingStatusCharacteristic && now - lastDrivingPollMs >= kDrivingPollIntervalMs &&
            (!drivingNotificationMs ||
             now - drivingNotificationMs >= kDrivingNotificationFallbackMs)) {
            lastDrivingPollMs = now;
            const auto value = drivingStatusCharacteristic->readValue();
            acceptDriving(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (now - lastBasePollMs >= 500U && telemetryCharacteristic) {
            lastBasePollMs = now;
            const auto value = telemetryCharacteristic->readValue();
            acceptPacket(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        uint32_t statusPollMs = 1000U;
#ifdef MOT_DISPLAY_SD_EXPORT
        const uint32_t sdSeen = sdFileLastSeenMs.load();
        if (sdSeen && millis() - sdSeen < 3000U) statusPollMs = 150U;
#endif
        if (connected && now - lastStatusPollMs >= statusPollMs && statusCharacteristic) {
            lastStatusPollMs = now;
            const auto value = statusCharacteristic->readValue();
            acceptStatus(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (connected && !bulkSdExport && now - lastManifestPollMs >= 5000U) {
            lastManifestPollMs = now;
            MotDisplayBle::DisplayOtaManifestV1 currentManifest{};
            if (otaManifestCharacteristic && readOtaManifest(currentManifest)) {
                acceptOtaManifest(reinterpret_cast<const uint8_t *>(&currentManifest),
                                  sizeof(currentManifest));
                char offeredVersion[MotDisplayBle::kOtaVersionBytes]{};
                if (readOtaOfferedVersion(offeredVersion, sizeof(offeredVersion)) &&
                    MotDisplayBle::displayTargetHash(offeredVersion) ==
                        currentManifest.firmwareVersionHash) {
                    portENTER_CRITICAL(&packetMux);
                    strlcpy(latestOtaOfferedVersion, offeredVersion,
                            sizeof(latestOtaOfferedVersion));
                    portEXIT_CRITICAL(&packetMux);
                }
            }
        }
        if (connected && extendedTelemetryCharacteristic &&
            now - lastExtendedPollMs >= (bulkSdExport ? 2500U : 750U)) {
            lastExtendedPollMs = now;
            const auto value = extendedTelemetryCharacteristic->readValue();
            acceptExtended(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (connected && now - lastOptionalPollMs >= (bulkSdExport ? 2000U : kOptionalPollIntervalMs)) {
            lastOptionalPollMs = now;
            BLERemoteCharacteristic *characteristic = nullptr;
            void (*accept)(const uint8_t *, size_t) = nullptr;
            switch (optionalPollIndex++ % kOptionalPollSlots) {
                case 0: characteristic = presentationConfigCharacteristic;
                        accept = acceptPresentationConfig; break;
                case 1: characteristic = chargeSummaryCharacteristic;
                        accept = acceptChargeSummary; break;
                case 2: characteristic = journeyAltitudeCharacteristic;
                        accept = acceptJourneyAltitude; break;
                case 3: characteristic = locationCharacteristic;
                        accept = acceptLocation; break;
                case 4:
                    if (now - lastBoardNetworkPollMs >= kSensorPollIntervalMs) {
                        lastBoardNetworkPollMs = now;
                        characteristic = vehicleBoardNetworkCharacteristic;
                        accept = acceptVehicleBoardNetwork;
                    }
                    break;
                case 5:
                    if (now - lastBoardTemperaturePollMs >= kSensorPollIntervalMs) {
                        lastBoardTemperaturePollMs = now;
                        characteristic = vehicleBoardTemperatureCharacteristic;
                        accept = acceptVehicleBoardTemperature;
                    }
                    break;
                case 6:
                    portENTER_CRITICAL(&packetMux);
                    if (!latestSoftwareVersionsMs ||
                        (latestSoftwareVersions.flags & kAllVehicleVersionFlags) != kAllVehicleVersionFlags) {
                        characteristic = softwareVersionsCharacteristic;
                        accept = acceptSoftwareVersions;
                    }
                    portEXIT_CRITICAL(&packetMux);
                    break;
                case 8: characteristic = vehicleIna226VoltageCharacteristic;
                        accept = acceptVehicleIna226; break;
                default: characteristic = rangeEstimateCharacteristic;
                         accept = acceptRangeEstimate; break;
            }
            if (characteristic && accept) {
                const auto value = characteristic->readValue();
                accept(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
            }
        }
        pollIoActive = false;
        delay(20);
    }
    pollIoActive = false;
#ifdef MOT_DISPLAY_SD_EXPORT
    if (sdExportState.load() == MotSdExportState::Writing) finishSdExport(MotSdExportState::Failed);
#endif
    pollWorkerRunning = false;
    vTaskDeleteWithCaps(nullptr);
}
#endif
}  // namespace

#ifdef MOT_DISPLAY_SD_EXPORT
void motBleClientStartSdExport()
{
    if (sdCleaningUp.load() || sdExportState.load() == MotSdExportState::Writing) return;
    if (connected && sdExportPeer.load() && !otaRunning) {
        sdCanceled.store(false);
        sdFailure("none");
        sdReadBackBytes.store(0);
        const auto now = millis();
        sdStartedAt.store(now);
        sdProgressAt.store(now);
        sdExportState.store(MotSdExportState::Writing);
    } else {
        sdFaultAt.store(millis());
        sdExportState.store(MotSdExportState::Failed);
    }
}
MotSdExportState motBleClientSdExportState()
{
    return sdCanceled.load() ? MotSdExportState::Failed : sdExportState.load();
}
void motBleClientSetAutoSdExport(bool enabled) { autoSdExport.store(enabled); }
void motBleClientProbeSdAtStartup()
{
    const bool mounted = mountEventSd();
    if (mounted) {
        uint64_t total = 0, free = 0;
        if (sdSpace(total, free))
            Serial.printf("Recorder SD: mounted, free=%llu of %llu bytes\n",
                static_cast<unsigned long long>(free), static_cast<unsigned long long>(total));
        else Serial.println("Recorder SD: mounted, capacity unavailable");
    } else Serial.println("Recorder SD: card unavailable");
    unmountEventSd(mounted);
}
bool motBleClientSdExportFaultVisible()
{
    const auto fault = sdFaultAt.load();
    return fault && millis() - fault < 90000U;
}
#endif

#ifdef MOT_DISPLAY_EVENTLOG_BENCH
static void sendRecorderCommand(uint8_t command)
{
    portENTER_CRITICAL(&eventMarkMux);
    if (eventMarkState != MotEventMarkState::Pending) {
        eventMarkStartedMs = millis();
        if (!connected || !eventMarkCharacteristic || !eventMarkCommandCharacteristic || otaRunning) {
            eventMarkState = MotEventMarkState::Unavailable;
        } else {
            do { eventMarkId = esp_random(); } while (!eventMarkId || eventMarkId == eventMarkSentId);
            eventMarkCommand = command;
            eventMarkState = MotEventMarkState::Pending;
        }
    }
    portEXIT_CRITICAL(&eventMarkMux);
}

void motBleClientMarkEvent() { sendRecorderCommand(MotDisplayBle::kEventMarkRequest); }

void motBleClientSetRecorderEnabled(bool enabled)
{
    sendRecorderCommand(enabled ? MotDisplayBle::kRecorderEnableRequest
                                : MotDisplayBle::kRecorderDisableRequest);
}

#ifdef MOT_DISPLAY_S3_185C
MotRecorderLink motBleClientRecorderLink()
{
    if (!connected) return MotRecorderLink::Disconnected;
    portENTER_CRITICAL(&eventMarkMux);
    const bool supported = eventMarkCharacteristic && eventMarkCommandCharacteristic;
    portEXIT_CRITICAL(&eventMarkMux);
    return supported ? MotRecorderLink::Available : MotRecorderLink::Unsupported;
}
#endif

const char *motBleClientRecorderIntervalLabel()
{
    const char *labels[] = {"--", "0.5 s", "1 s", "5 s", "10 s"};
    return labels[MotDisplayBle::recorderIntervalCode(recorderInterval.load())];
}

void motBleClientCycleRecorderInterval()
{
    const auto code = MotDisplayBle::recorderIntervalCode(recorderInterval.load());
    if (!connected || !code) return;
    uint16_t empty = 0;
    requestedInterval.compare_exchange_strong(
        empty, MotDisplayBle::kRecorderIntervals[code % MotDisplayBle::kRecorderIntervalCount]);
}

void motBleClientCycleRecorderMode()
{
    bool enabled = false;
    if (!connected || !motBleClientRecorderSetting(enabled) || intervalEnableAck.load() ||
        requestedInterval.load() || motBleClientEventMarkState() == MotEventMarkState::Pending) return;
    const auto phase = motBleClientRecorderPhase();
    if (phase == MotDisplayBle::kRecorderCapturing || phase == MotDisplayBle::kRecorderSaving) return;
    const auto code = MotDisplayBle::recorderIntervalCode(recorderInterval.load());
    if (!code || (!enabled && code == 1)) motBleClientSetRecorderEnabled(!enabled);
    else if (!enabled) requestedInterval.store(500 | kEnableAfterInterval);
    else if (code == MotDisplayBle::kRecorderIntervalCount) motBleClientSetRecorderEnabled(false);
    else motBleClientCycleRecorderInterval();
}

bool motBleClientRecorderSetting(bool &enabled)
{
    portENTER_CRITICAL(&eventMarkMux);
    const bool valid = recorderPhaseSeenMs && millis() - recorderPhaseSeenMs <= 10000U;
    enabled = valid && recorderEnabled;
    portEXIT_CRITICAL(&eventMarkMux);
    return valid;
}

MotEventMarkState motBleClientEventMarkState()
{
    portENTER_CRITICAL(&eventMarkMux);
    if (eventMarkState == MotEventMarkState::Pending && millis() - eventMarkStartedMs > 12000U)
        eventMarkState = MotEventMarkState::TimedOut;
    const auto state = eventMarkState;
    portEXIT_CRITICAL(&eventMarkMux);
    return state;
}

MotDisplayBle::EventRecorderPhase motBleClientRecorderPhase()
{
    portENTER_CRITICAL(&eventMarkMux);
    const auto phase = recorderPhaseSeenMs && millis() - recorderPhaseSeenMs <= 10000U
        ? recorderPhase : MotDisplayBle::kRecorderIdle;
    portEXIT_CRITICAL(&eventMarkMux);
    return phase;
}
#endif

bool motBleClientResumePrivateWifiOtaIfPending()
{
#if defined(MOT_DISPLAY_PRIVATE_WIFI_OTA) && \
    defined(MOT_DISPLAY_PRIVATE_WIFI_OTA_RESTART_HANDOFF)
    if (!privateWifiHandoffValid(privateWifiHandoff)) {
        // Cold boots and interrupted/corrupt handoffs must never inherit an
        // accidental RTC marker.
        privateWifiHandoff.magic = 0;
        return false;
    }

    const PrivateWifiOtaHandoff handoff = privateWifiHandoff;
    // Consume before touching WiFi or flash. Any failure restarts into normal
    // BLE operation instead of creating an OTA reboot loop.
    privateWifiHandoff.magic = 0;
    bleReleasedForWifiOta = true;
    otaRunning = true;
    otaProgress = 0;
    otaStatusText = "UPDATE VIA PRIVAT-WLAN";
    Serial.printf(
        "Display private WiFi OTA: early clean-boot resume image=%lu\n",
        static_cast<unsigned long>(handoff.manifest.imageSize));

    const bool ok = runPrivateWifiOta(
        handoff.manifest, handoff.signedRelease, handoff.grant);
    otaRunning = false;
    if (ok) {
        otaProgress = 100;
        otaStatusText = "UPDATE OK - NEUSTART";
        delay(500);
        ESP.restart();
    }
    delay(3000);
    ESP.restart();
    return true;
#else
    return false;
#endif
}

void motBleClientSetup()
{
#if defined(MOT_DISPLAY_PRIVATE_WIFI_OTA) && \
    defined(MOT_DISPLAY_PRIVATE_WIFI_OTA_RESTART_HANDOFF)
    // Fallback for display targets that do not invoke the early preflight.
    if (motBleClientResumePrivateWifiOtaIfPending()) return;
#endif
    preferences.begin(kPreferencesNamespace, false);
    boundPeerAddress = preferences.getString(kPeerAddressKey, "");
    pairingMode = !boundPeerAddress.length();
    pairingDeadlineMs = millis() + kInitialPairingWindowMs;
    BLEDevice::init("MOT Display");
#if defined(CONFIG_NIMBLE_ENABLED) && defined(MOT_DISPLAY_PRIVATE_WIFI_OTA)
    // PRE45 evolves an already bonded adapter service. Force live discovery
    // so NimBLE cannot hide newly added OTA characteristics behind a stale,
    // persistent GATT cache.
    ble_hs_cfg.gatt_use_cache = 0;
    Serial.println("BLE: persistent GATT cache disabled for PRE45 discovery");
#endif
    const esp_err_t mtuResult = BLEDevice::setMTU(517);
    Serial.printf("BLE: preferred MTU=517 rc=%d\n", static_cast<int>(mtuResult));
    BLESecurity *security = new BLESecurity();
    security->setCapability(ESP_IO_CAP_NONE);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    security->setAuthenticationMode(true, false, true);
#else
    security->setAuthenticationMode(ESP_LE_AUTH_REQ_SC_BOND);
    BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT);
#endif
    BLEScan *scanner = BLEDevice::getScan();
    scanner->setAdvertisedDeviceCallbacks(new ScanCallbacks());
    scanner->setInterval(160);
    scanner->setWindow(80);
    scanner->setActiveScan(true);
    lastScanMs = millis() - kScanRetryMs;
    statusText = pairingMode ? "KOPPELBEREIT" : "SUCHE GEKOPPELTES MOT";
}

void motBleClientSetIdentity(const char *target, const char *firmwareVersion)
{
    strlcpy(configuredDisplayTarget, target ? target : "",
            sizeof(configuredDisplayTarget));
    strlcpy(configuredDisplayVersion, firmwareVersion ? firmwareVersion : "",
            sizeof(configuredDisplayVersion));
}

void motBleClientLoop()
{
#ifdef MOT_DISPLAY_SD_EXPORT
    if (sdExportState.load() == MotSdExportState::Writing &&
        static_cast<int32_t>(millis() - sdProgressAt.load()) >= static_cast<int32_t>(kSdIdleTimeoutMs) &&
        !sdCanceled.exchange(true)) {
        if (sdExportState.load() == MotSdExportState::Writing) {
            sdFaultAt.store(millis());
            Serial.println("SD export: no progress, resetting BLE connection");
            if (client && client->isConnected()) client->disconnect();
        } else {
            sdCanceled.store(false);
        }
    }
#endif
    // Private-WiFi OTA permanently releases the BLE controller for this boot.
    // The OTA worker owns the remaining lifecycle until success or restart.
    if (bleReleasedForWifiOta) return;
    if (peerAddressPersistPending && !connectWorkerRunning) {
        peerAddressPersistPending = false;
        preferences.putString(kPeerAddressKey, boundPeerAddress);
        Serial.println("BLE: paired MOT address persisted on main task");
    }
    // A failed security attempt can still have NimBLE GATT callbacks in flight.
    // Clearing its bond store and immediately reusing the client corrupts the
    // descriptor-discovery state on the S3. Wait for the worker and disconnect
    // callback, then restart with a clean controller state.
    if (securityResetPending && !connected && !connectWorkerRunning) {
        clearStoredBonds();
        securityResetPending = false;
        Serial.println("BLE: bond store cleared; restarting BLE stack cleanly");
        delay(100);
        ESP.restart();
    }
    if (forgetPairingPending && !connected && !connectWorkerRunning) {
        portENTER_CRITICAL(&packetMux);
        lastVehicleIna226StartMv = 0;
        portEXIT_CRITICAL(&packetMux);
        clearStoredBonds();
        preferences.remove(kPeerAddressKey);
        boundPeerAddress = "";
        pairingMode = true;
        pairingDeadlineMs = millis() + kInitialPairingWindowMs;
        lastScanMs = millis() - kScanRetryMs;
        statusText = "KOPPELBEREIT";
        forgetPairingPending = false;
        Serial.println("BLE: fixed MOT assignment cleared; pairing window opened");
        return;
    }
    if (connectPending && !connectWorkerRunning) {
        connectWorkerRunning = true;
        // Service/descriptor discovery allocates from the same internal heap.
        // Descriptor discovery allocates several short-lived BLE semaphores
        // from internal RAM. The 1.85C has PSRAM, so keep the temporary worker
        // stack there and reserve internal RAM for the GATT/CCCD objects.
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
        BaseType_t started = xTaskCreateWithCaps(
            connectWorker, "mot-ble-connect", 8192, nullptr, 1, nullptr,
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        BaseType_t started = xTaskCreate(
            connectWorker, "mot-ble-connect", 8192, nullptr, 1, nullptr);
#endif
        if (started != pdPASS) {
            connectWorkerRunning = false;
            connectPending = false;
            delete candidate;
            candidate = nullptr;
            statusText = "BLE WORKER FEHLER";
            Serial.println("BLE: connection worker could not start");
        }
        return;
    }
    if (connected && !connectWorkerRunning && !otaRunning) {
        const uint32_t now = millis();
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
        (void)now;
        if (!pollWorkerRunning) {
            pollWorkerRunning = true;
#ifdef MOT_DISPLAY_SD_EXPORT
            // The fast GATT reply and the SD filesystem share this worker stack.
            constexpr uint32_t stackBytes = 8192;
#else
            constexpr uint32_t stackBytes = 4096;
#endif
            if (xTaskCreateWithCaps(pollWorker, "mot-ble-poll", stackBytes, nullptr, 1, nullptr,
                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
                pollWorkerRunning = false;
                Serial.println("BLE: background polling worker could not start");
            }
        }
#else
        if (extendedTelemetryCharacteristic && now - lastExtendedPollMs >= 750U) {
            lastExtendedPollMs = now;
            const auto value = extendedTelemetryCharacteristic->readValue();
            acceptExtended(reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
        }
        if (now - lastOptionalPollMs >= kOptionalPollIntervalMs) {
            lastOptionalPollMs = now;
            switch (optionalPollIndex++ % kOptionalPollSlots) {
                case 0:
                    if (presentationConfigCharacteristic) {
                        const auto value = presentationConfigCharacteristic->readValue();
                        acceptPresentationConfig(
                            reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
                    }
                    break;
                case 1:
                    if (chargeSummaryCharacteristic) {
                        const auto value = chargeSummaryCharacteristic->readValue();
                        acceptChargeSummary(reinterpret_cast<const uint8_t *>(value.c_str()),
                                            value.length());
                    }
                    break;
                case 2:
                    if (journeyAltitudeCharacteristic) {
                        const auto value = journeyAltitudeCharacteristic->readValue();
                        acceptJourneyAltitude(reinterpret_cast<const uint8_t *>(value.c_str()),
                                              value.length());
                    }
                    break;
                case 3:
                    if (locationCharacteristic) {
                        const auto value = locationCharacteristic->readValue();
                        acceptLocation(reinterpret_cast<const uint8_t *>(value.c_str()),
                                       value.length());
                    }
                    break;
                case 4:
                    if (vehicleBoardNetworkCharacteristic) {
                        const auto value = vehicleBoardNetworkCharacteristic->readValue();
                        acceptVehicleBoardNetwork(
                            reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
                    }
                    break;
                case 5:
                    if (vehicleBoardTemperatureCharacteristic) {
                        const auto value = vehicleBoardTemperatureCharacteristic->readValue();
                        acceptVehicleBoardTemperature(
                            reinterpret_cast<const uint8_t *>(value.c_str()), value.length());
                    }
                    break;
                case 6:
                    if (softwareVersionsCharacteristic) {
                        const auto value = softwareVersionsCharacteristic->readValue();
                        acceptSoftwareVersions(reinterpret_cast<const uint8_t *>(value.c_str()),
                                               value.length());
                    }
                    break;
                default:
                    if (rangeEstimateCharacteristic) {
                        const auto value = rangeEstimateCharacteristic->readValue();
                        acceptRangeEstimate(reinterpret_cast<const uint8_t *>(value.c_str()),
                                            value.length());
                    }
                    break;
                case 8:
                    if (vehicleIna226VoltageCharacteristic) {
                        const auto value = vehicleIna226VoltageCharacteristic->readValue();
                        acceptVehicleIna226(reinterpret_cast<const uint8_t *>(value.c_str()),
                                            value.length());
                    }
                    break;
            }
        }
#endif
    }
    if (!connected && !connectWorkerRunning && !scanRunning &&
        millis() - lastScanMs >= kScanRetryMs) startScan();
}

bool motBleClientLatest(MotDisplayBle::TelemetryV1 &packet, uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestPacket;
    receivedMs = latestPacketMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= kPacketStaleMs && MotDisplayBle::valid(packet);
}

bool motBleClientLatestStatus(MotDisplayBle::StatusV1 &packet, uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestStatus;
    receivedMs = latestStatusMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= 3500U && MotDisplayBle::valid(packet);
}

bool motBleClientLatestExtended(MotDisplayBle::ExtendedTelemetryV1 &packet, uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestExtended;
    receivedMs = latestExtendedMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= 2500U && MotDisplayBle::valid(packet);
}

bool motBleClientLatestDriving(MotDisplayBle::DrivingStatusV1 &packet, uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestDriving;
    receivedMs = latestDrivingMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= 2500U && MotDisplayBle::valid(packet);
}

bool motBleClientLatestChargeSummary(MotDisplayBle::ChargeSummaryV1 &packet,
                                     uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestChargeSummary;
    receivedMs = latestChargeSummaryMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= kOptionalRecordFreshMs && MotDisplayBle::valid(packet);
}

bool motBleClientLatestJourneyAltitude(MotDisplayBle::JourneyAltitudeV1 &packet,
                                       uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestJourneyAltitude;
    receivedMs = latestJourneyAltitudeMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= kOptionalRecordFreshMs && MotDisplayBle::valid(packet);
}

bool motBleClientLatestLocation(MotDisplayBle::LocationV1 &packet,
                                uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestLocation;
    receivedMs = latestLocationMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= kOptionalRecordFreshMs && MotDisplayBle::valid(packet);
}

bool motBleClientLatestPresentationConfig(MotDisplayBle::PresentationConfigV1 &packet,
                                          uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestPresentationConfig;
    receivedMs = latestPresentationConfigMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return MotDisplayBle::valid(packet);
}

bool motBleClientLatestVehicleBoardNetwork(MotDisplayBle::VehicleBoardNetworkV1 &packet,
                                           uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestVehicleBoardNetwork;
    receivedMs = latestVehicleBoardNetworkMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
    constexpr uint32_t freshMs = kSensorRecordFreshMs;
#else
    constexpr uint32_t freshMs = kOptionalRecordFreshMs;
#endif
    return receivedAgeMs <= freshMs && MotDisplayBle::valid(packet) &&
        packet.historyCount <= MotDisplayBle::kBoardVoltageHistorySamples;
}

uint16_t motBleClientStartMillivolts(bool &low)
{
    portENTER_CRITICAL(&packetMux);
    const uint16_t mv = vehicleIna226StartMv;
    low = vehicleIna226StartLow;
    portEXIT_CRITICAL(&packetMux);
    return mv;
}

uint16_t motBleClientStartInfoMillivolts(bool &low, bool &stale)
{
    portENTER_CRITICAL(&packetMux);
    const uint16_t mv = lastVehicleIna226StartMv;
    stale = mv != 0 && vehicleIna226StartMv == 0;
    low = !stale && vehicleIna226StartLow;
    portEXIT_CRITICAL(&packetMux);
    return mv;
}

uint16_t motBleClientVehicleMillivolts()
{
    portENTER_CRITICAL(&packetMux);
    const uint16_t mv = vehicleIna226Mv;
    const uint32_t at = vehicleIna226At;
    portEXIT_CRITICAL(&packetMux);
    return millis() - at <= 12000U ? mv : 0;
}

bool motBleClientLatestVehicleBoardTemperature(
    MotDisplayBle::VehicleBoardTemperatureV1 &packet, uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestVehicleBoardTemperature;
    receivedMs = latestVehicleBoardTemperatureMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
    constexpr uint32_t freshMs = kSensorRecordFreshMs;
#else
    constexpr uint32_t freshMs = kOptionalRecordFreshMs;
#endif
    return receivedAgeMs <= freshMs && MotDisplayBle::valid(packet);
}

bool motBleClientLatestSoftwareVersions(MotDisplayBle::SoftwareVersionsV1 &packet,
                                       uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestSoftwareVersions;
    if (connected) receivedMs = latestSoftwareVersionsMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    // ECU firmware identifiers are static during a connection. A slow polling
    // round must not hide them. The next valid packet replaces this snapshot.
    return MotDisplayBle::valid(packet);
}

String motBleClientAdapterFirmwareVersion()
{
    char version[MotDisplayBle::kAdapterFirmwareVersionBytes]{};
    portENTER_CRITICAL(&packetMux);
    if (connected) memcpy(version, adapterFirmwareVersion, sizeof(version));
    portEXIT_CRITICAL(&packetMux);
    return String(version);
}

bool motBleClientLatestRangeEstimate(MotDisplayBle::RangeEstimateV1 &packet,
                                     uint32_t &receivedAgeMs)
{
    uint32_t receivedMs = 0;
    portENTER_CRITICAL(&packetMux);
    packet = latestRangeEstimate;
    receivedMs = latestRangeEstimateMs;
    portEXIT_CRITICAL(&packetMux);
    if (!receivedMs) return false;
    receivedAgeMs = millis() - receivedMs;
    return receivedAgeMs <= kOptionalRecordFreshMs && MotDisplayBle::valid(packet) &&
        packet.targetSocPercent <= 50 && packet.confidencePercent <= 100;
}

bool motBleClientWritePresentationConfig(uint8_t language, uint8_t unitSystem)
{
    if (!connected || !presentationConfigCharacteristic || language > 3 || unitSystem > 1)
        return false;
    MotDisplayBle::PresentationConfigV1 packet{};
    packet.magic = MotDisplayBle::kMagic;
    packet.version = MotDisplayBle::kProtocolVersion;
    packet.language = language;
    packet.unitSystem = unitSystem;
    MotDisplayBle::seal(packet);
    presentationConfigCharacteristic->writeValue(
        reinterpret_cast<uint8_t *>(&packet), sizeof(packet), true);
    return true;
}

bool motBleClientOtaAvailable(const char *target, const char *currentVersion,
                              String *offeredVersion)
{
    if (otaRunning || !target || !currentVersion || !otaControlCharacteristic ||
        !otaDataCharacteristic) return false;
    MotDisplayBle::DisplayOtaManifestV1 manifest{};
    bool manifestValid = false;
    portENTER_CRITICAL(&packetMux);
    manifest = latestOtaManifest;
    manifestValid = latestOtaManifestValid;
    portEXIT_CRITICAL(&packetMux);
    if (!manifestValid || MotDisplayBle::displayTargetHash(target) != manifest.targetHash ||
        MotDisplayBle::displayTargetHash(currentVersion) == manifest.firmwareVersionHash)
        return false;
    if (offeredVersion) {
        char version[MotDisplayBle::kOtaVersionBytes]{};
        portENTER_CRITICAL(&packetMux);
        strlcpy(version, latestOtaOfferedVersion, sizeof(version));
        portEXIT_CRITICAL(&packetMux);
        *offeredVersion = version[0] ? version : "UPDATE";
    }
    return true;
}

bool motBleClientStartOta(const char *target, const char *currentVersion)
{
    if (!motBleClientOtaAvailable(target, currentVersion) || otaRunning) return false;
    otaRequestedTarget = target;
    otaCurrentVersion = currentVersion;
    otaProgress = 0;
    otaStatusText = "UPDATE STARTET";
    otaRunning = true;
#ifdef MOT_DISPLAY_PRIVATE_WIFI_OTA
    const uint32_t pollWaitStartedMs = millis();
    while (pollIoActive && millis() - pollWaitStartedMs < 2000U) delay(10);
    if (pollIoActive) {
        otaRunning = false;
        otaStatusText = "BLE POLLING AKTIV";
        return false;
    }
#endif
    // The worker's largest local records are the bounded BLE chunks and the
    // compact signed manifest. 8 KiB leaves sufficient room for mbedTLS while
    // avoiding a start failure when the discovered GATT database is resident.
    if (xTaskCreate(otaWorker, "mot-display-ota", 8192, nullptr, 1, nullptr) != pdPASS) {
        otaRunning = false;
        otaStatusText = "UPDATE TASK FEHLER";
        return false;
    }
    return true;
}

bool motBleClientOtaRunning() { return otaRunning; }
uint8_t motBleClientOtaProgress() { return otaProgress; }
const char *motBleClientOtaStatus() { return otaStatusText; }

const char *motBleClientStatus()
{
    return statusText;
}

bool motBleClientIsBound()
{
    return boundPeerAddress.length() > 0;
}

void motBleClientForgetPairing()
{
    if (forgetPairingPending) return;
    forgetPairingPending = true;
    statusText = "KOPPLUNG WIRD GELOESCHT";
    // Disconnect first and clear the controller bond only from the normal loop
    // after the asynchronous disconnect callback has released all GATT state.
    // Clearing both concurrently can destabilize Bluedroid on the S3.
    if (client && client->isConnected()) client->disconnect();
}
