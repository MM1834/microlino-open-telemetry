import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
DECODER = (ROOT / "firmware/common/decoders/decoder_display_can.cpp").read_text()
AWS = (ROOT / "firmware/esp32-c6/src/c6_aws.cpp").read_text()
LOCAL = (ROOT / "firmware/esp32-c6/src/c6_local_mqtt.cpp").read_text()
MAIN_HTML = (ROOT / "build/dashboard/current/index.html").read_text()
MAIN_JS = (ROOT / "build/dashboard/current/js/app.js").read_text()
DRIVE_HTML = (ROOT / "build/dashboard/current/drive/index.html").read_text()


class VehicleAccessContractTests(unittest.TestCase):
    def test_display_can_decoder_has_evidence_bounded_lock_semantics(self):
        self.assertIn("case 0x601", DECODER)
        self.assertIn("(b[0] & 0x80)", DECODER)
        self.assertIn("raw == 0x01", DECODER)
        self.assertIn("raw == 0x02", DECODER)
        self.assertIn("lockSuppressedByCharging", DECODER)

    def test_c6_publishes_validity_separately_on_both_transports(self):
        for source in (AWS, LOCAL):
            self.assertIn('"access/central_lock_valid"', source)
            self.assertIn('"access/central_locked"', source)
            self.assertIn('"access/door_open"', source)

    def test_dashboard_warns_without_claiming_physical_security(self):
        self.assertIn('id="access-status"', MAIN_HTML)
        self.assertIn('id="drive-access-status"', DRIVE_HTML)
        self.assertIn("Schlossstatus nicht bestätigt", MAIN_JS)
        self.assertIn("Beim Laden kann der gemeldete Zustand stehen bleiben", MAIN_JS)
        self.assertIn("stopped ? 'warning' : 'unlocked'", MAIN_JS)

    def test_dynamic_access_state_rerenders_on_language_change(self):
        language_handler = MAIN_JS.split(
            "window.addEventListener('mot-language-change', () => {", 1
        )[1].split("});", 1)[0]
        self.assertIn("renderAccessStatus();", language_handler)
        drive_js = (ROOT / "build/dashboard/current/js/drive.js").read_text()
        self.assertIn("window.addEventListener('mot-language-change',render)", drive_js)
        self.assertIn("`${state.vehicleId} · `", drive_js)


if __name__ == "__main__":
    unittest.main()
