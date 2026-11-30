import csv
import io
import pathlib
import re
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
LITE = ROOT / "firmware" / "wican-lite"
SRC = LITE / "src"


class WicanLiteContractTests(unittest.TestCase):
    def source(self, name):
        return (SRC / name).read_text(encoding="utf-8")

    def all_source(self):
        return "\n".join(
            path.read_text(encoding="utf-8")
            for path in sorted(SRC.glob("*"))
            if path.suffix in {".cpp", ".h"}
        )

    def test_is_independent_single_c3_environment(self):
        ini = (LITE / "platformio.ini").read_text(encoding="utf-8")
        self.assertEqual(ini.count("[env:wican-lite-esp32c3]"), 1)
        self.assertIn("board = esp32-c3-devkitm-1", ini)
        self.assertIn("board_upload.flash_size = 4MB", ini)
        self.assertNotIn("esp32-c6", ini.lower())

    def test_dual_ota_geometry_is_retained(self):
        rows = []
        text = (LITE / "partitions_4mb.csv").read_text(encoding="utf-8")
        for row in csv.reader(io.StringIO(text)):
            if row and not row[0].lstrip().startswith("#"):
                rows.append([cell.strip() for cell in row])
        apps = {row[2]: row for row in rows if row[1] == "app"}
        self.assertEqual(set(apps), {"ota_0", "ota_1"})
        self.assertEqual(apps["ota_0"][4], "1740K")
        self.assertEqual(apps["ota_1"][4], "1740K")

    def test_can_is_strictly_receive_only_and_allowlisted(self):
        source = self.source("lite_can.cpp")
        self.assertIn("TWAI_MODE_LISTEN_ONLY", source)
        self.assertIn("general.tx_queue_len = 0", source)
        self.assertRegex(source, r"id == 0x18D.*id == 0x48D.*id == 0x4AD.*id == 0x700")
        self.assertRegex(source, r"id == 0x1B0.*id == 0x1B1.*id == 0x2BA")
        self.assertRegex(source, r"id == 0x60D.*id == 0x610")
        forbidden = ("twai_" + "transmit", "isotp", "iso_tp", "uds_", "obd_")
        lowered = self.all_source().lower()
        for token in forbidden:
            self.assertNotIn(token, lowered)

    def test_can_monitor_is_explicit_rate_limited_and_passive(self):
        can = self.source("lite_can.cpp")
        main = self.source("main.cpp")
        self.assertIn('value == "can monitor on"', main)
        self.assertIn('value == "can monitor off"', main)
        self.assertIn("millis() - lastMonitorMs[slot] < 1000", can)
        self.assertIn('message.identifier == 0x18D', can)
        self.assertIn('message.identifier == 0x700', can)
        self.assertIn('telemetry.bms.plugged ? "yes" : "no"', can)
        self.assertIn("TWAI_MODE_LISTEN_ONLY", can)

    def test_v1_decoder_is_shared_without_lite_reimplementation(self):
        can = self.source("lite_can.cpp")
        shared = (
            ROOT / "firmware/common/decoders/decoder_standard_can_v1_pioneer.cpp"
        ).read_text(encoding="utf-8")
        self.assertIn("decoderStandardCanV1PioneerHandleFrame(frame)", can)
        self.assertIn('"decoders/decoder_standard_can_v1_pioneer.h"', can)
        self.assertIn("PIONEER_RULES", shared)
        self.assertNotIn("0.3f", can)
        self.assertNotIn("data[6] == 0x20", can)

    def test_can_profile_is_persistent_and_defaults_to_v1(self):
        config_h = self.source("lite_config.h")
        config_cpp = self.source("lite_config.cpp")
        main = self.source("main.cpp")
        self.assertIn("LiteCanProfile::V1", config_h)
        self.assertIn('getString("canProf", "v1")', config_cpp)
        self.assertIn('putString("canProf"', config_cpp)
        self.assertIn('value == "can profile v1"', main)
        self.assertIn('value == "can profile v2"', main)
        self.assertIn("ESP.restart()", main)

    def test_v2_profile_uses_shared_decoder_and_confirmed_ids(self):
        can = self.source("lite_can.cpp")
        bridge = self.source("common_bridge.cpp")
        self.assertIn("decoderStandardCanV2HandleFrame(frame)", can)
        self.assertIn('"decoders/decoder_standard_can_v2.h"', can)
        self.assertIn("decoder_standard_can_v2.cpp", bridge)
        for identifier in ("0x1B0", "0x1B1", "0x2BA", "0x60D", "0x610"):
            self.assertIn(identifier, can)

    def test_can_diag_separates_reception_decode_rejection_and_cloud_scope(self):
        can = self.source("lite_can.cpp")
        main = self.source("main.cpp")
        self.assertIn('value == "can diag"', main)
        self.assertIn("liteCanPrintDiagnostics()", main)
        for marker in (
            "rx_total=", "driver_errors=", "format_rejected=", "non_allowlisted=",
            "id=0x%03lX frames=", "reject_pack=", "reject_current=", "rejected=",
            "CAN DIAG cloud=%s", "bms/soc_display", "bms/standard_soc",
            "local_only=cell_A,cell_B",
        ):
            self.assertIn(marker, can)
        for identifier in ("0x18D", "0x48D", "0x4AD", "0x700"):
            self.assertIn(identifier, can)
        self.assertIn("TWAI_MODE_LISTEN_ONLY", can)
        self.assertIn("general.tx_queue_len = 0", can)

    def test_abrp_lite_uses_official_v2_telemetry_contract(self):
        source = self.source("lite_abrp.cpp")
        payload_body = re.search(
            r"String litePayload\(\)\s*\{(?P<body>.*?)\n\}", source, re.DOTALL
        ).group("body")
        self.assertIn("https://api.iternio.com/2/app/tlm", source)
        self.assertIn('http.addHeader("X-API-KEY", request->apiKey)', source)
        self.assertIn('http.addHeader("X-TLM-TOKEN", request->token)', source)
        self.assertIn("http.POST(request->body)", source)
        self.assertIn('\\"provider\\":\\"APP_OBD\\"', payload_body)
        self.assertIn('\\"soc\\"', payload_body)
        self.assertIn('\\"frac\\"', payload_body)
        self.assertIn('\\"power\\"', payload_body)
        self.assertIn('\\"w\\"', payload_body)
        self.assertIn('\\"chargingState\\"', payload_body)
        self.assertIn("%Y-%m-%dT%H:%M:%SZ", source)
        self.assertNotIn("/1/tlm/send", source)
        self.assertNotIn('\\"speed\\"', payload_body)
        self.assertNotIn('\\"lat\\"', payload_body)
        self.assertNotIn('\\"lon\\"', payload_body)

    def test_cloud_topic_set_covers_decoder_values_without_unsupported_sources(self):
        source = self.source("lite_aws.cpp")
        self.assertIn("client.setMinimalBirth(true)", source)
        topics = set(re.findall(r'values\["([^"]+)"\]', source))
        self.assertEqual(topics, {
            "bms/soc_display", "charging/plugged", "charging/is_charging",
            "bms/vehicle_power_w", "bms/standard_soc",
            "bms/pack_voltage", "bms/soc_internal", "bms/soh_percent",
            "bms/pack_current", "bms/pack_power_w", "bms/is_regenerating",
            "bms/is_discharging", "bms/cell_min_mv", "bms/cell_max_mv",
            "bms/cell_delta_mv", "system/supply_voltage",
            "system/supply_voltage_valid", "system/supply_voltage_stale",
            "system/supply_undervoltage", "system/supply_voltage_source",
            "system/supply_voltage_source_age_s",
            "vehicle/vcu_software_version",
        })
        for unsupported in ("display/speed_kmh", "display/odometer_km", "location/"):
            self.assertNotIn(unsupported, source)

    def test_minimal_birth_includes_portal_adapter_information(self):
        aws = self.source("lite_aws.cpp")
        shared = (
            ROOT / "firmware/shared-libs/MotAwsIot/src/MotAwsIot.cpp"
        ).read_text(encoding="utf-8")
        self.assertIn("value.board = MOT_BOARD", aws)
        self.assertIn('"standard_can_v1_pioneer"', aws)
        self.assertIn('"standard_can_v2"', aws)
        self.assertIn('value.can2Profile = "disabled"', aws)
        for topic in (
            "system/device_id",
            "system/board",
            "system/firmware_version",
            "system/can1_profile",
            "system/can2_profile",
            "system/ip_address",
        ):
            minimal = re.search(
                r"if \(minimalBirth_\) \{(?P<body>.*?)\n\s*\}", shared, re.DOTALL
            ).group("body")
            self.assertIn(f'publish("{topic}"', minimal)

    def test_abrp_soc_follows_selected_profile(self):
        source = self.source("lite_abrp.cpp")
        self.assertIn("liteConfig.canProfile == LiteCanProfile::V2", source)
        self.assertIn("telemetry.bms.socPercent : telemetry.bms.socDisplay", source)
        self.assertIn("telemetry.bms.standardSocValid : telemetry.bms.pioneerSocValid", source)

    def test_tls_gate_is_shared_by_both_services(self):
        abrp = self.source("lite_abrp.cpp")
        aws = self.source("lite_aws.cpp")
        self.assertIn("liteTlsTryAcquire(LiteTlsOwner::Abrp)", abrp)
        self.assertIn("liteTlsRelease(LiteTlsOwner::Abrp)", abrp)
        self.assertIn("liteTlsTryAcquire(LiteTlsOwner::Aws)", aws)
        self.assertIn("liteTlsRelease(LiteTlsOwner::Aws)", aws)
        self.assertIn("liteAwsPauseForAbrp()", abrp)
        self.assertIn("client.disconnect()", aws)
        self.assertIn("preparing: AWS paused for ABRP TLS", abrp)
        shared_aws = (
            ROOT / "firmware/shared-libs/MotAwsIot/src/MotAwsIot.cpp"
        ).read_text(encoding="utf-8")
        self.assertIn("secureClient_.stop()", shared_aws)

    def test_abrp_status_reports_last_transmitted_soc_and_time(self):
        abrp = self.source("lite_abrp.cpp")
        self.assertIn('" lastSoc="', abrp)
        self.assertIn('" lastUtc="', abrp)
        self.assertIn("HTTPClient in an inner scope", abrp)
        self.assertLess(abrp.index("HTTPClient http"), abrp.index("vTaskDelete(nullptr)"))

    def test_v1_soc_is_exclusively_display_correlated_48d(self):
        shared = (
            ROOT / "firmware/common/decoders/decoder_standard_can_v1_pioneer.cpp"
        ).read_text(encoding="utf-8")
        can = self.source("lite_can.cpp")
        self.assertIn("telemetry.bms.socDisplay = frame.data[7]", shared)
        self.assertIn("telemetry.bms.standardSocValid = false", shared)
        self.assertIn("telemetry.bms.socPercent = NAN", shared)
        self.assertIn("byte7_raw=%u", can)

    def test_rev4_local_webui_is_authenticated_and_configures_only_standard_can(self):
        web = self.source("lite_web.cpp")
        main = self.source("main.cpp")
        bridge = self.source("common_bridge.cpp")
        self.assertIn("MOT-LITE-WICAN-001-REV14", web)
        self.assertIn("LocalWebSecurity::authenticate", web)
        self.assertIn("LocalWebSecurity::requireSameOrigin", web)
        self.assertIn('name=\'canProfile\'', web)
        self.assertIn("V1 / Pioneer", web)
        self.assertIn("V2 / large battery", web)
        self.assertNotIn("CAN2", web)
        self.assertIn("liteWebSetup()", main)
        self.assertIn("liteWebLoop()", main)
        self.assertIn("local_web_security.cpp", bridge)
        self.assertIn("local_ota.cpp", bridge)

    def test_rev12_supply_measurement_is_local_filtered_and_decoder_independent(self):
        supply = self.source("lite_supply.cpp")
        aws = self.source("lite_aws.cpp")
        main = self.source("main.cpp")
        self.assertIn("SUPPLY_ADC_PIN = 4", supply)
        self.assertIn("SAMPLE_COUNT = 9", supply)
        self.assertIn("DIVIDER_RATIO = 116.0f / 16.0f", supply)
        self.assertIn("UNDERVOLTAGE_ENTER_V = 11.8f", supply)
        self.assertIn("UNDERVOLTAGE_EXIT_V = 12.2f", supply)
        self.assertIn("QUALIFY_MS = 60000", supply)
        self.assertIn('values["system/supply_voltage"]', aws)
        self.assertIn('values["system/supply_undervoltage"]', aws)
        self.assertIn("liteSupplyLoop();", main)
        self.assertNotIn("LiteCanProfile", supply)

    def test_rev14_v1_vcu_version_uses_shared_decoder_and_stays_profile_scoped(self):
        shared = (
            ROOT / "firmware/common/decoders/decoder_standard_can_v1_pioneer.cpp"
        ).read_text(encoding="utf-8")
        can = self.source("lite_can.cpp")
        aws = self.source("lite_aws.cpp")
        web = self.source("lite_web.cpp")
        self.assertIn("frame.id == 0x700", shared)
        self.assertIn("telemetry.vehicleSoftware.vcuMajor = frame.data[1]", shared)
        self.assertIn("telemetry.vehicleSoftware.vcuMinor = frame.data[0]", shared)
        self.assertIn("id == 0x700", can)
        self.assertIn('values["vehicle/vcu_software_version"]', aws)
        self.assertIn("liteConfig.canProfile == LiteCanProfile::V1", aws)
        self.assertIn('\\"vcuSoftwareVersion\\"', web)
        for unsupported in ("0x606", "0x604", "0x0AC"):
            self.assertNotIn(unsupported, can)

    def test_soh_is_exposed_only_for_v2(self):
        web = self.source("lite_web.cpp")
        self.assertIn("if (v2) out += \",\\\"soh\\\":\"", web)
        self.assertIn("telemetry.bms.sohValid", web)

    def test_setup_fallback_ap_and_password_recovery_are_present(self):
        network = self.source("lite_network.cpp")
        config = self.source("lite_config.cpp")
        main = self.source("main.cpp")
        self.assertIn("if (!liteConfigAdminConfigured()) startAp()", network)
        self.assertIn("retryLater", network)
        self.assertIn("startAp();", network)
        self.assertIn("LocalWebSecurity::generateRecoveryPassword()", config)
        self.assertIn('value == "admin recover"', main)

    def test_c3_device_id_uses_the_displayed_mac_suffix(self):
        device_id = (ROOT / "firmware/common/system/device_id.cpp").read_text(encoding="utf-8")
        self.assertIn("defined(CONFIG_IDF_TARGET_ESP32C3)", device_id)
        self.assertIn("(mac >> 24) & 0xFFFFFF", device_id)
        self.assertIn('"%02X%02X%02X"', device_id)

    def test_home_and_optional_mobile_wifi_are_supported_without_local_cache(self):
        config = self.source("lite_config.h")
        web = self.source("lite_web.cpp")
        self.assertIn("wifi2Ssid", config)
        self.assertIn("Mobile hotspot SSID (optional)", web)
        self.assertNotIn("offlineCache", self.all_source())

    def test_rev5_led_status_contract(self):
        led = self.source("lite_status_led.cpp")
        main = self.source("main.cpp")
        self.assertIn("BLUE_PIN = 7", led)
        self.assertIn("GREEN_PIN = 8", led)
        self.assertIn("YELLOW_PIN = 9", led)
        self.assertIn("GREEN_ACTIVE_HIGH = false", led)
        self.assertIn("YELLOW_ACTIVE_HIGH = false", led)
        self.assertIn("now % 5000 >= 100", led)
        self.assertIn("liteAwsConnected()", led)
        self.assertIn("liteAbrpHealthy()", led)
        self.assertIn("liteNetworkApActive()", led)
        self.assertIn("liteCanAlert()", led)
        self.assertIn("age < 100 || (age >= 200 && age < 300)", led)
        self.assertIn("liteStatusLedSetup()", main)
        self.assertIn("liteStatusLedLoop()", main)

    def test_abrp_health_requires_recent_http_200(self):
        abrp = self.source("lite_abrp.cpp")
        self.assertIn("lastHttpCode == 200", abrp)
        self.assertIn("HEALTH_MAX_AGE_MS = 150000", abrp)
        self.assertIn("failureSequence = failureSequence + 1", abrp)


if __name__ == "__main__":
    unittest.main()
