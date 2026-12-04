from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


def read(relative: str) -> str:
    return (ROOT / relative).read_text(encoding="utf-8")


def test_display_ota_wire_contract_is_small_and_additive():
    protocol = read("firmware/common/display/mot_display_ble_protocol.h")

    assert "kDisplayOtaV1Feature = 1U << 10" in protocol
    assert "kDisplayOtaV2Feature = 1U << 12" in protocol
    assert "constexpr size_t kOtaChunkBytes = 112" in protocol
    assert "constexpr size_t kOtaV2ChunkBytes = 224" in protocol
    assert 'sizeof(DisplayOtaControlV1) == 12' in protocol
    assert 'sizeof(DisplayOtaChunkV1) == 124' in protocol
    assert 'sizeof(DisplayOtaChunkV2) == 236' in protocol
    assert "kOtaExplicitDisplayStartRequired" in protocol


def test_adapter_only_serves_ota_over_encrypted_gatt():
    server = read("firmware/esp32-c6/src/c6_display_ble.cpp")

    assert "kDisplayOtaV1Feature" in server
    assert "ESP_GATT_PERM_READ_ENCRYPTED" in server
    assert "otaControlCharacteristic->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED)" in server
    assert "request.command != MotDisplayBle::kOtaReadChunk" in server
    assert "kBundledDisplayOtaSize" in server
    assert "kOtaReadChunkV2" in server
    assert "otaDataV2Characteristic" in server


def test_primary_telemetry_avoids_blocking_initial_read_before_ota_subscription():
    server = read("firmware/esp32-c6/src/c6_display_ble.cpp")

    declaration = server.split("telemetryCharacteristic = service->createCharacteristic(", 1)[1]
    declaration = declaration.split("statusCharacteristic =", 1)[0]
    assert "BLECharacteristic::PROPERTY_NOTIFY" in declaration
    assert "BLECharacteristic::PROPERTY_READ" not in declaration


def test_adapter_defers_stream_until_bluedroid_subscriptions_settle():
    server = read("firmware/esp32-c6/src/c6_display_ble.cpp")

    assert "kSubscriptionSettleMs = 1500" in server
    assert "notificationResumeMs = millis() + kSubscriptionSettleMs" in server
    assert "clientConnected && notificationsSettled(nowMs)" in server
    assert "otaManifestCharacteristic->setCallbacks(new SubscriptionCallbacks())" in server


def test_display_requires_target_match_and_sha_before_activation():
    client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")

    assert "displayTargetHash(otaRequestedTarget.c_str())" in client
    assert "displayTargetHash(otaCurrentVersion.c_str())" in client
    assert "Update.begin(manifest.imageSize, U_FLASH)" in client
    assert "imageDigestOffset = manifest.imageSize - kEspImageSha256Bytes" in client
    assert "memcmp(digest, expectedDigest" in client
    assert "Update.end(true)" in client
    assert "ESP.restart()" in client


def test_remote_display_release_is_independently_signature_verified():
    protocol = read("firmware/common/display/mot_display_ble_protocol.h")
    client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")
    server = read("firmware/esp32-c6/src/c6_display_ble.cpp")
    assert "DisplayOtaSignedManifestV2" in protocol
    assert "kDisplayOtaSignedManifestV2Feature" in protocol
    assert "kOtaSignedManifestV2Uuid" in protocol
    assert "mbedtls_pk_verify" in client
    assert 'String canonical = "MOT-REMOTE-OTA-V2\\n"' in client
    assert '"SIGNATUR UNGUELTIG"' in client
    assert "remoteSignedManifestRequired" in client
    assert "memcmp(artifactDigest, signedRelease.sha256" in client
    assert "otaSignedManifestV2Characteristic->setAccessPermissions" in server
    assert "ESP_GATT_PERM_READ_ENCRYPTED" in server


def test_n16_bundle_is_reproducibly_hashed_and_185c_scoped():
    bundle = read("firmware/esp32-c6/scripts/prepare_display_ota_bundle.py")
    config = read("firmware/esp32-c6/platformio.ini")

    assert 'display_env = "waveshare-esp32-s3-touch-lcd-185c-v2-ota-test"' in bundle
    assert "digest = sha256(payload).digest()" in bundle
    assert "mot_display_185c_ota.bin" in config
    assert "MOT_DISPLAY_BLE_OTA_BUNDLE=1" in config


def test_promoted_185c_release_is_the_default_display_build():
    config = read("firmware/mot-display-c6/platformio.ini")

    assert "default_envs = waveshare-esp32-s3-touch-lcd-185c-v2-ota-test" in config
    assert 'MOT_DISPLAY_FIRMWARE_VERSION=\\\"MOT-DISPLAY-1.85-0.4.1\\\"' in config


def test_ota_v2_uses_long_mtu_only_for_explicit_update_transfer():
    client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")
    server = read("firmware/esp32-c6/src/c6_display_ble.cpp")

    assert "BLEDevice::setMTU(517)" in client
    assert "BLEDevice::setMTU(517)" in server
    assert 'useV2 ? "v2" : "v1"' in client
    assert "transferChunkSize = useV2" in client
    assert "kOtaReadChunkV2" in client
    assert "kOtaReadChunkV2" in server


