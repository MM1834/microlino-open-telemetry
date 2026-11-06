import subprocess
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]


class DashboardUnitsContractTests(unittest.TestCase):
    def test_all_user_surfaces_load_shared_units_module(self):
        for relative in (
            "build/dashboard/current/index.html",
            "build/dashboard/current/drive/index.html",
            "build/dashboard/current/settings/index.html",
        ):
            source = (ROOT / relative).read_text(encoding="utf-8")
            self.assertIn('js/units.js', source)

    def test_settings_persist_unit_system_and_keep_range_canonical(self):
        html = (ROOT / "build/dashboard/current/settings/index.html").read_text(encoding="utf-8")
        script = (ROOT / "build/dashboard/current/js/settings.js").read_text(encoding="utf-8")
        self.assertIn('id="unit-system"', html)
        self.assertIn('value="metric"', html)
        self.assertIn('value="uk"', html)
        self.assertIn("unitSystem: $('unit-system').value || 'metric'", script)
        self.assertIn("rangeKmAt100: canonicalRangeKm()", script)

    def test_drive_refreshes_preferences_when_returning_to_visible_tab(self):
        script = (ROOT / "build/dashboard/current/js/drive.js").read_text(encoding="utf-8")
        html = (ROOT / "build/dashboard/current/drive/index.html").read_text(encoding="utf-8")
        self.assertIn("async function loadPreferences()", script)
        self.assertIn("state.preferences = preferences || {}", script)
        self.assertIn("visibilitychange", script)
        self.assertIn("loadPreferences().catch", script)
        self.assertIn("drive.js?v=20261103-trip-reset1", html)

    def test_shared_converter_defaults_to_metric_and_uses_reciprocal_uk_efficiency(self):
        units_path = ROOT / "build/dashboard/current/js/units.js"
        program = f"""
global.window = {{}};
require({str(units_path)!r});
const u = window.MOTUnits;
const result = [
  u.normalize(undefined),
  u.distance(100, 'uk', 'en-GB', 1),
  u.speed(100, 'uk', 'en-GB', 1),
  u.efficiency(10, 'uk', 'en-GB', 2),
  u.efficiencyDifference(10, 12.5, 'uk', 'en-GB', 2)
];
console.log(JSON.stringify(result));
"""
        completed = subprocess.run(
            ["node", "-e", program], check=True, text=True, capture_output=True
        )
        self.assertEqual(
            '["metric","62.1 mi","62.1 mph","6.21 mi/kWh","+1.24 mi/kWh"]',
            completed.stdout.strip(),
        )

    def test_backend_defaults_missing_or_invalid_values_to_metric(self):
        api = (ROOT / "cloud/aws/notifications/preference_api.py").read_text(encoding="utf-8")
        self.assertIn('UNIT_SYSTEMS = {"metric", "uk"}', api)
        self.assertIn('"unitSystem": "metric"', api)
        self.assertIn('else "metric"', api)


if __name__ == "__main__":
    unittest.main()
