import importlib.util
import unittest
from pathlib import Path


SCRIPT = Path(__file__).parents[1] / "ble" / "tpms_adv_capture.py"
SPEC = importlib.util.spec_from_file_location("tpms_adv_capture", SCRIPT)
assert SPEC and SPEC.loader
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class TpmsAdvertisementCaptureTests(unittest.TestCase):
    def test_matches_forward_sensor_id_and_reports_offset(self):
        matches = MODULE.find_id_matches(bytes.fromhex("00AA5B1D12FF"), [bytes.fromhex("5B1D12")])
        self.assertEqual(
            matches,
            [{"sensor_id": "5B1D12", "byte_order": "forward", "offset": 2}],
        )

    def test_matches_reversed_sensor_id(self):
        matches = MODULE.find_id_matches(bytes.fromhex("FF121D5BAA"), [bytes.fromhex("5B1D12")])
        self.assertEqual(
            matches,
            [{"sensor_id": "5B1D12", "byte_order": "reversed", "offset": 1}],
        )

    def test_does_not_match_partial_id(self):
        matches = MODULE.find_id_matches(bytes.fromhex("5B1D"), [bytes.fromhex("5B1D12")])
        self.assertEqual(matches, [])

    def test_recognizes_wicarlink_company_id(self):
        self.assertEqual(
            MODULE.candidate_protocols([0x00AC], []),
            ["wicarlink-fbb0-candidate"],
        )

    def test_recognizes_wicarlink_service_uuid(self):
        self.assertEqual(
            MODULE.candidate_protocols([], ["0000FBB0-0000-1000-8000-00805F9B34FB"]),
            ["wicarlink-fbb0-candidate"],
        )

    def test_decodes_captured_wicarlink_packet(self):
        decoded = MODULE.decode_wicarlink_00ac(bytes.fromhex("AD0D51000AEC009728111111121D5B"))
        self.assertEqual(decoded["sensor_id"], "5B1D12")
        self.assertEqual(decoded["ble_address"], "5B:1D:12:11:11:11")
        self.assertEqual(decoded["pressure_raw"], 13)
        self.assertAlmostEqual(decoded["pressure_kpa"], 40.872)
        self.assertEqual(decoded["temperature_c"], 26)
        self.assertEqual(decoded["state"], "stable")
        self.assertFalse(decoded["sensor_alarm"])

    def test_decodes_pressure_overflow_bit(self):
        decoded = MODULE.decode_wicarlink_00ac(bytes.fromhex("AD0051000A00012828111111121D5B"))
        self.assertEqual(decoded["pressure_raw"], 256)
        self.assertAlmostEqual(decoded["pressure_kpa"], 804.864)

    def test_preserves_unknown_state_code(self):
        decoded = MODULE.decode_wicarlink_00ac(bytes.fromhex("AD1351030AC7009428111111121D5B"))
        self.assertEqual(decoded["state_raw"], 3)
        self.assertEqual(decoded["state"], "unknown_0x03")
        self.assertFalse(decoded["sensor_alarm"])

    def test_decodes_captured_aiyato_packet(self):
        decoded = MODULE.decode_wicarlink_0100(
            bytes.fromhex("80EACA010433941803007E0900005F00")
        )
        self.assertEqual(decoded["protocol"], "wicarlink-fbb0-0100")
        self.assertEqual(decoded["factory_position"], 1)
        self.assertEqual(decoded["sensor_id"], "010433")
        self.assertEqual(decoded["pressure_raw"], 2430)
        self.assertEqual(decoded["pressure_kpa"], 243.0)
        self.assertEqual(decoded["temperature_c"], 24)
        self.assertEqual(decoded["record_type_raw"], 0x03)
        self.assertEqual(decoded["temperature_encoding"], "direct_celsius")
        self.assertEqual(decoded["battery_raw_unqualified"], 0x5F)

    def test_decodes_aiyato_offset_temperature_format(self):
        decoded = MODULE.decode_wicarlink_0100(
            bytes.fromhex("80EACA010433CC4F0200F60900005F00")
        )
        self.assertEqual(decoded["record_type_raw"], 0x02)
        self.assertEqual(decoded["temperature_c"], 24)
        self.assertEqual(decoded["temperature_encoding"], "offset_minus_55")
        self.assertEqual(decoded["pressure_kpa"], 255.0)

    def test_rejects_non_aiyato_0100_payload(self):
        self.assertIsNone(MODULE.decode_wicarlink_0100(bytes.fromhex("80EACA010433")))

    def test_decodes_all_four_aiyato_factory_positions(self):
        samples = (
            ("80EACA01043300000000020800005500", 1, "010433", 205.0),
            ("81EACA0104A600000000CE0900005500", 2, "0104A6", 251.0),
            ("82EACA01045100000000BA0900005F00", 3, "010451", 249.0),
            ("83EACA01041C00000000E20900006400", 4, "01041C", 253.0),
        )
        for payload, position, sensor_id, gauge_kpa in samples:
            with self.subTest(position=position):
                decoded = MODULE.decode_wicarlink_0100(bytes.fromhex(payload))
                self.assertEqual(decoded["factory_position"], position)
                self.assertEqual(decoded["sensor_id"], sensor_id)
                self.assertEqual(decoded["pressure_kpa"], gauge_kpa)
                self.assertIsNone(decoded["temperature_c"])
                self.assertEqual(decoded["temperature_encoding"], "unavailable")


if __name__ == "__main__":
    unittest.main()
