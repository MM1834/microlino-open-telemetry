import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DASHBOARD = ROOT / "build" / "dashboard" / "current"
HTML = (DASHBOARD / "lite" / "index.html").read_text(encoding="utf-8")
JS = (DASHBOARD / "js" / "lite.js").read_text(encoding="utf-8")
CSS = (DASHBOARD / "css" / "lite.css").read_text(encoding="utf-8")
INDEX = (DASHBOARD / "index.html").read_text(encoding="utf-8")
I18N = (DASHBOARD / "js" / "i18n.js").read_text(encoding="utf-8")
DRIVE_HTML = (DASHBOARD / "lite" / "drive" / "index.html").read_text(encoding="utf-8")
DRIVE_JS = (DASHBOARD / "js" / "lite-drive.js").read_text(encoding="utf-8")
DRIVE_CSS = (DASHBOARD / "css" / "lite-drive.css").read_text(encoding="utf-8")


class MotLiteDashboardContractTests(unittest.TestCase):
    def test_page_is_integrated_and_uses_shared_authenticated_provider(self):
        self.assertIn('href="lite/" data-portal-screen="lite"', INDEX)
        self.assertIn('id="dashboard-language"', HTML)
        self.assertIn("MOTAuth?.create", JS)
        self.assertIn("MOTDataProviders.create('aws-backend'", JS)
        self.assertIn("provider.getVehicles()", JS)
        self.assertIn("provider.selectVehicle(vehicleId)", JS)

    def test_page_uses_only_wican_decoder_cloud_telemetry(self):
        for topic in (
            "bms/soc_display", "bms/standard_soc", "bms/vehicle_power_w",
            "charging/plugged", "charging/is_charging", "status/online",
            "system/heartbeat", "bms/pack_voltage", "bms/pack_current",
            "bms/pack_power_w", "bms/soc_internal", "bms/soh_percent",
            "bms/cell_min_mv", "bms/cell_max_mv", "bms/cell_delta_mv",
            "bms/is_regenerating", "bms/is_discharging",
        ):
            self.assertIn(topic, JS)
        for unsupported in (
            "display/speed", "display/odometer", "location/latitude",
            "getCurrentJourney", "getRangeForecast", "getHistory",
        ):
            self.assertNotIn(unsupported, JS)

    def test_rev10_adapter_information_is_complete(self):
        for topic in (
            "system/device_id", "system/board", "system/firmware_version",
            "system/can1_profile", "system/can2_profile", "system/ip_address",
        ):
            self.assertIn(topic, JS)
        for field in (
            "lite-device-id", "lite-board", "lite-firmware", "lite-can1",
            "lite-can2", "lite-ip",
        ):
            self.assertIn(f'id="{field}"', HTML)

    def test_rev12_supply_information_is_shown_in_both_dashboards(self):
        app = (DASHBOARD / "js" / "app.js").read_text(encoding="utf-8")
        for topic in ("system/supply_voltage", "system/supply_undervoltage"):
            self.assertIn(topic, JS)
            self.assertIn(topic, app)
        for field in ("lite-supply-voltage", "lite-supply-status"):
            self.assertIn(f'id="{field}"', HTML)
        for field in ("vehicle-supply-voltage", "vehicle-supply-status", "vehicle-supply-updated"):
            self.assertIn(f'id="{field}"', INDEX)
        self.assertIn("voltage >= 6 && voltage <= 18", app)
        self.assertIn("supplyVoltage >= 6 && supplyVoltage <= 18", JS)
        self.assertIn("warning-text", CSS)

    def test_soc_resolution_keeps_v1_and_v2_separate(self):
        self.assertIn("const SOC_KEYS = ['bms/soc_display', 'bms/standard_soc'];", JS)
        self.assertIn("b.at - a.at || a.priority - b.priority", JS)
        self.assertIn("'V1 Anzeige-SoC'", JS)
        self.assertIn("'V2 BMS-SoC'", JS)

    def test_four_languages_and_responsive_surface_are_present(self):
        for language in ("de", "en", "fr", "it"):
            self.assertIn(f'<option value="{language}">', HTML)
        for translation in (
            "WiCAN · standard CAN telemetry", "WiCAN · télémétrie CAN standard",
            "WiCAN · telemetria CAN standard",
        ):
            self.assertIn(translation, I18N)
        self.assertIn("@media(max-width:760px)", CSS)

    def test_separate_drive_view_preserves_the_accepted_detail_dashboard(self):
        self.assertIn('href="drive/" class="quiet-link" data-portal-screen="lite-drive"', HTML)
        self.assertIn('class="lite-header-nav"', HTML)
        self.assertIn('.lite-header-nav{grid-column:1/-1;justify-content:stretch}', CSS)
        self.assertIn('id="lite-drive-content"', DRIVE_HTML)
        self.assertIn('href="../" class="quiet-link" data-portal-screen="lite"', DRIVE_HTML)
        self.assertIn("MOTDataProviders.create('aws-backend'", DRIVE_JS)
        self.assertNotIn("lite-drive", JS)

    def test_drive_view_keeps_only_visible_driving_values(self):
        for field in (
            "lite-drive-power", "lite-drive-soc", "lite-drive-charging-state",
            "lite-drive-voltage", "lite-drive-current", "lite-drive-connection",
        ):
            self.assertIn(f'id="{field}"', DRIVE_HTML)
        for unsupported in (
            "display/speed", "display/odometer", "location/", "getCurrentJourney",
            "getRangeForecast", "getHistory", "supply_voltage", "12V", "12 V",
        ):
            self.assertNotIn(unsupported, DRIVE_JS + DRIVE_HTML)
        self.assertIn("@media(max-width:560px)", DRIVE_CSS)

    def test_drive_view_has_resilient_screen_wake_lock(self):
        self.assertIn('id="lite-drive-wake-lock"', DRIVE_HTML)
        self.assertIn("navigator.wakeLock.request('screen')", DRIVE_JS)
        self.assertIn("document.addEventListener('visibilitychange'", DRIVE_JS)
        self.assertIn("window.addEventListener('pagehide'", DRIVE_JS)
        self.assertIn("state.wakeLockWanted", DRIVE_JS)

    def test_drive_view_is_available_in_all_four_languages(self):
        for language in ("de", "en", "fr", "it"):
            self.assertIn(f'<option value="{language}">', DRIVE_HTML)
        for translation in ("MOT Lite Drive", "Conduite MOT Lite", "Guida MOT Lite"):
            self.assertIn(translation, I18N)


if __name__ == "__main__":
    unittest.main()