def test_185c_update_needs_an_explicit_status_screen_hold():
    display = read("firmware/mot-display-c6/src/main_s3_185c.cpp")
    client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")

    assert "motBleClientStartOta(kFirmwareTarget, kFirmwareVersion)" in display
    assert "durationMs >= kLongPressOtaMs" in display
    assert "constexpr uint32_t kLongPressOtaMs = 9500;" in display
    assert "otaAvailable && durationMs >= kLongPressPairingMs" in display
    assert "durationMs >= kLongPressOtaMs" in display
    assert "BLE: display OTA aborted" in client
    assert 'textFor("10 s halten: Update", "Hold 10 s: update"' in display
    assert "statusOtaOverlay" in display
    assert "lv_arc_set_value(statusOtaArc, progress)" in display
    assert 'textFor("NICHT AUSSCHALTEN", "DO NOT POWER OFF"' in display
    assert "if (motBleClientOtaRunning()) return;" in display
    assert "MOT STATUS" in display


def test_185c_speed_control_margin_taps_continue_page_cycle():
    display = read("firmware/mot-display-c6/src/main_s3_185c.cpp")

    assert "if (y < 80 || y >= 280)" in display
    assert "nextPage();" in display


def test_pre24_round_display_layout_contract():
    display = read("firmware/mot-display-c6/src/main_s3_185c.cpp")
    dualeye = read("firmware/mot-display-c6/src/main_s3_dualeye_128.cpp")
    non_touch = read("firmware/mot-display-c6/src/main.cpp")

    assert "now - startupSplashStartedMs >= 1000U" in display
    assert "now - startupSplashStartedMs >= 2000U" in display
    assert "constexpr uint32_t kStartupSplashMs = 2000" in dualeye
    assert "constexpr uint32_t kStartupImageMs = 1000" in non_touch
    assert 'textFor("REKUPERIEREN", "REGENERATING", "RECUPERATION", "RECUPERO")' in display
    assert "regenerating ? &lv_font_montserrat_16" in display
    assert "LV_ALIGN_BOTTOM_MID, 0, -55" in display
    assert "settingsPage, &lv_font_montserrat_20" in display


def test_display_reports_running_firmware_to_adapter_and_cloud():
    protocol = read("firmware/common/display/mot_display_ble_protocol.h")
    client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")
    adapter = read("firmware/esp32-c6/src/c6_display_ble.cpp")
    aws = read("firmware/esp32-c6/src/c6_aws.cpp")
    settings = read("build/dashboard/current/js/settings.js")

    assert "kDisplayIdentityV1Feature" in protocol
    assert "struct DisplayIdentityV1" in protocol
    assert "ESP_GATT_PERM_WRITE_ENCRYPTED" in adapter
    assert "reported display identity" in client
    assert 'client.publish("system/display_firmware_version"' in aws
    assert "system/display_firmware_version" in settings


def test_pre45_private_wifi_transport_stays_adapter_local_and_fail_closed():
    protocol = read("firmware/common/display/mot_display_ble_protocol.h")
    adapter = read("firmware/esp32-c6/src/c6_display_wifi_ota.cpp")
    ble = read("firmware/esp32-c6/src/c6_display_ble.cpp")
    network = read("firmware/esp32-c6/src/c6_network.cpp")
    display = read("firmware/mot-display-c6/src/mot_ble_client.cpp")
    config = read("firmware/mot-display-c6/platformio.ini")

    assert "struct DisplayOtaPrivateWifiV1" in protocol
    assert "sizeof(DisplayOtaPrivateWifiV1) <= 124" in protocol
    assert "kOtaReadPrivateWifiGrant = 4" in protocol
    assert "packet.command == kOtaReadPrivateWifiGrant" in protocol
    assert "? sizeof(DisplayOtaPrivateWifiV1)" in protocol
    assert "ESP_GATT_PERM_READ_ENCRYPTED" in ble
    assert 'constexpr char kDownloadPath[] = "/api/remote-ota/display.bin"' in adapter
    assert "randomHex(12)" in adapter
    assert "randomHex(16)" in adapter
    assert "c6NetworkSetPeerApLease(true)" in adapter
    assert "c6CloudWorkerRequestDisplayOtaPause()" in adapter
    assert "c6CloudWorkerDisplayOtaPauseReady()" in adapter
    assert "c6DisplayWifiOtaExclusiveMode()" in ble
    assert "if (peerApLeaseActive) return;" in network
    assert "verifyRemoteSignedManifest" in display
    assert "runPrivateWifiOta(manifest, signedRelease, wifiGrant)" in display
    assert "otaPrivateWifiCharacteristic->readValue()" in display
    assert "attempt < 20" in display
    assert "kOtaPrivateWifiV1Uuid" in ble
    assert "BLECharacteristic::PROPERTY_READ" in ble
    assert "new OtaPrivateWifiCallbacks()" in ble
    assert "peerAddressPersistPending = true" in display
    assert "paired MOT address persisted on main task" in display
    assert "memcmp(artifactDigest, signedRelease.sha256" in display
    assert "MOT_DISPLAY_PRIVATE_WIFI_OTA=1" in config
    assert "amazonaws.com" not in display
    assert "xTaskCreateWithCaps(" in display
    assert "MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT" in display
    assert "vTaskDeleteWithCaps(nullptr)" in display
    assert "BLE SPEICHER FEHLER" in display
    assert "telemetryCharacteristic->getDescriptor" in display
