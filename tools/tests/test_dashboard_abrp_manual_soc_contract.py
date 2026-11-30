from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
DASHBOARD = ROOT / "build/dashboard/current"


class DashboardAbrpManualSocTests(unittest.TestCase):
    def test_main_navigation_is_feature_gated_on_desktop_and_mobile(self):
        html = (DASHBOARD / "index.html").read_text(encoding="utf-8")
        app = (DASHBOARD / "js/app.js").read_text(encoding="utf-8")
        self.assertEqual(2, html.count("data-abrp-soc-nav"))
        self.assertIn("mobile-abrp-link", html)
        self.assertIn(".mobile-abrp-link:not([hidden])", (
            DASHBOARD / "css/dashboard.css"
        ).read_text(encoding="utf-8"))
        self.assertIn("status?.enabled !== true", app)
        self.assertIn("link.hidden = true", app)
        self.assertIn("abrpManualSocVehicleIds", app)
        self.assertIn('abrpManualSocVehicleIds: ["ml-pilot-027"]', (
            DASHBOARD / "config.production.example.js"
        ).read_text(encoding="utf-8"))
        self.assertIn("if ([403, 404].includes(error?.status))", app)
        self.assertNotIn("abrp-manual-soc-dialog", html)

    def test_dedicated_page_keeps_form_available_after_each_save(self):
        html = (DASHBOARD / "abrp-soc/index.html").read_text(encoding="utf-8")
        script = (DASHBOARD / "js/abrp-soc.js").read_text(encoding="utf-8")
        self.assertIn('id="abrp-form"', html)
        self.assertIn('inputmode="decimal"', html)
        self.assertIn('../config.js?v=20261026-abrp-stable1', html)
        self.assertIn("Du kannst jederzeit einen neuen Wert eingeben", html)
        self.assertIn("saveAbrpManualSoc(soc)", script)
        self.assertIn("$('abrp-soc').focus()", script)
        self.assertNotIn("promptDue", script)

    def test_page_uses_authenticated_provider_and_vehicle_context(self):
        script = (DASHBOARD / "js/abrp-soc.js").read_text(encoding="utf-8")
        self.assertIn("await auth.restoreSession()", script)
        self.assertIn("getAccessToken: auth.getAccessToken", script)
        self.assertIn("state.portal?.resolveVehicle", script)
        self.assertIn("getAbrpManualSoc()", script)


if __name__ == "__main__":
    unittest.main()
