#include "c6_remote_ota.h"

#ifdef MOT_REMOTE_OTA_ENABLED

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>

#include <MotAwsIot.h>

#include "system/version.h"
#include "c6_display_ble.h"
#include "c6_status_led.h"

namespace {
constexpr const char *kTarget = "mot-c6-n16";
constexpr const char *kBoard = "nanoESP32-C6-N16";
constexpr const char *kChip = "ESP32-C6";
constexpr uint32_t kFlashSize = 16777216U;
struct DisplayReleaseContract {
    const char *target;
    const char *board;
    const char *chip;
    uint32_t flashSize;
    const char *partitionSchema;
};
constexpr DisplayReleaseContract kDisplayReleaseContracts[] = {
    {
        "waveshare-esp32-s3-touch-lcd-185c-v2",
        "waveshare-esp32-s3-touch-lcd-185c",
        "ESP32-S3", 16777216U, "esp32-s3-default-16mb-v1",
    },
    {
        "lilygo-t-display-s3-long", "lilygo-t-display-s3-long",
        "ESP32-S3", 16777216U, "lilygo-s3-long-default-16mb-v1",
    },
};

const DisplayReleaseContract *displayReleaseContract(const char *target)
{
    for (const auto &contract : kDisplayReleaseContracts) {
        if (strcmp(target, contract.target) == 0) return &contract;
    }
    return nullptr;
}
constexpr const char *kDisplayStageDirectory = "/remote-ota";
constexpr const char *kDisplayStageTemporaryPath = "/remote-ota/display.bin.tmp";
constexpr const char *kDisplayStagePath = "/remote-ota/display.bin";
constexpr const char *kPartitionSchema = "mot-c6-n16-ab-5m-v1";
constexpr const char *kSigningKeyId = "mot-remote-ota-p256-v1";
constexpr const char kSigningPublicKey[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEMWhKe/WQGZbVfkFfB7/r+uvUdkzt\n"
    "7Ch0mNkhn7z+XRirArpnfKfS3dmPv1WBHTvRVBWfFH+G8s7aFFbu9pYw3w==\n"
    "-----END PUBLIC KEY-----\n";
constexpr uint32_t kRequestRetryMs = 30000;
constexpr uint32_t kJobResponseWaitMs = 3000;
constexpr uint8_t kTransferAttempts = 3;
constexpr uint32_t kBootValidationStableMs = 10000;
constexpr uint32_t kDisplayIdentityWaitMs = 60000;
constexpr uint32_t kDisplayCompletionTimeoutMs = 25U * 60U * 1000U;
constexpr const char *kPreferencesNamespace = "motota";
#if defined(MOT_REMOTE_OTA_TRANSFER_RESET_TEST) || \
    defined(MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST)
constexpr const char *kTransferTestPreferencesNamespace = "mototatest";
#endif
#ifdef MOT_REMOTE_OTA_TRANSFER_RESET_TEST
constexpr uint32_t kTransferResetAfterBytes = 262144;
#endif

String thingName;
String jobsPrefix;
String state = "disabled";
String lastJobId;
String lastReason;
bool subscribed = false;
bool wasConnected = false;
uint32_t lastRequestMs = 0;
bool downloadPending = false;
bool stagePending = false;
bool activatePending = false;
bool displayStagePending = false;
bool displayIdentityPending = false;
bool displayCompletionPending = false;
volatile bool transferInProgress = false;
bool reportPending = false;
bool clearActivationAfterReport = false;
bool bootValidationPending = false;
uint32_t bootValidationConnectedSinceMs = 0;
bool runtimeEnabled = true;
uint8_t immediateJobsDisconnects = 0;
String pendingJobId;
String pendingUrl;
String pendingSha256;
String pendingVersion;
String pendingTarget;
String pendingPredecessor;
String pendingSigningKeyId;
String pendingSignature;
uint32_t pendingSize = 0;
uint32_t displayIdentityWaitStartedMs = 0;
uint32_t displayCompletionStartedMs = 0;
String pendingReportStatus;
String pendingReportReason;
uint32_t lastTransferBytes = 0;

void clearDisplayUpdateTransport(bool removeArtifact)
{
    displayIdentityPending = false;
    displayCompletionPending = false;
    displayIdentityWaitStartedMs = 0;
    displayCompletionStartedMs = 0;
    c6DisplayBleClearRemoteOtaOffer();
    if (removeArtifact && LittleFS.begin(false)) {
        LittleFS.remove(kDisplayStageTemporaryPath);
        LittleFS.remove(kDisplayStagePath);
    }
}

const char *pendingDisplayIdentityFailure(
    const C6DisplayIdentitySnapshot &identity)
{
    if (!identity.valid) return "display_identity_unavailable";
    if (pendingTarget != identity.target) return "display_target_mismatch";
    if (pendingVersion == identity.firmwareVersion) return nullptr;
    if (pendingPredecessor != identity.firmwareVersion)
        return "predecessor_mismatch";
    return nullptr;
}

bool publishPendingDisplayOffer()
{
    if (!c6DisplayBleSetRemoteOtaOffer(
            kDisplayStagePath, pendingTarget.c_str(),
            pendingPredecessor.c_str(), pendingVersion.c_str(),
            pendingSize, pendingSha256.c_str(),
            pendingSigningKeyId.c_str(), pendingSignature.c_str()))
        return false;
    displayIdentityPending = false;
    displayIdentityWaitStartedMs = 0;
    displayCompletionPending = true;
    displayCompletionStartedMs = millis();
    return true;
}

#ifdef MOT_REMOTE_OTA_TRANSFER_RESET_TEST
bool transferResetAlreadyTriggered()
{
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, true)) return false;
    const bool triggered = preferences.getBool("reset17", false);
    preferences.end();
    return triggered;
}

