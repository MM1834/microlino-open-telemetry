from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class RemoteOtaSourceContractTests(unittest.TestCase):
    def test_experimental_build_is_separate_and_has_no_embedded_display_bundle(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        section = platformio.split("[env:nanoesp32c6-n16-remote-ota-pre11-b025]", 1)[1]
        section = section.split("\n[env:", 1)[0]
        self.assertIn("MOT_REMOTE_OTA_EXPERIMENT=1", section)
        self.assertIn("MOT_REMOTE_OTA_ENABLED=1", section)
        self.assertNotIn("board_build.embed_files", section)
        self.assertNotIn("prepare_display_ota_bundle.py", section)
        self.assertNotIn("MOT_DISPLAY_BLE_OTA_BUNDLE=1", section)
        self.assertNotIn("MOT_DISPLAY_BLE=1", section)

    def test_controlled_activation_keeps_verified_stage_and_boot_confirmation(self):
        source = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        self.assertIn('"$aws/things/"', source)
        self.assertIn('"notify-next"', source)
        self.assertIn('"start-next/accepted"', source)
        self.assertNotIn('"$next/get/accepted"', source)
        self.assertIn('"manifest_probe_valid"', source)
        self.assertIn('"download-probe"', source)
        self.assertIn('"download_sha256_valid"', source)
        self.assertIn("mbedtls_sha256_update", source)
        self.assertIn("mbedtls_pk_verify", source)
        self.assertIn('"mot-remote-ota-p256-v1"', source)
        self.assertIn('"signature_verification_failed"', source)
        self.assertIn("queueReport(jobId, \"FAILED\", reason)", source)
        self.assertIn("if (report(", source)
        self.assertIn('"adapter-stage-probe"', source)
        self.assertIn("esp_ota_get_running_partition", source)
        self.assertIn("esp_ota_get_next_update_partition", source)
        self.assertIn("esp_ota_begin", source)
        self.assertIn("esp_ota_write", source)
        self.assertIn("esp_ota_end", source)
        self.assertIn("esp_partition_read", source)
        self.assertIn('"inactive_partition_readback_sha256_mismatch"', source)
        self.assertIn('"inactive_slot_written_verified"', source)
        self.assertIn("kTransferAttempts = 3", source)
        self.assertIn("retryableTransferFailure", source)
        self.assertIn("c6RemoteOtaPriorityPending", source)
        subscription_block = source.split("if (!subscribed) {", 1)[1].split(
            "if (reportPending)", 1)[0]
        self.assertIn('jobsPrefix + "start-next/accepted"', subscription_block)
        self.assertNotIn('jobsPrefix + "notify-next"', subscription_block)
        self.assertNotIn('jobsPrefix + "start-next/rejected"', subscription_block)
        self.assertNotIn("Update.begin", source)
        self.assertIn('strcmp(operation, "adapter-update") == 0', source)
        self.assertIn("saveActivationRecord", source)
        self.assertIn("esp_ota_set_boot_partition", source)
        self.assertIn("ESP_OTA_IMG_PENDING_VERIFY", source)
        self.assertIn("esp_ota_mark_app_valid_cancel_rollback", source)
        self.assertIn('"activated_boot_confirmed"', source)
        self.assertIn('"boot_rollback_detected"', source)

        platformio = read("firmware/esp32-c6/platformio.ini")
        target = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-activation-target-b025]", 1)[1]
        target = target.split("\n[env:", 1)[0]
        self.assertIn("MOT_REMOTE_OTA_ACTIVATION_TARGET=1", target)
        rollback_target = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-rollback-test-b025]", 1)[1]
        rollback_target = rollback_target.split("\n[env:", 1)[0]
        self.assertIn("MOT_REMOTE_OTA_ROLLBACK_TEST_TARGET=1", rollback_target)

    def test_transfer_reset_runner_is_one_shot_and_test_only(self):
        source = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        ini = read("firmware/esp32-c6/platformio.ini")
        version = read("firmware/common/system/version.h")
        self.assertIn("MOT_REMOTE_OTA_TRANSFER_RESET_TEST", source)
        self.assertIn("kTransferResetAfterBytes = 262144", source)
        self.assertIn('putBool("reset17", true)', source)
        self.assertIn("ESP.restart()", source)
        self.assertIn("clearTransferResetMarker();", source)
        self.assertIn(
            "[env:nanoesp32c6-n16-remote-ota-transfer-reset-b025]", ini)
        self.assertIn("MOT_REMOTE_OTA_TRANSFER_RESET_TEST=1", ini)
        self.assertIn("REMOTE-OTA-PRE17-TRANSFER-RESET-B025", version)

    def test_confirmation_reset_runner_reboots_once_before_marking_valid(self):
        source = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        ini = read("firmware/esp32-c6/platformio.ini")
        version = read("firmware/common/system/version.h")
        self.assertIn("MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST", source)
        pending_branch = source.split(
            "(imageState == ESP_OTA_IMG_NEW ||", 1)[1].split(
            "bootValidationPending = true", 1)[0]
        self.assertIn("pending image awaiting external reset", pending_branch)
        self.assertIn('putBool("armed22", true)', source)
        self.assertIn('putBool("reset22", true)', source)
        self.assertIn("confirmation_reset_arm_failed", source)
        self.assertIn("confirmationResetWasArmed()", source)
        self.assertIn('putBool("actseen", false)', source)
        self.assertIn('putBool("actseen", true)', source)
        self.assertIn("pendingBootWasSeen()", source)
        self.assertIn("confirmation_pending_marker_failed", source)
        self.assertIn("triggerOneShotConfirmationReset()", source)
        self.assertIn("clearConfirmationResetMarker();", source)
        self.assertIn('"activation_target_not_new"', source)
        self.assertIn('"activated_boot_confirmed_after_interruption"', source)
        self.assertIn(
            "[env:nanoesp32c6-n16-remote-ota-confirmation-reset-b025]", ini)
        self.assertIn("MOT_REMOTE_OTA_CONFIRMATION_RESET_TEST=1", ini)
        valid_branch = source.split("} else if (imageState == ESP_OTA_IMG_VALID)", 1)[1]
        valid_branch = valid_branch.split("} else {", 1)[0]
        self.assertIn(
            '"activated_boot_confirmed_after_interruption"', valid_branch)
        self.assertNotIn("confirmation_interruption_not_observed", valid_branch)
        self.assertIn("REMOTE-OTA-PRE32-COMPATIBILITY-B025", version)
        self.assertIn("kJobResponseWaitMs = 3000", source)
        self.assertIn("client.serviceMessages()", source)
        self.assertIn('state = "waiting_for_network_retry"', source)
        self.assertIn("WiFi.status() != WL_CONNECTED", source)
        self.assertIn("network retry deferred", source)
        self.assertIn('String value = "MOT-REMOTE-OTA-V2\\n"', source)
        self.assertIn('return "chip_mismatch"', source)
        self.assertIn('return "flash_size_mismatch"', source)
        self.assertIn('return "predecessor_mismatch"', source)
        self.assertIn("ESP.getFlashChipSize()", source)
        self.assertIn(
            '"Remote OTA rollback test: rejecting image state=%d before confirmation',
            source)
        self.assertIn("esp_ota_mark_app_invalid_rollback_and_reboot", source)
        self.assertIn('"unexpected_running_image_state"', source)

        aws_source = read("firmware/esp32-c6/src/c6_aws.cpp")
        self.assertIn(
            "defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)",
            aws_source)
        self.assertIn("client.setMinimalBirth(true)", aws_source)
        aws_loop = aws_source.split("void c6AwsLoop()", 1)[1].split(
            "void c6AwsPrepareNetwork()", 1)[0]
        self.assertLess(
            aws_loop.index("c6RemoteOtaLoop(client, client.connected())"),
            aws_loop.index("publishTelemetry()"))

        main_source = read("firmware/esp32-c6/src/main.cpp")
        self.assertIn(
            "defined(MOT_DISPLAY_BLE) || defined(MOT_REMOTE_OTA_ENABLED)",
            main_source)
        self.assertIn("c6CloudWorkerSetup()", main_source)

    def test_normal_n16_build_is_rev66_downloaded_ota_product_path(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        normal = platformio.split("[env:nanoesp32c6-n16]", 1)[1]
        normal = normal.split("\n[env:", 1)[0]
        self.assertIn("MOT_REMOTE_OTA_B001=1", normal)
        self.assertIn("MOT_REMOTE_OTA_MULTI_DISPLAY=1", normal)
        self.assertIn("MOT_REMOTE_OTA_PRODUCTION=1", normal)
        self.assertNotIn("MOT_DISPLAY_BLE_OTA_BUNDLE=1", normal)
        self.assertNotIn("board_build.embed_files", normal)

        legacy = platformio.split(
            "[env:nanoesp32c6-n16-embedded-185c-legacy]", 1
        )[1].split("\n[env:", 1)[0]
        self.assertIn("MOT_DISPLAY_BLE_OTA_BUNDLE=1", legacy)
        self.assertIn("prepare_display_ota_bundle.py", legacy)

    def test_integrated_candidate_keeps_rev62_features_without_bundle(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        candidate = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-integrated-s3-long-b025]", 1
        )[1].split("\n[env:", 1)[0]
        remote_base = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-pre11-b025]", 1
        )[1].split("\n[env:", 1)[0]
        self.assertIn(
            "extends = env:nanoesp32c6-n16-remote-display-wifi-ota-s3-long-b025",
            candidate,
        )
        self.assertIn("MOT_REMOTE_OTA_INTEGRATED_CANDIDATE=1", candidate)
        for flag in (
            "MOT_AWS_IOT=1", "MOT_JOURNEY_ENERGY_COUNTER=1",
            "MOT_BOARD_NETWORK_BM2=1", "MOT_TPMS=1",
            "MOT_BATTERY_MONITOR_MIGRATION_ADDRESS",
            "MOT_REMOTE_OTA_EXPERIMENT=1",
        ):
            self.assertIn(flag, remote_base)
        self.assertNotIn("board_build.embed_files", remote_base)
        self.assertNotIn("MOT_DISPLAY_BLE_OTA_BUNDLE=1", remote_base)
        version = read("firmware/common/system/version.h")
        self.assertIn("C6-001-REV62-REMOTE-OTA-RC1-S3-LONG-B025", version)

    def test_b025_production_profile_uses_downloaded_ota_without_bundle(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        production = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-s3-long-b025-prod]", 1
        )[1].split("\n[env:", 1)[0]
        b025 = platformio.split(
            "[env:nanoesp32c6-n16-b025-prod]", 1
        )[1].split("\n[env:", 1)[0]
        self.assertIn("MOT_REMOTE_OTA_PRODUCTION=1", production)
        self.assertIn("build_unflags =", production)
        self.assertIn("-D MOT_REMOTE_OTA_EXPERIMENT=1", production)
        self.assertIn(
            "extends = env:nanoesp32c6-n16-remote-ota-s3-long-b025-prod",
            b025,
        )
        self.assertNotIn("board_build.embed_files", production)
        self.assertNotIn("MOT_DISPLAY_BLE_OTA_BUNDLE=1", production)
        version = read("firmware/common/system/version.h")
        self.assertIn(
            "C6-001-REV63-AWS-BATMON-TPMS-OTA-S3-LONG-B025", version
        )

    def test_b001_production_profile_supports_displays_at_runtime(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        profile = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-b001-prod]", 1
        )[1].split("\n[env:", 1)[0]
        normal = platformio.split(
            "[env:nanoesp32c6-n16]", 1
        )[1].split("\n[env:", 1)[0]
        remote = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        version = read("firmware/common/system/version.h")

        self.assertIn("extends = env:nanoesp32c6-n16", profile)
        self.assertIn("MOT_REMOTE_OTA_B001=1", normal)
        self.assertIn("MOT_REMOTE_OTA_MULTI_DISPLAY=1", normal)
        self.assertIn("MOT_REMOTE_OTA_PRODUCTION=1", normal)
        self.assertNotIn("MOT_BATTERY_MONITOR_MIGRATION_ADDRESS", normal)
        self.assertNotIn("MOT_REMOTE_OTA_DISPLAY_TARGET", normal)
        self.assertIn('"waveshare-esp32-s3-touch-lcd-185c-v2"', remote)
        self.assertIn('"lilygo-t-display-s3-long"', remote)
        self.assertIn("displayReleaseContract(releaseTarget)", remote)
        self.assertIn("C6-001-REV81-IP-AWS-FIX", version)

    def test_remote_ota_blocks_optional_ble_sensor_scan_for_full_transfer(self):
        remote = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        main = read("firmware/esp32-c6/src/main.cpp")
        priority = remote.split("bool c6RemoteOtaPriorityPending()", 1)[1]

        self.assertIn("volatile bool transferInProgress = false;", remote)
        self.assertIn("transferInProgress = true;", remote)
        self.assertIn("transferInProgress = false;", remote)
        self.assertIn("transferInProgress", priority)
        self.assertIn("if (c6RemoteOtaPriorityPending())", main)
        self.assertIn("c6Bm2DiagStopScan();", main)
        self.assertIn("else\n            c6Bm2DiagLoop();", main)

    def test_remote_ota_has_persistent_local_runtime_switch(self):
        remote = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        header = read("firmware/esp32-c6/src/c6_remote_ota.h")
        main = read("firmware/esp32-c6/src/main.cpp")
        self.assertIn('preferences.getBool("enabled", true)', remote)
        self.assertIn('state = "disabled_policy_guard"', remote)
        self.assertIn('lastReason = "repeated_immediate_jobs_disconnect"', remote)
        self.assertIn('immediateJobsDisconnects >= 2', remote)
        self.assertIn("c6RemoteOtaSetRuntimeEnabled(bool enabled)", header)
        self.assertIn('putBool("enabled", enabled)', remote)
        self.assertIn('state = "disabled_by_user"', remote)
        self.assertIn('normalized == "remote ota disable"', main)
        self.assertIn('normalized == "remote ota enable"', main)

    def test_wifi_path_transition_resets_aws_transport_and_backoff(self):
        aws = read("firmware/esp32-c6/src/c6_aws.cpp")
        shared = read("firmware/shared-libs/MotAwsIot/src/MotAwsIot.cpp")
        header = read("firmware/shared-libs/MotAwsIot/src/MotAwsIot.h")
        self.assertIn("networkPath != activeAwsNetworkPath", aws)
        self.assertIn("c6NetworkProfileName()", aws)
        self.assertIn("c6NetworkBssid()", aws)
        self.assertIn("client.resetNetworkSession()", aws)
        self.assertIn("void resetNetworkSession();", header)
        reset = shared.split("void MotAwsIotClient::resetNetworkSession()", 1)[1]
        reset = reset.split("void MotAwsIotClient::setMinimalBirth", 1)[0]
        self.assertIn("disconnect();", reset)
        self.assertIn("lastReconnectAttemptMs_ = 0", reset)
        self.assertIn("status_.consecutiveConnectFailures = 0", reset)

    def test_adapter_blinks_status_led_during_blocking_ota_download(self):
        remote = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        status = read("firmware/esp32-c6/src/c6_status_led.cpp")
        header = read("firmware/esp32-c6/src/c6_status_led.h")
        self.assertIn("c6StatusLedSetOtaDownload(bool active)", header)
        self.assertIn("OtaDownloadLedScope", remote)
        self.assertIn("c6StatusLedSetOtaDownload(true)", remote)
        self.assertIn("c6StatusLedSetOtaDownload(false)", remote)
        self.assertGreaterEqual(remote.count("c6StatusLedLoop();"), 2)
        self.assertIn("OTA_BLINK_HALF_PERIOD_MS = 250", status)
        self.assertIn("Color{16, 8, 0}", status)

    def test_qualified_displays_have_production_release_profiles(self):
        platformio = read("firmware/mot-display-c6/platformio.ini")
        display_185 = platformio.split(
            "[env:waveshare-esp32-s3-touch-lcd-185c-remote-ota-prod]", 1
        )[1].split("\n[env:", 1)[0]
        display_long = platformio.split(
            "[env:lilygo-t-display-s3-long-remote-ota-prod]", 1
        )[1].split("\n[env:", 1)[0]
        self.assertIn("MOT-DISPLAY-1.85-0.5.6", display_185)
        self.assertIn("MOT-DISPLAY-S3-LONG-1.0.6", display_long)
        self.assertIn("MOT_DISPLAY_PRIVATE_WIFI_OTA=1", display_185)
        self.assertIn("MOT_DISPLAY_PRIVATE_WIFI_OTA=1", display_long)

    def test_s3_long_ota_screen_has_progress_bar(self):
        source = read("firmware/mot-display-c6/src/main_s3_long.cpp")
        self.assertIn("detailOtaProgressBar = lv_bar_create(detail)", source)
        self.assertIn("lv_bar_set_range(detailOtaProgressBar, 0, 100)", source)
        self.assertIn(
            "lv_bar_set_value(detailOtaProgressBar, otaProgress, LV_ANIM_OFF)",
            source,
        )
        self.assertIn(
            "lv_obj_remove_flag(detailOtaProgressBar, LV_OBJ_FLAG_HIDDEN)",
            source,
        )

    def test_remote_display_build_stages_downloaded_image_without_embedding_it(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        section = platformio.split(
            "[env:nanoesp32c6-n16-remote-display-ota-b025]", 1)[1]
        section = section.split("\n[env:", 1)[0]
        remote = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        ble = read("firmware/esp32-c6/src/c6_display_ble.cpp")
        version = read("firmware/common/system/version.h")
        self.assertIn("MOT_REMOTE_DISPLAY_OTA=1", section)
        self.assertIn("MOT_DISPLAY_BLE=1", section)
        self.assertNotIn("board_build.embed_files", section)
        self.assertIn('"/remote-ota/display.bin.tmp"', remote)
        self.assertIn('"/remote-ota/display.bin"', remote)
        self.assertIn("display_stage_commit_failed", remote)
        self.assertIn("c6DisplayBleSetRemoteOtaOffer", remote)
        self.assertIn("display_booted_reported_target_version", remote)
        self.assertIn('remoteOtaFile = LittleFS.open(path, "r")', ble)
        self.assertIn("remoteOtaFile.seek(offset, SeekSet)", ble)
        self.assertIn("readOtaOffer(request.offset", ble)
        self.assertIn("REMOTE-OTA-PRE33-DISPLAY-STAGE-B025", version)

    def test_pre45_private_wifi_build_and_stage_commit_are_explicit(self):
        platformio = read("firmware/esp32-c6/platformio.ini")
        section = platformio.split(
            "[env:nanoesp32c6-n16-remote-display-wifi-ota-b025]", 1)[1]
        section = section.split("\n[env:", 1)[0]
        remote = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        version = read("firmware/common/system/version.h")
        self.assertIn("MOT_REMOTE_DISPLAY_WIFI_OTA=1", section)
        self.assertIn("REMOTE-OTA-PRE45-DISPLAY-WIFI-B025", version)
        self.assertIn('LittleFS.open(kDisplayStagePath, "r")', remote)
        self.assertIn("display stage committed despite false rename result", remote)
        self.assertIn(
            'strcmp(version, identity.firmwareVersion) != 0', remote)
        self.assertIn(
            'queueReport(jobId, "SUCCEEDED",\n'
            '                        "display_booted_reported_target_version")',
            remote,
        )
        completion = remote.split("if (displayCompletionPending)", 1)[1]
        completion = completion.split("if (!wasConnected)", 1)[0]
        self.assertIn("if (reportPending)", completion)
        self.assertIn('state = "waiting_for_display_update"', completion)
        self.assertIn('lastReason = "display_artifact_staged_verified"', completion)
        self.assertIn('"display_update_timeout"', completion)
        self.assertIn("clearDisplayUpdateTransport(true)", completion)
        self.assertIn(
            'pendingJobId, "IN_PROGRESS",\n'
            '                    "display_artifact_staged_verified"',
            remote,
        )
        self.assertIn('"waiting_for_display_identity"', remote)
        self.assertIn('"display_identity_timeout"', remote)
        self.assertIn("kDisplayIdentityWaitMs = 60000", remote)
        self.assertIn("kDisplayCompletionTimeoutMs = 25U * 60U * 1000U", remote)
        validation = remote.split("const char *validateJob", 1)[1]
        validation = validation.split("void c6RemoteOtaSetup", 1)[0]
        self.assertNotIn(
            'if (!identity.valid) return "display_identity_unavailable";',
            validation,
        )
        setup = remote.split("void c6RemoteOtaSetup", 1)[1]
        setup = setup.split("bool c6RemoteOtaHandleAwsMessage", 1)[0]
        self.assertIn("LittleFS.remove(kDisplayStageTemporaryPath)", setup)
        self.assertIn("LittleFS.remove(kDisplayStagePath)", setup)

        wifi_ota = read("firmware/esp32-c6/src/c6_display_wifi_ota.cpp")
        display_ble = read("firmware/esp32-c6/src/c6_display_ble.cpp")
        self.assertIn("c6DisplayWifiOtaPeerReconnected()", display_ble)
        self.assertIn("if (peerReconnected)", wifi_ota)
        self.assertIn("c6CloudWorkerReleaseDisplayOtaPause()", wifi_ota)

    def test_pre45_display_polling_does_not_block_ui_or_settings_timeout(self):
        server = read("firmware/esp32-c6/src/c6_display_ble.cpp")
        client = read("firmware/mot-display-c6/src/mot_ble_client.cpp")
        display = read("firmware/mot-display-c6/src/main_s3_185c.cpp")
        long_display = read("firmware/mot-display-c6/src/main_s3_long.cpp")
        self.assertIn(
            "BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY",
            server,
        )
        self.assertIn('xTaskCreateWithCaps(pollWorker, "mot-ble-poll"', client)
        self.assertIn("if (connected && !connectWorkerRunning && !otaRunning)", client)
        self.assertIn("while (pollIoActive", client)
        self.assertIn(
            "if (currentPage == Page::Settings) lastPageSelectionMs = pressedAtMs",
            display,
        )
        self.assertIn(
            "if (currentPage == Page::Settings) lastPageSelectionMs = buttonPressedAtMs",
            display,
        )
        self.assertIn("lastInteractionMs = now;", long_display)
        self.assertIn("lastInteractionMs = millis();", long_display)
        self.assertIn("!pressed && wasPressed && !statusHoldHandled", long_display)
        self.assertIn("otaAvailable && heldMs >= kOtaHoldMs", long_display)
        self.assertIn("pressed && wasPressed && !statusHoldHandled", long_display)
        self.assertIn("now - pressedAt >= kOtaHoldMs", long_display)
        self.assertIn("!statusPairingHoldEvaluated", long_display)
        self.assertIn("now - pressedAt >= kPairingHoldMs", long_display)
        self.assertIn(
            'label(detail, "NICHT AUSSCHALTEN\\nDATENFUNK PAUSIERT",',
            long_display,
        )
        self.assertIn("&lv_font_montserrat_20, 0xFFB000", long_display)
        long_board = read("firmware/mot-display-c6/src/s3_long_board.cpp")
        backlight_on = long_board.index("applyBacklight(100);")
        panel_reset = long_board.index("digitalWrite(kReset, HIGH);")
        self.assertLess(backlight_on, panel_reset)
        self.assertIn("delay(250);", long_board[backlight_on:panel_reset])
        self.assertGreater(long_board.count("applyBacklight(100);"), 1)
        self.assertIn("esp_reset_reason() == ESP_RST_SW", long_board)
        self.assertIn("sendCommand(0x01);", long_board)
        self.assertIn("software-reset recovery applied", long_board)
        self.assertIn("LV_ALIGN_TOP_MID, 0, 190", display)
        self.assertIn("LV_ALIGN_TOP_MID, 0, 255", display)
        self.assertLess(
            display.index("LV_ALIGN_TOP_MID, 0, 190"),
            display.index("LV_ALIGN_TOP_MID, 0, 255"),
        )

    def test_isolated_stack_scopes_jobs_policy_to_exact_thing(self):
        template = read("cloud/aws/remote-ota/template.yaml")
        self.assertIn("EnableJobCreation", template)
        self.assertIn('Default: "false"', template)
        self.assertIn("AllowlistedCertificateArn", template)
        self.assertIn("AWS::IoT::PolicyPrincipalAttachment", template)
        self.assertIn("things/${!iot:Connection.Thing.ThingName}/jobs", template)
        self.assertNotIn("things/${AllowlistedThingName}/jobs", template)
        self.assertNotIn("topicfilter/$aws/things/*", template)
        create_job = template.split("Action: iot:CreateJob", 1)[1].split(
            "Action: iot:DescribeThing", 1)[0]
        self.assertIn("job/mot-remote-ota-*", create_job)
        self.assertIn("thing/${AllowlistedThingName}", create_job)

    def test_disabled_lambda_fails_before_artifact_access(self):
        handler = read("cloud/aws/remote-ota/function/handler.py")
        disabled = handler.index('raise ValueError("job_creation_disabled")')
        artifact = handler.index('document = dict(request.get("jobDocument")')
        self.assertLess(disabled, artifact)

    def test_lambda_matches_s3_length_and_digest_metadata(self):
        handler = read("cloud/aws/remote-ota/function/handler.py")
        self.assertIn('head.get("ContentLength") != expected_size', handler)
        self.assertIn('get("sha256") != expected_sha256', handler)

    def test_kms_signing_key_and_device_trust_anchor_are_explicit(self):
        template = read("cloud/aws/remote-ota/template.yaml")
        handler = read("cloud/aws/remote-ota/function/handler.py")
        firmware = read("firmware/esp32-c6/src/c6_remote_ota.cpp")
        self.assertIn("KeySpec: ECC_NIST_P256", template)
        self.assertIn("KeyUsage: SIGN_VERIFY", template)
        self.assertIn("Action: kms:Sign", template)
        self.assertIn('SigningAlgorithm="ECDSA_SHA_256"', handler)
        self.assertIn("canonical_release_bytes(document)", handler)
        self.assertIn("-----BEGIN PUBLIC KEY-----", firmware)
        self.assertIn("mbedtls_pk_verify", firmware)


if __name__ == "__main__":
    unittest.main()
