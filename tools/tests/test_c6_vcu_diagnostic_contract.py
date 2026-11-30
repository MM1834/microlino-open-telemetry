import pathlib
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
PLATFORMIO = (ROOT / "firmware/esp32-c6/platformio.ini").read_text(encoding="utf-8")
DUAL_CAN = (ROOT / "firmware/esp32-c6/src/c6_dual_can.cpp").read_text(encoding="utf-8")
DIAGNOSTIC = (ROOT / "firmware/esp32-c6/src/c6_vcu_diagnostic.cpp").read_text(encoding="utf-8")
LOCK_DIAGNOSTIC = (ROOT / "firmware/esp32-c6/src/c6_lock_discovery.cpp").read_text(encoding="utf-8")
VERSION = (ROOT / "firmware/common/system/version.h").read_text(encoding="utf-8")


class C6VcuDiagnosticContractTest(unittest.TestCase):
    def test_b025_diagnostic_target_enables_vcu_capture(self):
        section = PLATFORMIO.split("[env:nanoesp32c6-n16-soc-diagnostic]", 1)[1]
        section = section.split("[env:", 1)[0]
        self.assertIn("-D MOT_VCU_DIAGNOSTIC=1", section)
        self.assertIn("build_unflags", section)
        self.assertIn("-D MOT_AWS_IOT=1", section)
        self.assertIn("-D MOT_DISPLAY_BLE=1", section)
        self.assertIn('C6-001-REV48-VCU-TEMP-DIAG-B025', VERSION)

    def test_capture_is_channel_and_identifier_bounded(self):
        self.assertIn("channel == 0 && frame.id == 0x105", DIAGNOSTIC)
        self.assertIn("channel == 0 && frame.id == 0x700", DIAGNOSTIC)
        self.assertIn("channel == 1 && frame.id == 0x606", DIAGNOSTIC)
        self.assertIn("c6VcuDiagnosticObserve(index, frame)", DUAL_CAN)

    def test_can_controllers_remain_passive(self):
        self.assertIn("TWAI_MODE_LISTEN_ONLY", DUAL_CAN)
        self.assertIn("general.tx_queue_len = 0", DUAL_CAN)
        forbidden = ("twai_transmit", "isotp", "iso_tp", "uds_", "obd_")
        lowered = DIAGNOSTIC.lower()
        for token in forbidden:
            self.assertNotIn(token, lowered)

    def test_output_preserves_raw_evidence_and_candidate_labels(self):
        self.assertIn('"VCU_TEMP_CANDIDATE', DIAGNOSTIC)
        self.assertIn('"VCU_VERSION_CANDIDATE', DIAGNOSTIC)
        self.assertIn('"VCU_VERSION_COMPARE byte_identical=', DIAGNOSTIC)

    def test_passive_version_search_uses_received_state_only(self):
        self.assertIn("VERSION_SEARCH targets=IPC-1.3.0,BDU-1.1.0", LOCK_DIAGNOSTIC)
        self.assertIn("VERSION_MATCH target=", LOCK_DIAGNOSTIC)
        self.assertNotIn("twai_transmit", LOCK_DIAGNOSTIC)


if __name__ == "__main__":
    unittest.main()