void triggerOneShotTransferReset(uint32_t received)
{
    if (received < kTransferResetAfterBytes || transferResetAlreadyTriggered()) return;
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, false)) return;
    const bool saved = preferences.putBool("reset17", true) == 1;
    preferences.end();
    if (!saved) return;
    Serial.printf(
        "Remote OTA interruption test: restarting after %lu staged bytes\n",
        static_cast<unsigned long>(received));
    delay(250);
    ESP.restart();
}

void clearTransferResetMarker()
{
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, false)) return;
    preferences.clear();
    preferences.end();
}
#endif

#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
bool confirmationResetAlreadyTriggered()
{
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, true)) {
        Serial.println("Remote OTA interruption test: marker read open failed");
        return false;
    }
    const bool triggered = preferences.getBool("reset22", false);
    preferences.end();
    return triggered;
}

bool confirmationResetWasArmed()
{
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, true)) return false;
    const bool armed = preferences.getBool("armed22", false);
    preferences.end();
    return armed;
}

bool armConfirmationReset()
{
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, false)) return false;
    preferences.clear();
    const bool saved = preferences.putBool("armed22", true) == 1;
    preferences.end();
    Serial.printf("Remote OTA interruption test: confirmation reset armed=%s\n",
                  saved ? "yes" : "no");
    return saved;
}

bool triggerOneShotConfirmationReset()
{
    if (confirmationResetAlreadyTriggered()) return true;
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, false)) {
        Serial.println("Remote OTA interruption test: marker write open failed");
        return false;
    }
    const bool armed = preferences.getBool("armed22", false);
    const bool saved = armed && preferences.putBool("reset22", true) == 1;
    preferences.end();
    if (!saved) {
        Serial.printf(
            "Remote OTA interruption test: reset blocked armed=%s saved=no\n",
            armed ? "yes" : "no");
        return false;
    }
    Serial.println(
        "Remote OTA interruption test: restarting pending image before confirmation");
    delay(250);
    ESP.restart();
    return true;
}

void clearConfirmationResetMarker()
{
    Preferences preferences;
    if (!preferences.begin(kTransferTestPreferencesNamespace, false)) return;
    preferences.clear();
    preferences.end();
}
#endif

void queueReport(
    const String &jobId, const char *status, const char *reason);

void clearActivationRecord()
{
    Preferences preferences;
    if (!preferences.begin(kPreferencesNamespace, false)) return;
    preferences.clear();
    preferences.end();
}

bool saveActivationRecord(const String &jobId, const String &version)
{
    Preferences preferences;
    if (!preferences.begin(kPreferencesNamespace, false)) return false;
    const bool saved =
        preferences.putString("actjob", jobId) == jobId.length() &&
        preferences.putString("actver", version) == version.length() &&
        preferences.putBool("actseen", false) == 1;
    preferences.end();
    return saved;
}

bool markPendingBootSeen()
{
    Preferences preferences;
    if (!preferences.begin(kPreferencesNamespace, false)) return false;
    const bool saved = preferences.putBool("actseen", true) == 1;
    preferences.end();
    return saved;
}

bool pendingBootWasSeen()
{
    Preferences preferences;
    if (!preferences.begin(kPreferencesNamespace, true)) return false;
    const bool seen = preferences.getBool("actseen", false);
    preferences.end();
    return seen;
}

void loadActivationRecord()
{
    Preferences preferences;
    if (!preferences.begin(kPreferencesNamespace, true)) return;
    const String jobId = preferences.getString("actjob", "");
    const String version = preferences.getString("actver", "");
    preferences.end();
    if (jobId.isEmpty() || version.isEmpty()) return;

    pendingJobId = jobId;
    lastJobId = jobId;
    clearActivationAfterReport = true;
    if (version == MOT_VERSION) {
        esp_ota_img_states_t imageState = ESP_OTA_IMG_UNDEFINED;
        const esp_partition_t *running = esp_ota_get_running_partition();
        const esp_err_t imageStateResult = running ?
            esp_ota_get_state_partition(running, &imageState) : ESP_FAIL;
#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
        if (imageStateResult == ESP_OK &&
            (imageState == ESP_OTA_IMG_NEW ||
             imageState == ESP_OTA_IMG_PENDING_VERIFY) &&
            !markPendingBootSeen()) {
            state = "confirmation_pending_marker_failed";
            lastReason = "confirmation_pending_marker_failed";
            Serial.println("Remote OTA interruption test: pending marker failed");
            return;
        }
#endif
        Serial.printf(
            "Remote OTA: activation record running=%s stateResult=%d state=%d\n",
            running ? running->label : "none", static_cast<int>(imageStateResult),
            static_cast<int>(imageState));
#ifdef MOT_REMOTE_OTA_ROLLBACK_TEST_TARGET
        Serial.printf(
            "Remote OTA rollback test: rejecting image state=%d before confirmation\n",
            static_cast<int>(imageState));
        delay(250);
        esp_ota_mark_app_invalid_rollback_and_reboot();
        state = "rollback_test_api_failed";
        lastReason = "mark_app_invalid_failed";
        return;
#endif
        if (imageStateResult == ESP_OK &&
            (imageState == ESP_OTA_IMG_NEW ||
             imageState == ESP_OTA_IMG_PENDING_VERIFY)) {
#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
            Serial.println(
                "Remote OTA interruption test: pending image awaiting external reset");
#endif
            delay(250);
            bootValidationPending = true;
            state = "boot_validation_pending";
            lastReason = "awaiting_stable_aws";
        } else if (imageState == ESP_OTA_IMG_VALID) {
#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
            clearConfirmationResetMarker();
            queueReport(
                jobId, "SUCCEEDED",
                "activated_boot_confirmed_after_interruption");
#else
            queueReport(jobId, "SUCCEEDED", "activated_boot_confirmed");
#endif
        } else {
            queueReport(jobId, "FAILED", "unexpected_running_image_state");
        }
    } else {
        queueReport(jobId, "FAILED", "boot_rollback_detected");
    }
}

