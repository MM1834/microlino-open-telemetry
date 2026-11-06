from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]


class DisplayRangeProfileContractTests(unittest.TestCase):
    def test_adapter_owns_and_validates_persistent_profile(self) -> None:
        source = (ROOT / "firmware/esp32-c6/src/c6_range_profile.cpp").read_text()
        self.assertIn('constexpr char kNamespace[] = "mot-range"', source)
        self.assertIn('vehicleId != expectedVehicleId', source)
        self.assertIn('incomingRevision < revision', source)
        self.assertIn('incomingExpiresAt <= now', source)
        self.assertIn('preferences.putUShort("kmSocM"', source)
        self.assertIn('telemetry.display.soc', source)

    def test_ble_extension_is_additive_and_display_is_volatile(self) -> None:
        protocol = (ROOT / "firmware/common/display/mot_display_ble_protocol.h").read_text()
        client = (ROOT / "firmware/mot-display-c6/src/mot_ble_client.cpp").read_text()
        self.assertIn('kRangeEstimateV1Feature = 1U << 14', protocol)
        self.assertIn('static_assert(sizeof(RangeEstimateV1) == 16', protocol)
        self.assertIn('receivedAgeMs <= 3500U', client)
        self.assertNotIn('mot-range', client)
        self.assertNotIn('putBytes', client)

    def test_cloud_role_can_publish_retained_vehicle_profile(self) -> None:
        template = (ROOT / "cloud/aws/foundation/template.yaml").read_text()
        self.assertIn("iot:Publish", template)
        self.assertIn("iot:RetainPublish", template)
        self.assertIn("topic/mot/*/range/profile/v1", template)

    def test_long_prefers_cloud_and_keeps_local_fallback(self) -> None:
        source = (ROOT / "firmware/mot-display-c6/src/main_s3_long.cpp").read_text()
        self.assertIn('motBleClientLatestRangeEstimate', source)
        self.assertIn('kRangeEstimateCloudProfile', source)
        self.assertIn('telemetry.rangeToTargetKm', source)
        self.assertIn('kGreen', source)

    def test_long_range_layout_keeps_left_summary_and_uses_right_heading(self) -> None:
        source = (ROOT / "firmware/mot-display-c6/src/main_s3_long.cpp").read_text()
        self.assertIn(
            'homeDriveRangeTarget = label(homeDrivePanel, "km bis 0%", '
            '&lv_font_montserrat_16',
            source,
        )
        self.assertIn(
            'homeDriveRangeValue = label(homeDrivePanel, "--", '
            '&lv_font_montserrat_48',
            source,
        )
        self.assertIn('lv_label_set_text(homeDriveRangeValue, homeRange.c_str())', source)
        self.assertIn('presentationUnits == MotDisplayBle::kUnitsUk ? "mi " : "km "', source)


if __name__ == "__main__":
    unittest.main()
