import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DASHBOARD = ROOT / "build" / "dashboard" / "current"


class DashboardFreshnessContractTests(unittest.TestCase):
    def read(self, relative):
        return (DASHBOARD / relative).read_text(encoding="utf-8")

    def test_shared_formatter_switches_to_absolute_date_after_one_day(self):
        source = self.read("js/freshness.js")
        self.assertIn("const DAY_MS = 24 * 60 * 60 * 1000", source)
        self.assertIn("if (ageMs >= absoluteAfterMs)", source)
        self.assertIn("dateStyle: 'short'", source)
        self.assertIn("timeStyle: 'short'", source)
        self.assertIn("`${tr('Stand:')} ${ageLabel", source)
        self.assertIn("tr(stale ? 'veraltet' : 'aktuell')", source)

    def test_all_operational_pages_load_the_shared_formatter(self):
        paths = (
            "index.html",
            "drive/index.html",
            "lite/index.html",
            "lite/drive/index.html",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assertIn("freshness.js?v=20261106-supply-freshness1", self.read(path))

    def test_cards_and_history_use_the_same_status_contract(self):
        for path in (
            "js/app.js",
            "js/drive.js",
            "js/lite.js",
            "js/lite-drive.js",
            "js/history/history-chart.js",
        ):
            with self.subTest(path=path):
                self.assertIn("MOTFreshness.status", self.read(path))
        self.assertNotIn(
            "Nicht aktuell · letzter Messpunkt",
            self.read("js/app.js") + self.read("js/drive.js")
            + self.read("js/history/history-chart.js"),
        )

    def test_mot_display_keeps_its_short_live_freshness_boundary(self):
        client = (ROOT / "firmware" / "mot-display-c6" / "src" / "mot_ble_client.cpp").read_text(encoding="utf-8")
        self.assertIn("constexpr uint32_t kPacketStaleMs = 2500", client)
        self.assertIn("return receivedAgeMs <= kPacketStaleMs", client)
        self.assertIn("return receivedAgeMs <= 3500U", client)

    def test_supply_voltage_uses_one_hour_timestamp_freshness(self):
        html = self.read("index.html")
        app = self.read("js/app.js")
        freshness = self.read("js/freshness.js")
        self.assertIn('id="vehicle-supply-updated"', html)
        self.assertIn("const SUPPLY_STALE_MS = 60 * 60 * 1000", app)
        self.assertNotIn("metadataCurrent", app)
        self.assertIn("receivedAt - (Number.isFinite(sourceAge)", app)
        self.assertIn("MOTFreshness.status(measurementAt, SUPPLY_STALE_MS", app)
        self.assertIn("absoluteAfterMs: SUPPLY_STALE_MS", app)
        self.assertIn("fullYear: true", app)
        self.assertIn("options.absoluteAfterMs", freshness)
        self.assertIn("options.fullYear", freshness)


if __name__ == "__main__":
    unittest.main()