bool isLowerHex(const char *value, size_t expectedLength)
{
    if (!value || strlen(value) != expectedLength) return false;
    for (size_t i = 0; i < expectedLength; ++i) {
        const char c = value[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

String updateTopic(const String &jobId)
{
    return jobsPrefix + jobId + "/update";
}

bool report(
    MotAwsIotClient &client, const String &jobId, const char *status,
    const char *reason)
{
    JsonDocument document;
    document["status"] = status;
    document["statusDetails"]["firmwareVersion"] = MOT_VERSION;
    document["statusDetails"]["reason"] = reason;
    String payload;
    serializeJson(document, payload);
    if (client.publishAbsolute(updateTopic(jobId), payload, false)) {
        state = status;
        lastReason = reason;
        return true;
    } else {
        state = "report_failed";
        lastReason = reason;
        return false;
    }
}

void queueReport(
    const String &jobId, const char *status, const char *reason)
{
    pendingJobId = jobId;
    pendingReportStatus = status;
    pendingReportReason = reason;
    reportPending = true;
    state = "report_pending";
    lastReason = reason;
}

String digestHex(const unsigned char digest[32])
{
    char value[65] = {};
    for (size_t i = 0; i < 32; ++i)
        snprintf(value + (i * 2), 3, "%02x", digest[i]);
    return String(value);
}

const char *verifyPartitionDigest(
    const esp_partition_t *partition, uint32_t size, const String &expected)
{
    if (!partition || size == 0 || size > partition->size)
        return "inactive_partition_readback_invalid";
    mbedtls_sha256_context hash;
    mbedtls_sha256_init(&hash);
    if (mbedtls_sha256_starts(&hash, 0) != 0) {
        mbedtls_sha256_free(&hash);
        return "inactive_partition_readback_hash_init_failed";
    }
    uint8_t buffer[2048];
    uint32_t offset = 0;
    const char *failure = nullptr;
    while (offset < size) {
        const size_t count = min(
            sizeof(buffer), static_cast<size_t>(size - offset));
        if (esp_partition_read(partition, offset, buffer, count) != ESP_OK) {
            failure = "inactive_partition_readback_failed";
            break;
        }
        if (mbedtls_sha256_update(&hash, buffer, count) != 0) {
            failure = "inactive_partition_readback_hash_update_failed";
            break;
        }
        offset += static_cast<uint32_t>(count);
        delay(0);
    }
    unsigned char digest[32] = {};
    if (!failure && mbedtls_sha256_finish(&hash, digest) != 0)
        failure = "inactive_partition_readback_hash_finish_failed";
    mbedtls_sha256_free(&hash);
    if (!failure && digestHex(digest) != expected)
        failure = "inactive_partition_readback_sha256_mismatch";
    return failure;
}

String canonicalRelease(JsonObjectConst document)
{
    const JsonObjectConst release = document["release"];
    const JsonObjectConst artifact = document["artifact"];
    String value = "MOT-REMOTE-OTA-V2\n";
    value += "schemaVersion=" + String(document["schemaVersion"] | 0) + "\n";
    value += "operation=" + String(document["operation"] | "") + "\n";
    value += "target=" + String(release["target"] | "") + "\n";
    value += "board=" + String(release["board"] | "") + "\n";
    value += "chip=" + String(release["chip"] | "") + "\n";
    value += "flashSize=" + String(release["flashSize"] | 0U) + "\n";
    value += "partitionSchema=" +
        String(release["partitionSchema"] | "") + "\n";
    value += "predecessor=" + String(release["predecessor"] | "") + "\n";
    value += "version=" + String(release["version"] | "") + "\n";
    value += "size=" + String(artifact["size"] | 0U) + "\n";
    value += "sha256=" + String(artifact["sha256"] | "") + "\n";
    return value;
}

const char *verifyReleaseSignature(JsonObjectConst document)
{
    const JsonObjectConst artifact = document["artifact"];
    if (strcmp(artifact["signingKeyId"] | "", kSigningKeyId) != 0)
        return "signing_key_mismatch";
    const char *encoded = artifact["signature"] | "";
    unsigned char signature[80] = {};
    size_t signatureLength = 0;
    if (mbedtls_base64_decode(
            signature, sizeof(signature), &signatureLength,
            reinterpret_cast<const unsigned char *>(encoded), strlen(encoded)) != 0 ||
        signatureLength < 64 || signatureLength > sizeof(signature))
        return "invalid_signature_encoding";

    const String canonical = canonicalRelease(document);
    unsigned char digest[32] = {};
    if (mbedtls_sha256(
            reinterpret_cast<const unsigned char *>(canonical.c_str()),
            canonical.length(), digest, 0) != 0)
        return "signature_hash_failed";

    mbedtls_pk_context publicKey;
    mbedtls_pk_init(&publicKey);
    const int parsed = mbedtls_pk_parse_public_key(
        &publicKey,
        reinterpret_cast<const unsigned char *>(kSigningPublicKey),
        sizeof(kSigningPublicKey));
    if (parsed != 0 || !mbedtls_pk_can_do(&publicKey, MBEDTLS_PK_ECDSA)) {
        mbedtls_pk_free(&publicKey);
        return "signing_public_key_invalid";
    }
    const int verified = mbedtls_pk_verify(
        &publicKey, MBEDTLS_MD_SHA256, digest, sizeof(digest),
        signature, signatureLength);
    mbedtls_pk_free(&publicKey);
    return verified == 0 ? nullptr : "signature_verification_failed";
}

const char *downloadAndVerify(
    const MotAwsIotClient &client, bool stageImage, bool stageDisplay)
{
    struct OtaDownloadLedScope {
        OtaDownloadLedScope() { c6StatusLedSetOtaDownload(true); }
        ~OtaDownloadLedScope() { c6StatusLedSetOtaDownload(false); }
    } otaDownloadLedScope;

    if (client.credentials().rootCa.isEmpty()) return "missing_download_ca";
    WiFiClientSecure transport;
    transport.setCACert(client.credentials().rootCa.c_str());
    HTTPClient http;
    http.setConnectTimeout(15000);
    http.setTimeout(10000);
    if (!http.begin(transport, pendingUrl)) return "download_begin_failed";
    const int statusCode = http.GET();
    if (statusCode != HTTP_CODE_OK) {
        http.end();
        return "download_http_failed";
    }
    const int contentLength = http.getSize();
    if (contentLength < 0 || static_cast<uint32_t>(contentLength) != pendingSize) {
        http.end();
        return "download_size_header_mismatch";
    }

    const esp_partition_t *targetPartition = nullptr;
    esp_ota_handle_t otaHandle = 0;
    bool otaStarted = false;
    if (stageImage) {
        const esp_partition_t *runningPartition = esp_ota_get_running_partition();
        targetPartition = esp_ota_get_next_update_partition(nullptr);
        if (!runningPartition || !targetPartition ||
            runningPartition->address == targetPartition->address ||
            pendingSize > targetPartition->size) {
            http.end();
            return "inactive_partition_unavailable";
        }
        if (esp_ota_begin(targetPartition, pendingSize, &otaHandle) != ESP_OK) {
            http.end();
            return "inactive_partition_begin_failed";
        }
        otaStarted = true;
    }

    File displayFile;
    if (stageDisplay) {
        if (!LittleFS.begin(false)) {
            http.end();
            return "display_stage_filesystem_unavailable";
        }
        LittleFS.mkdir(kDisplayStageDirectory);
        LittleFS.remove(kDisplayStageTemporaryPath);
        displayFile = LittleFS.open(kDisplayStageTemporaryPath, "w");
        if (!displayFile) {
            http.end();
            return "display_stage_open_failed";
        }
    }

    mbedtls_sha256_context hash;
    mbedtls_sha256_init(&hash);
    if (mbedtls_sha256_starts(&hash, 0) != 0) {
        mbedtls_sha256_free(&hash);
        if (otaStarted) esp_ota_abort(otaHandle);
        http.end();
        return "download_hash_init_failed";
    }
    NetworkClient *stream = http.getStreamPtr();
    uint8_t buffer[2048];
    uint32_t received = 0;
    lastTransferBytes = 0;
    uint32_t lastProgressMs = millis();
    const char *failure = nullptr;
    while (received < pendingSize) {
        const size_t available = stream->available();
        if (available == 0) {
            c6StatusLedLoop();
            if (!stream->connected() || millis() - lastProgressMs > 15000U) {
                failure = "download_interrupted";
                break;
            }
            delay(1);
            continue;
        }
        const size_t wanted = min(
            min(available, sizeof(buffer)),
            static_cast<size_t>(pendingSize - received));
        const int count = stream->readBytes(buffer, wanted);
        if (count <= 0) {
            failure = "download_read_failed";
            break;
        }
        if (mbedtls_sha256_update(&hash, buffer, count) != 0) {
            failure = "download_hash_update_failed";
            break;
        }
        if (stageImage && esp_ota_write(otaHandle, buffer, count) != ESP_OK) {
            failure = "inactive_partition_write_failed";
            break;
        }
        if (stageDisplay && displayFile.write(buffer, count) !=
                static_cast<size_t>(count)) {
            failure = "display_stage_write_failed";
            break;
        }
        received += static_cast<uint32_t>(count);
        lastTransferBytes = received;
#ifdef MOT_REMOTE_OTA_TRANSFER_RESET_TEST
        if (stageImage) triggerOneShotTransferReset(received);
#endif
        lastProgressMs = millis();
        c6StatusLedLoop();
        delay(0);
    }
    unsigned char digest[32] = {};
    if (!failure && mbedtls_sha256_finish(&hash, digest) != 0)
        failure = "download_hash_finish_failed";
    mbedtls_sha256_free(&hash);
    http.end();
    if (displayFile) displayFile.close();
    if (!failure && received != pendingSize) failure = "download_size_mismatch";
    if (!failure && digestHex(digest) != pendingSha256)
        failure = "download_sha256_mismatch";
    if (otaStarted) {
        if (failure) {
            esp_ota_abort(otaHandle);
        } else if (esp_ota_end(otaHandle) != ESP_OK) {
            failure = "inactive_partition_image_invalid";
        } else {
            failure = verifyPartitionDigest(
                targetPartition, pendingSize, pendingSha256);
        }
    }
    if (stageDisplay) {
        if (failure) {
            LittleFS.remove(kDisplayStageTemporaryPath);
        } else {
            LittleFS.remove(kDisplayStagePath);
            const bool renamed = LittleFS.rename(
                kDisplayStageTemporaryPath, kDisplayStagePath);
            File committed = LittleFS.open(kDisplayStagePath, "r");
            const bool committedExact = committed &&
                committed.size() == pendingSize;
            if (committed) committed.close();
            // Some LittleFS/FS combinations have been observed to publish the
            // destination atomically while returning false. The durable target
            // is authoritative; size and SHA-256 were already verified before
            // this metadata-only commit.
            if (!renamed && committedExact)
                Serial.println("Remote OTA: display stage committed despite false rename result");
            if (!committedExact)
                failure = "display_stage_commit_failed";
        }
    }
    if (failure) return failure;
    return nullptr;
}

bool retryableTransferFailure(const char *failure)
{
    return failure &&
        (strcmp(failure, "download_begin_failed") == 0 ||
         strcmp(failure, "download_http_failed") == 0 ||
         strcmp(failure, "download_interrupted") == 0 ||
         strcmp(failure, "download_read_failed") == 0);
}

const char *validateJob(JsonObjectConst job, String &jobId)
{
    jobId = job["jobId"] | "";
    if (jobId.isEmpty() || jobId.length() > 64) return "invalid_job_id";
    JsonObjectConst document = job["jobDocument"];
    if (document.isNull()) return "missing_job_document";
    if ((document["schemaVersion"] | 0) != 2) return "unsupported_schema";
    const char *operation = document["operation"] | "";
    if (strcmp(operation, "probe") != 0 &&
        strcmp(operation, "download-probe") != 0 &&
        strcmp(operation, "adapter-stage-probe") != 0 &&
        strcmp(operation, "adapter-update") != 0 &&
        strcmp(operation, "display-update") != 0)
        return "unsupported_operation";
    JsonObjectConst release = document["release"];
    JsonObjectConst artifact = document["artifact"];
    if (release.isNull() || artifact.isNull()) return "incomplete_release";
    const bool displayRelease = strcmp(operation, "display-update") == 0;
    const char *version = release["version"] | "";
    if (!version[0] || strlen(version) > 63) return "invalid_version";
    const char *releaseTarget = release["target"] | "";
    const DisplayReleaseContract *displayContract =
        displayRelease ? displayReleaseContract(releaseTarget) : nullptr;
    if (displayRelease && !displayContract) return "target_mismatch";
    const char *expectedTarget = displayRelease ? displayContract->target : kTarget;
    const char *expectedBoard = displayRelease ? displayContract->board : kBoard;
    const char *expectedChip = displayRelease ? displayContract->chip : kChip;
    const uint32_t expectedFlashSize = displayRelease
        ? displayContract->flashSize : kFlashSize;
    const char *expectedPartitionSchema = displayRelease
        ? displayContract->partitionSchema : kPartitionSchema;
    if (strcmp(release["target"] | "", expectedTarget) != 0)
        return "target_mismatch";
    if (strcmp(release["board"] | "", expectedBoard) != 0)
        return "board_mismatch";
    if (strcmp(release["chip"] | "", expectedChip) != 0 ||
        (!displayRelease && strcmp(ESP.getChipModel(), kChip) != 0))
        return "chip_mismatch";
    if ((release["flashSize"] | 0U) != expectedFlashSize ||
        (!displayRelease && ESP.getFlashChipSize() != kFlashSize))
        return "flash_size_mismatch";
    if (strcmp(release["partitionSchema"] | "", expectedPartitionSchema) != 0)
        return "partition_schema_mismatch";
    if (displayRelease) {
        const C6DisplayIdentitySnapshot identity = c6DisplayBleIdentitySnapshot();
        // A freshly restarted adapter may claim the signed job a few seconds
        // before its bonded display has reconnected and written its identity.
        // Validate an available identity here, but defer an unavailable one
        // until after the immutable artifact has been staged.
        if (identity.valid) {
            if (strcmp(identity.target, displayContract->target) != 0)
                return "display_target_mismatch";
            if (strcmp(release["predecessor"] | "", identity.firmwareVersion) != 0 &&
                strcmp(version, identity.firmwareVersion) != 0)
                return "predecessor_mismatch";
        }
    } else if (strcmp(release["predecessor"] | "", MOT_VERSION) != 0) {
        return "predecessor_mismatch";
    }
    const uint32_t size = artifact["size"] | 0U;
    if (size == 0 || size > 0x500000U) return "invalid_size";
    if (!isLowerHex(artifact["sha256"] | "", 64)) return "invalid_sha256";
    const char *keyId = artifact["signingKeyId"] | "";
    const char *signature = artifact["signature"] | "";
    if (!keyId[0] || strlen(keyId) > 63 || !signature[0] ||
        strlen(signature) > 512) return "invalid_signature_metadata";
    const char *url = artifact["url"] | "";
    if (strncmp(url, "https://", 8) != 0 || strlen(url) > 2048)
        return "invalid_artifact_url";
    return verifyReleaseSignature(document);
}
}

void c6RemoteOtaSetup(const String &configuredThingName)
{
    thingName = configuredThingName;
    jobsPrefix = "$aws/things/" + thingName + "/jobs/";
    state = thingName.isEmpty() ? "invalid_thing" : "waiting_for_aws";
    Serial.printf("Remote OTA PRE13: configured thing=%s target=%s key=%s\n",
                  thingName.c_str(), kTarget, kSigningKeyId);
    // A display job is revalidated and downloaded again after reboot. Never
    // expose an orphaned artifact without its signed job context and bounded
    // in-memory lifecycle.
    if (LittleFS.begin(false)) {
        LittleFS.remove(kDisplayStageTemporaryPath);
        LittleFS.remove(kDisplayStagePath);
    }
    loadActivationRecord();
    Preferences preferences;
    if (preferences.begin(kPreferencesNamespace, true)) {
        runtimeEnabled = preferences.getBool("enabled", true);
        preferences.end();
    }
    if (!runtimeEnabled) {
        state = "disabled_by_user";
        lastReason = "persistent_local_switch";
        Serial.println("Remote OTA: disabled by persistent local switch");
    }
}

bool c6RemoteOtaHandleAwsMessage(
    MotAwsIotClient &client, const char *topic, const uint8_t *payload,
    unsigned int length)
{
    if (!runtimeEnabled) return false;
    if (!topic || jobsPrefix.isEmpty() ||
        strncmp(topic, jobsPrefix.c_str(), jobsPrefix.length()) != 0)
        return false;
    const String acceptedTopic = jobsPrefix + "start-next/accepted";
    const String notifyTopic = jobsPrefix + "notify-next";
    if (strcmp(topic, notifyTopic.c_str()) == 0) {
        client.publishAbsolute(jobsPrefix + "start-next", "{}", false);
        return true;
    }
    if (strcmp(topic, acceptedTopic.c_str()) != 0) return true;
    immediateJobsDisconnects = 0;
    JsonDocument response;
    if (deserializeJson(response, payload, length)) {
        state = "invalid_job_response";
        lastReason = "invalid_json";
        return true;
    }
    JsonObjectConst execution = response["execution"];
    if (execution.isNull()) {
        state = "idle";
        lastReason = "no_pending_job";
        return true;
    }
    String jobId;
    const char *reason = validateJob(execution, jobId);
    lastJobId = jobId;
    if (reason) {
        queueReport(jobId, "FAILED", reason);
        return true;
    }
    const char *operation = execution["jobDocument"]["operation"] | "";
    if (strcmp(operation, "probe") == 0) {
        queueReport(jobId, "SUCCEEDED", "manifest_probe_valid");
    } else if (strcmp(operation, "download-probe") == 0) {
        pendingJobId = jobId;
        pendingUrl = execution["jobDocument"]["artifact"]["url"] | "";
        pendingSha256 =
            execution["jobDocument"]["artifact"]["sha256"] | "";
        pendingSize = execution["jobDocument"]["artifact"]["size"] | 0U;
        downloadPending = true;
        state = "download_pending";
        lastReason = "validated";
    } else if (strcmp(operation, "adapter-stage-probe") == 0 ||
               strcmp(operation, "adapter-update") == 0) {
        if (strcmp(
                execution["jobDocument"]["release"]["version"] | "",
                MOT_VERSION) == 0) {
            queueReport(jobId, "FAILED", "target_version_already_running");
            return true;
        }
        pendingJobId = jobId;
        pendingUrl = execution["jobDocument"]["artifact"]["url"] | "";
        pendingSha256 =
            execution["jobDocument"]["artifact"]["sha256"] | "";
        pendingSize = execution["jobDocument"]["artifact"]["size"] | 0U;
        pendingVersion =
            execution["jobDocument"]["release"]["version"] | "";
        stagePending = true;
        activatePending = strcmp(operation, "adapter-update") == 0;
        state = "stage_pending";
        lastReason = "validated";
    } else if (strcmp(operation, "display-update") == 0) {
        const char *targetVersion =
            execution["jobDocument"]["release"]["version"] | "";
        const C6DisplayIdentitySnapshot identity = c6DisplayBleIdentitySnapshot();
        if (identity.valid &&
            strcmp(identity.target,
                   execution["jobDocument"]["release"]["target"] | "") == 0 &&
            strcmp(identity.firmwareVersion, targetVersion) == 0) {
            queueReport(jobId, "SUCCEEDED",
                        "display_booted_reported_target_version");
            return true;
        }
        pendingJobId = jobId;
        pendingUrl = execution["jobDocument"]["artifact"]["url"] | "";
        pendingSha256 =
            execution["jobDocument"]["artifact"]["sha256"] | "";
        pendingSize = execution["jobDocument"]["artifact"]["size"] | 0U;
        pendingVersion =
            execution["jobDocument"]["release"]["version"] | "";
        pendingTarget =
            execution["jobDocument"]["release"]["target"] | "";
        pendingPredecessor =
            execution["jobDocument"]["release"]["predecessor"] | "";
        pendingSigningKeyId =
            execution["jobDocument"]["artifact"]["signingKeyId"] | "";
        pendingSignature =
            execution["jobDocument"]["artifact"]["signature"] | "";
        displayStagePending = true;
        state = "display_stage_pending";
        lastReason = "validated";
    } else {
        queueReport(jobId, "FAILED", "activation_not_implemented_pre13");
    }
    return true;
}

void c6RemoteOtaLoop(MotAwsIotClient &client, bool connected)
{
    if (!runtimeEnabled) return;
    if ((downloadPending || stagePending || displayStagePending) && !connected) {
        state = "waiting_for_network_retry";
        return;
    }
    if (downloadPending || stagePending || displayStagePending) {
        const bool stageImage = stagePending;
        const bool stageDisplay = displayStagePending;
        const bool activateImage = activatePending;
        downloadPending = false;
        stagePending = false;
        displayStagePending = false;
        activatePending = false;
        state = stageImage ? "staging_inactive_slot" :
            (stageDisplay ? "staging_display_artifact" : "downloading");
        // Keep optional BLE discovery out of the complete HTTPS transfer and
        // verification window. Both paths require sizeable contiguous heap;
        // running them together can make BLE advertisement copies throw
        // std::bad_alloc and reboot the adapter.
        transferInProgress = true;
        client.disconnect();
        delay(50);
        const char *failure = nullptr;
        for (uint8_t attempt = 1; attempt <= kTransferAttempts; ++attempt) {
            Serial.printf(
                "Remote OTA: transfer attempt=%u/%u stage=%s size=%lu\n",
                attempt, kTransferAttempts, stageImage ? "yes" : "no",
                static_cast<unsigned long>(pendingSize));
            failure = downloadAndVerify(client, stageImage, stageDisplay);
            if (!failure || !retryableTransferFailure(failure) ||
                attempt == kTransferAttempts)
                break;
            if (WiFi.status() != WL_CONNECTED) {
                transferInProgress = false;
                downloadPending = !stageImage && !stageDisplay;
                stagePending = stageImage;
                displayStagePending = stageDisplay;
                activatePending = activateImage;
                state = "waiting_for_network_retry";
                lastReason = failure;
                Serial.printf(
                    "Remote OTA: network retry deferred reason=%s received=%lu\n",
                    failure, static_cast<unsigned long>(lastTransferBytes));
                return;
            }
            Serial.printf(
                "Remote OTA: retry reason=%s received=%lu\n", failure,
                static_cast<unsigned long>(lastTransferBytes));
            delay(1000);
        }
        Serial.printf(
            "Remote OTA: transfer result=%s received=%lu\n",
            failure ? failure : "verified",
            static_cast<unsigned long>(lastTransferBytes));
        if (!failure && activateImage) {
#ifdef MOT_REMOTE_OTA_TRANSFER_RESET_TEST
            clearTransferResetMarker();
#endif
            const esp_partition_t *target = esp_ota_get_next_update_partition(nullptr);
            if (!saveActivationRecord(pendingJobId, pendingVersion)) {
                failure = "activation_record_persist_failed";
#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
            } else if (!armConfirmationReset()) {
                clearActivationRecord();
                failure = "confirmation_reset_arm_failed";
#endif
            } else if (!target || esp_ota_set_boot_partition(target) != ESP_OK) {
                clearActivationRecord();
                failure = "activation_boot_partition_failed";
            } else {
                esp_ota_img_states_t targetState = ESP_OTA_IMG_UNDEFINED;
                const esp_err_t targetStateResult =
                    esp_ota_get_state_partition(target, &targetState);
                Serial.printf(
                    "Remote OTA: selected target=%s stateResult=%d state=%d\n",
                    target->label, static_cast<int>(targetStateResult),
                    static_cast<int>(targetState));
                if (targetStateResult != ESP_OK || targetState != ESP_OTA_IMG_NEW) {
                    clearActivationRecord();
                    failure = "activation_target_not_new";
                } else {
                    state = "rebooting_to_verified_slot";
                    lastReason = "activation_pending_boot_confirmation";
                    Serial.printf(
                        "Remote OTA: activating partition=%s version=%s job=%s\n",
                        target->label, pendingVersion.c_str(), pendingJobId.c_str());
                    delay(250);
                    ESP.restart();
                    return;
                }
            }
        }
        if (!failure && stageDisplay) {
            const C6DisplayIdentitySnapshot identity = c6DisplayBleIdentitySnapshot();
            const char *identityFailure = pendingDisplayIdentityFailure(identity);
            if (!identity.valid) {
                displayIdentityPending = true;
                displayIdentityWaitStartedMs = millis();
                queueReport(
                    pendingJobId, "IN_PROGRESS",
                    "waiting_for_display_identity");
                transferInProgress = false;
                subscribed = false;
                wasConnected = false;
                return;
            }
            if (identityFailure) {
                failure = identityFailure;
                clearDisplayUpdateTransport(true);
            } else if (pendingVersion == identity.firmwareVersion) {
                clearDisplayUpdateTransport(true);
                queueReport(
                    pendingJobId, "SUCCEEDED",
                    "display_booted_reported_target_version");
                transferInProgress = false;
                subscribed = false;
                wasConnected = false;
                return;
            } else if (!publishPendingDisplayOffer()) {
                failure = "display_offer_publish_failed";
                clearDisplayUpdateTransport(true);
            } else {
                queueReport(
                    pendingJobId, "IN_PROGRESS",
                    "display_artifact_staged_verified");
                transferInProgress = false;
                subscribed = false;
                wasConnected = false;
                return;
            }
        }
        transferInProgress = false;
        pendingReportStatus = failure ? "FAILED" : "SUCCEEDED";
        pendingReportReason = failure ? failure :
            (stageImage ? "inactive_slot_written_verified" :
                          "download_sha256_valid");
        reportPending = true;
        subscribed = false;
        wasConnected = false;
        return;
    }
    if (!connected) {
        subscribed = false;
        wasConnected = false;
        bootValidationConnectedSinceMs = 0;
        return;
    }
    if (displayIdentityPending) {
        if (reportPending) {
            if (report(
                    client, pendingJobId, pendingReportStatus.c_str(),
                    pendingReportReason.c_str()))
                reportPending = false;
            return;
        }
        const C6DisplayIdentitySnapshot identity = c6DisplayBleIdentitySnapshot();
        if (identity.valid) {
            const char *failure = pendingDisplayIdentityFailure(identity);
            if (failure) {
                clearDisplayUpdateTransport(true);
                queueReport(pendingJobId, "FAILED", failure);
                return;
            }
            if (pendingVersion == identity.firmwareVersion) {
                clearDisplayUpdateTransport(true);
                queueReport(
                    pendingJobId, "SUCCEEDED",
                    "display_booted_reported_target_version");
                return;
            }
            if (!publishPendingDisplayOffer()) {
                clearDisplayUpdateTransport(true);
                queueReport(
                    pendingJobId, "FAILED", "display_offer_publish_failed");
                return;
            }
            queueReport(
                pendingJobId, "IN_PROGRESS",
                "display_artifact_staged_verified");
            return;
        }
        if (static_cast<uint32_t>(millis() - displayIdentityWaitStartedMs) >=
            kDisplayIdentityWaitMs) {
            clearDisplayUpdateTransport(true);
            queueReport(pendingJobId, "FAILED", "display_identity_timeout");
            return;
        }
        state = "waiting_for_display_identity";
        lastReason = "waiting_for_display_identity";
        return;
    }
    if (displayCompletionPending) {
        if (reportPending) {
            if (report(
                    client, pendingJobId, pendingReportStatus.c_str(),
                    pendingReportReason.c_str())) {
                reportPending = false;
            }
            return;
        }
        const C6DisplayIdentitySnapshot identity = c6DisplayBleIdentitySnapshot();
        if (identity.valid && pendingTarget == identity.target &&
            pendingVersion == identity.firmwareVersion) {
            clearDisplayUpdateTransport(true);
            queueReport(
                pendingJobId, "SUCCEEDED",
                "display_booted_reported_target_version");
            return;
        }
        if (static_cast<uint32_t>(millis() - displayCompletionStartedMs) >=
            kDisplayCompletionTimeoutMs) {
            clearDisplayUpdateTransport(true);
            queueReport(pendingJobId, "FAILED", "display_update_timeout");
            return;
        }
        // The claimed display job remains IN_PROGRESS while the user starts
        // the update. Do not subscribe/start-next again here: AWS would return
        // the same execution and trigger a redundant re-download, replacing
        // the private AP grant during an active or pending display transfer.
        state = "waiting_for_display_update";
        lastReason = "display_artifact_staged_verified";
        return;
    }
    if (!wasConnected) {
        wasConnected = true;
        state = "subscribing";
    }
    if (!subscribed) {
        subscribed = client.subscribeAbsolute(
            jobsPrefix + "start-next/accepted", 1);
        if (!subscribed) return;
        state = "waiting_for_job";
        lastRequestMs = 0;
    }
    if (bootValidationPending) {
        if (bootValidationConnectedSinceMs == 0)
            bootValidationConnectedSinceMs = millis();
        if (millis() - bootValidationConnectedSinceMs < kBootValidationStableMs)
            return;
#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
        const bool confirmationWasInterrupted =
            confirmationResetAlreadyTriggered();
#endif
        const esp_err_t result = esp_ota_mark_app_valid_cancel_rollback();
        if (result != ESP_OK) {
            state = "boot_validation_failed";
            lastReason = "mark_app_valid_failed";
            return;
        }
        bootValidationPending = false;
#ifdef MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST
        clearConfirmationResetMarker();
        queueReport(
            pendingJobId, "SUCCEEDED",
            confirmationWasInterrupted ?
                "activated_boot_confirmed_after_interruption" :
                "confirmation_interruption_not_observed");
#else
        queueReport(pendingJobId, "SUCCEEDED", "activated_boot_confirmed");
#endif
        Serial.println("Remote OTA: activated image marked valid after stable AWS connection");
    }
    if (reportPending) {
        if (report(
                client, pendingJobId, pendingReportStatus.c_str(),
                pendingReportReason.c_str())) {
            reportPending = false;
            pendingUrl = "";
            if (clearActivationAfterReport) {
                clearActivationRecord();
                clearActivationAfterReport = false;
            }
        }
        return;
    }
    if (lastRequestMs == 0 || millis() - lastRequestMs >= kRequestRetryMs) {
        if (client.publishAbsolute(jobsPrefix + "start-next", "{}", false)) {
            lastRequestMs = millis();
            const uint32_t responseWaitStartedMs = millis();
            while (client.connected() && state == "waiting_for_job" &&
                   !downloadPending && !stagePending && !displayStagePending &&
                   millis() - responseWaitStartedMs < kJobResponseWaitMs) {
                client.serviceMessages();
                delay(10);
            }
            if (!client.connected() && state == "waiting_for_job") {
                immediateJobsDisconnects++;
                Serial.printf(
                    "Remote OTA: immediate Jobs disconnect guard=%u/2\n",
                    immediateJobsDisconnects);
                if (immediateJobsDisconnects >= 2) {
                    Preferences preferences;
                    if (preferences.begin(kPreferencesNamespace, false)) {
                        preferences.putBool("enabled", false);
                        preferences.end();
                    }
                    runtimeEnabled = false;
                    subscribed = false;
                    wasConnected = false;
                    state = "disabled_policy_guard";
                    lastReason = "repeated_immediate_jobs_disconnect";
                    Serial.println(
                        "Remote OTA: disabled after repeated immediate Jobs disconnects");
                    return;
                }
            }
            Serial.printf(
                "Remote OTA: start-next response wait state=%s elapsedMs=%lu\n",
                state.c_str(),
                static_cast<unsigned long>(millis() - responseWaitStartedMs));
        }
    }
}

bool c6RemoteOtaPriorityPending()
{
    return transferInProgress || downloadPending || stagePending || displayStagePending ||
        displayIdentityPending || displayCompletionPending || reportPending ||
        bootValidationPending;
}

bool c6RemoteOtaRuntimeEnabled() { return runtimeEnabled; }

bool c6RemoteOtaSetRuntimeEnabled(bool enabled)
{
    if (!enabled && (c6RemoteOtaPriorityPending() || displayCompletionPending))
        return false;
    Preferences preferences;
    if (!preferences.begin(kPreferencesNamespace, false)) return false;
    const bool saved = preferences.putBool("enabled", enabled) == 1;
    preferences.end();
    if (!saved) return false;
    runtimeEnabled = enabled;
    immediateJobsDisconnects = 0;
    subscribed = false;
    wasConnected = false;
    lastRequestMs = 0;
    state = enabled ? "waiting_for_aws" : "disabled_by_user";
    lastReason = enabled ? "local_switch_enabled" : "persistent_local_switch";
    Serial.printf("Remote OTA: %s by persistent local switch\n",
                  enabled ? "enabled" : "disabled");
    return true;
}

String c6RemoteOtaStatusJson()
{
    JsonDocument document;
    document["enabled"] = runtimeEnabled;
    document["compiled"] = true;
    document["phase"] = "controlled-activation";
    document["state"] = state;
    document["jobId"] = lastJobId;
    document["reason"] = lastReason;
    document["target"] = kTarget;
    document["partitionSchema"] = kPartitionSchema;
    String payload;
    serializeJson(document, payload);
    return payload;
}

#else

void c6RemoteOtaSetup(const String &) {}
bool c6RemoteOtaHandleAwsMessage(
    MotAwsIotClient &, const char *, const uint8_t *, unsigned int) { return false; }
void c6RemoteOtaLoop(MotAwsIotClient &, bool) {}
bool c6RemoteOtaPriorityPending() { return false; }
bool c6RemoteOtaRuntimeEnabled() { return false; }
bool c6RemoteOtaSetRuntimeEnabled(bool) { return false; }
String c6RemoteOtaStatusJson() { return "{\"enabled\":false}"; }

#endif
