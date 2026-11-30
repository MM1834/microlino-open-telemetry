import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
LANDING = ROOT / "build" / "landing" / "current"
HOME_HTML = (LANDING / "index.html").read_text(encoding="utf-8")
ONBOARDING_HTML = (LANDING / "onboarding" / "index.html").read_text(encoding="utf-8")
HTML = HOME_HTML + ONBOARDING_HTML
CSS = (LANDING / "css" / "site.css").read_text(encoding="utf-8")
I18N = (LANDING / "js" / "i18n.js").read_text(encoding="utf-8")
FLOW = (LANDING / "js" / "onboarding-flow.js").read_text(encoding="utf-8")


class LandingI18nOnboardingTests(unittest.TestCase):
    def test_language_selector_and_local_scripts_are_present(self):
        self.assertIn('<html lang="de">', HTML)
        self.assertIn('id="language-select"', HTML)
        self.assertIn('<option value="de">DE</option>', HTML)
        self.assertIn('<option value="en">EN</option>', HTML)
        self.assertIn('<option value="fr">FR</option>', HTML)
        self.assertIn('<option value="it">IT</option>', HTML)
        self.assertIn('href="onboarding/"', HOME_HTML)
        self.assertNotIn('data-flow-part="vehicle"', HOME_HTML)
        self.assertIn('src="../js/i18n.js?v=', ONBOARDING_HTML)
        self.assertIn('src="../js/onboarding-flow.js?v=', ONBOARDING_HTML)
        self.assertIn('href="../css/site.css?v=', ONBOARDING_HTML)
        self.assertNotIn("https://", I18N + FLOW)

    def test_every_translation_key_exists_in_all_four_languages(self):
        keys = set(re.findall(r'data-i18n(?:-aria-label|-alt)?="([A-Za-z0-9]+)"', HTML))
        self.assertGreater(len(keys), 70)
        for key in keys:
            with self.subTest(key=key):
                self.assertGreaterEqual(I18N.count(f"{key}:"), 4)

    def test_onboarding_flow_keeps_user_centered_and_portal_on_right(self):
        self.assertIn("grid-template-columns: minmax(0,1.05fr)", CSS)
        self.assertIn(".user-node { grid-column: 3", CSS)
        self.assertIn(".access-portal { grid-column: 5", CSS)
        self.assertIn(".arrow-left::after", CSS)
        self.assertIn(".arrow-right::after", CSS)
        self.assertIn('data-access="ap"', ONBOARDING_HTML)
        self.assertIn('data-access="local-ip"', ONBOARDING_HTML)
        self.assertIn('data-access="portal"', ONBOARDING_HTML)
        self.assertIn("outline: 3px solid rgba(103,232,249,.72)", CSS)

    def test_usb_c_power_is_drawn_from_vehicle_to_adapter(self):
        vehicle_to_adapter = ONBOARDING_HTML.split('data-flow-part="vehicle"', 1)[1].split(
            'data-flow-part="adapter"', 1
        )[0]
        self.assertIn("OBD-II / CAN", vehicle_to_adapter)
        self.assertIn("USB-C", vehicle_to_adapter)
        self.assertIn('data-i18n="obdUsb"', vehicle_to_adapter)

    def test_phase_interaction_updates_routes_and_localized_detail(self):
        self.assertIn("activeParts", FLOW)
        self.assertIn("activeAccess", FLOW)
        self.assertIn("aria-pressed", FLOW)
        self.assertIn("mot-language-change", FLOW)
        for language in ('de:', 'en:', 'fr:', 'it:'):
            self.assertIn(language, FLOW)

    def test_german_and_english_processes_explain_both_required_restarts(self):
        self.assertIn('data-language-only="de"', ONBOARDING_HTML)
        self.assertIn('data-language-only="en"', ONBOARDING_HTML)
        self.assertIn("Neustart 1", ONBOARDING_HTML)
        self.assertIn("Neustart 2", ONBOARDING_HTML)
        self.assertIn("restart 1", ONBOARDING_HTML)
        self.assertIn("restart 2", ONBOARDING_HTML)
        self.assertIn("Secure device &amp; reboot", ONBOARDING_HTML)
        self.assertIn("Apply settings &amp; restart", ONBOARDING_HTML)
        self.assertIn("Complete onboarding", ONBOARDING_HTML)
        self.assertIn('[data-language-only]', I18N)

    def test_mot_display_is_a_distinct_local_product(self):
        self.assertIn('id="mot-display"', HOME_HTML)
        self.assertIn('class="product-card product-display"', HOME_HTML)
        self.assertIn('src="img/mot-display.svg"', HOME_HTML)
        self.assertEqual(HOME_HTML.count('class="product-card product-'), 3)
        self.assertIn('data-i18n="displayPrototype"', HOME_HTML)
        self.assertIn('data-i18n="displayLocalText"', HOME_HTML)

    def test_local_vehicle_sensors_keep_product_status_explicit(self):
        self.assertIn('id="vehicle-sensors"', HOME_HTML)
        self.assertIn('data-i18n="batteryTitle"', HOME_HTML)
        self.assertIn('data-i18n="tpmsTitle"', HOME_HTML)
        self.assertIn('class="sensor-card sensor-active"', HOME_HTML)
        self.assertIn('class="sensor-card sensor-pilot"', HOME_HTML)
        self.assertIn('Der TPMS-Pfad ist auf B.025 qualifiziert', HOME_HTML)
        self.assertIn('.sensor-pilot', CSS)
        self.assertNotIn('border-style: dashed', CSS)
        for phrase in (
            'The TPMS path is qualified on B.025',
            'Le chemin TPMS est qualifié sur B.025',
            'Il percorso TPMS è qualificato su B.025',
        ):
            self.assertIn(phrase, I18N)

    def test_display_update_paths_are_explicit(self):
        self.assertIn('lokalem BLE-OTA-Kandidaten', HOME_HTML)
        for phrase in ('local BLE OTA candidate', 'candidat OTA BLE local', 'candidato OTA BLE locale'):
            self.assertIn(phrase, I18N)


if __name__ == "__main__":
    unittest.main()
