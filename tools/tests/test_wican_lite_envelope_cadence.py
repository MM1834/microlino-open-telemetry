from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
LITE = ROOT / "firmware/wican-lite/src"
AWS = (LITE / "lite_aws.cpp").read_text(encoding="utf-8")
ABRP = (LITE / "lite_abrp.cpp").read_text(encoding="utf-8")
CADENCE = (LITE / "lite_telemetry_cadence.cpp").read_text(encoding="utf-8")
MAIN = (LITE / "main.cpp").read_text(encoding="utf-8")
FOUNDATION = (ROOT / "cloud/aws/foundation/template.yaml").read_text(encoding="utf-8")
NOTIFICATIONS = (ROOT / "cloud/aws/notifications/handler.py").read_text(encoding="utf-8")


class WicanLiteEnvelopeCadenceTests(unittest.TestCase):
    def test_aws_uses_one_versioned_envelope_without_periodic_scalars(self):
        self.assertIn('document["version"] = 1', AWS)
        self.assertIn('client.publish("telemetry/state/v1", payload, true)', AWS)
        self.assertNotIn("client.publishFloat(", AWS)
        self.assertNotIn("client.publishInt(", AWS)
        self.assertNotIn("client.publishBool(", AWS)

    def test_scheduler_runs_before_aws_and_abrp(self):
        loop = MAIN.split("void loop()", 1)[1]
        update = loop.index("liteTelemetryCadenceUpdate();")
        self.assertLess(update, loop.index("liteAwsLoop();"))
        self.assertLess(update, loop.index("liteAbrpLoop();"))

    def test_scheduler_has_power_activity_and_parked_steps(self):
        self.assertIn("ACTIVE_POWER_W = 200.0f", CADENCE)
        self.assertIn("POWER_PEAK_W = 12000.0f", CADENCE)
        self.assertIn("CHARGING_INTERVAL_MS = 30000", CADENCE)
        self.assertIn("PARKED_FIVE_INTERVAL_MS = 5UL * 60UL * 1000UL", CADENCE)
        self.assertIn("PARKED_TEN_INTERVAL_MS = 10UL * 60UL * 1000UL", CADENCE)

    def test_aws_and_abrp_share_scheduler_but_keep_base_intervals(self):
        self.assertIn("liteConfig.publishIntervalMs", AWS)
        self.assertIn("liteTelemetryCadenceEventGeneration()", AWS)
        self.assertIn("INTERVAL_MS = 60000", ABRP)
        self.assertIn("liteTelemetryCadenceIntervalMs(INTERVAL_MS)", ABRP)
        self.assertIn("eventPending", ABRP)

    def test_backend_accepts_lite_supply_values_in_envelope(self):
        for signal, kind in (
            ("system/supply_voltage", "number"),
            ("system/supply_undervoltage", "boolean"),
        ):
            expected = f'"{signal}": "{kind}"'
            self.assertIn(expected, FOUNDATION)
            self.assertIn(expected, NOTIFICATIONS)


if __name__ == "__main__":
    unittest.main()
