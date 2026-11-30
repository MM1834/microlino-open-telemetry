import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


class TpmsStreamContractTest(unittest.TestCase):
    def test_tpms_is_part_of_canonical_n16_production_profile(self):
        platformio = (ROOT / "firmware/esp32-c6/platformio.ini").read_text()
        production = platformio.split("[env:nanoesp32c6-n16]", 1)[1].split(
            "[env:nanoesp32c6-n16-display-ble]", 1
        )[0]
        b025 = platformio.split("[env:nanoesp32c6-n16-b025-prod]", 1)[1].split(
            "[env:nanoesp32c6-n16-board-network-prod]", 1
        )[0]
        remote_ota = platformio.split(
            "[env:nanoesp32c6-n16-remote-ota-pre11-b025]", 1
        )[1].split("[env:nanoesp32c6-n16-remote-display-ota-b025]", 1)[0]
        self.assertIn("-D MOT_TPMS=1", production)
        self.assertNotIn("-D MOT_TPMS=1", b025)
        self.assertIn(
            "extends = env:nanoesp32c6-n16-remote-ota-s3-long-b025-prod", b025
        )
        self.assertIn("-D MOT_TPMS=1", remote_ota)

    def test_adapter_publishes_only_assigned_fresh_sensor_snapshot(self):
        tpms = (ROOT / "firmware/esp32-c6/src/c6_tpms.cpp").read_text()
        display = (ROOT / "firmware/esp32-c6/src/c6_display_ble.cpp").read_text()
        for publisher in ("c6_aws.cpp", "c6_local_mqtt.cpp"):
            source = (ROOT / "firmware/esp32-c6/src" / publisher).read_text()
            self.assertIn("c6TpmsSnapshot()", source)
            self.assertIn("vehicle/tyre_pressure_front_left", source)
            self.assertIn("lowPressureAlarm", source)
        self.assertIn("kCurrentMs = 10U * 60U * 1000U", tpms)
        self.assertIn("kRetainedMs = 60U * 60U * 1000U", tpms)
        self.assertIn("ageMs > kRetainedMs", tpms)
        self.assertIn("target.stale = ageMs > kCurrentMs", tpms)
        self.assertIn("addresses[wheel].equalsIgnoreCase(sensor.address)", tpms)
        self.assertIn("protocols[wheel].equalsIgnoreCase", tpms)
        self.assertIn("c6TpmsSnapshot()", display)
        self.assertIn("kTyreRearRightStale", display)

    def test_cloud_contract_invalidates_after_boot_and_carries_age(self):
        for publisher in ("c6_aws.cpp", "c6_local_mqtt.cpp"):
            source = (ROOT / "firmware/esp32-c6/src" / publisher).read_text()
            self.assertIn("tyre_pressure_rear_right_valid", source)
            self.assertIn("tyre_pressure_rear_right_stale", source)
            self.assertIn("tyre_pressure_rear_right_age_s", source)
            self.assertIn("tyreSource.wheels[index].sourceAgeSeconds", source)

    def test_dashboard_distinguishes_retained_from_current_pressure(self):
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        css = (ROOT / "build/dashboard/current/css/dashboard.css").read_text()
        self.assertIn("`${topic}_valid`", app)
        self.assertIn("`${topic}_stale`", app)
        self.assertIn("`${topic}_age_s`", app)
        self.assertIn('data-pressure-stale', app)
        self.assertIn('[data-pressure-stale="true"]', css)

    def test_thresholds_are_shared_by_all_display_variants(self):
        protocol = (ROOT / "firmware/common/display/mot_display_ble_protocol.h").read_text()
        self.assertIn("kTyreLowAlarmKpa = 170", protocol)
        self.assertIn("kTyreHighWarningKpa = 200", protocol)
        for source_name in ("main.cpp", "main_s3_dualeye_128.cpp", "main_s3_185c.cpp"):
            source = (ROOT / "firmware/mot-display-c6/src" / source_name).read_text()
            self.assertIn("kTyreLowAlarmKpa", source)
            self.assertIn("kTyreHighWarningKpa", source)

    def test_non_touch_display_has_vehicle_board_page_without_history(self):
        source = (ROOT / "firmware/mot-display-c6/src/main.cpp").read_text()
        self.assertIn("DisplayPage::VehicleBoard", source)
        self.assertIn("renderVehicleBoard", source)
        self.assertIn("motDataSourceLatestVehicleBoardNetwork", source)
        self.assertNotIn("KEIN 12-V-VERLAUF", source)

    def test_normal_scan_is_bounded_and_pairing_keeps_full_window(self):
        source = (ROOT / "firmware/esp32-c6/src/c6_bm2_diag.cpp").read_text()
        self.assertIn("kScanDurationSeconds = 45", source)
        self.assertIn("setAdvertisedDeviceCallbacks(&advertisedDeviceCallbacks, false, true)", source)
        self.assertIn("c6Bm2DiagStartScan(kPairingWindowMs / 1000U)", source)

    def test_dashboard_uses_requested_red_normal_amber_ranges(self):
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        self.assertIn("pressure <= 1.70", app)
        self.assertIn("pressure > 2.00", app)
        self.assertIn("≤ 1,70 bar", html)
        self.assertIn("1,71–2,00 bar", html)
        self.assertIn("&gt; 2,00 bar", html)
        self.assertNotIn("simulierte Adapterwerte", html)

    def test_board_voltage_restart_and_retention_contract(self):
        bm2 = (ROOT / "firmware/esp32-c6/src/c6_bm2_diag.cpp").read_text()
        protocol = (ROOT / "firmware/common/display/mot_display_ble_protocol.h").read_text()
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        cloud = (ROOT / "cloud/aws/foundation/template.yaml").read_text()
        for publisher in ("c6_aws.cpp", "c6_local_mqtt.cpp"):
            source = (ROOT / "firmware/esp32-c6/src" / publisher).read_text()
            self.assertIn('system/supply_voltage_valid', source)
            self.assertIn('system/supply_voltage_stale', source)
        self.assertIn("kCurrentMs = 5U * 60U * 1000U", bm2)
        self.assertIn("kRetainedMs = 60U * 60U * 1000U", bm2)
        self.assertIn("kBoardVoltageStale", protocol)
        self.assertIn("system/supply_voltage_valid", app)
        self.assertIn("system/supply_voltage_stale", app)
        self.assertIn("metadataCurrent", app)
        self.assertIn('system/supply_voltage_valid', cloud)


if __name__ == "__main__":
    unittest.main()
