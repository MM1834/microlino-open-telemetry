import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
INDEX = (ROOT / "build/dashboard/current/index.html").read_text(encoding="utf-8")
I18N = (ROOT / "build/dashboard/current/js/i18n.js").read_text(encoding="utf-8")
APP = (ROOT / "build/dashboard/current/js/app.js").read_text(encoding="utf-8")
HISTORY = (ROOT / "build/dashboard/current/js/history/history-chart.js").read_text(encoding="utf-8")


class DashboardI18nContractTests(unittest.TestCase):
    def test_german_is_stable_default_and_fallback(self):
        self.assertIn("const SUPPORTED = ['de', 'en', 'fr', 'it'];", I18N)
        self.assertIn("[stored, configured, 'de']", I18N)
        self.assertIn("<html lang=\"de\">", INDEX)

    def test_language_selector_and_catalog_are_loaded(self):
        self.assertIn('src="js/i18n.js?v=20261103-trip-reset1"', INDEX)
        self.assertIn('id="dashboard-language"', INDEX)
        for language in ("de", "en", "fr", "it"):
            self.assertIn(f'<option value="{language}">', INDEX)

    def test_all_translations_cover_the_same_catalog_keys(self):
        blocks = re.search(r"const en = \{(.*?)\n  \};\n\n  const fr = \{(.*?)\n  \};\n\n  const it = \{(.*?)\n  \};", I18N, re.S)
        self.assertIsNotNone(blocks)
        key_pattern = re.compile(r"'((?:[^'\\]|\\.)*)'\s*:")
        english = set(key_pattern.findall(blocks.group(1)))
        french = set(key_pattern.findall(blocks.group(2)))
        italian = set(key_pattern.findall(blocks.group(3)))
        self.assertEqual(english, french)
        self.assertEqual(english, italian)
        self.assertGreaterEqual(len(english), 120)

    def test_dynamic_status_vocabulary_is_localized(self):
        for source in (
            "Nicht am Laden", "Eingesteckt", "Lädt", "Bereit", "Verbrauch",
            "Rekuperation", "Verbunden", "Getrennt", "MQTT getrennt",
            "Abonniert:", "WebSocket verbunden", "gerade eben", "Stand:",
            "Letzte Aktualisierung", "Basierend auf", "Nach SoC:",
            "E-Mail-Adresse bestätigt", "Bestätigung ausstehend",
            "SMS-Status vorübergehend nicht verfügbar.", "Sitzung wird geprüft…",
        ):
            self.assertIn(f"'{source}':", I18N)

    def test_vehicle_information_and_board_network_copy_is_localized(self):
        expected = {
            "en": (
                "'Rot': 'Red'", "'Grün': 'Green'", "'Gelb': 'Yellow'",
                "'GEL Warnbereich': 'GEL warning range'",
                "Alarm only after three consecutive 60-second measurement cycles",
            ),
            "fr": (
                "'Rot': 'Rouge'", "'Amber': 'Orange'", "'Grün': 'Vert'", "'Gelb': 'Jaune'",
                "'GEL Warnbereich': 'Plage d’avertissement GEL'",
                "Alarme uniquement après trois cycles de mesure consécutifs",
            ),
            "it": (
                "'Rot': 'Rosso'", "'Amber': 'Ambra'", "'Grün': 'Verde'", "'Gelb': 'Giallo'",
                "'GEL Warnbereich': 'Intervallo di avviso GEL'",
                "Allarme solo dopo tre cicli di misurazione consecutivi",
            ),
        }
        for language, markers in expected.items():
            with self.subTest(language=language):
                for marker in markers:
                    self.assertIn(marker, I18N)

    def test_value_dependent_time_and_reserve_patterns_are_localized(self):
        for marker in (
            ".replace(/\\bvor (\\d+) min\\b/g, '$1 min ago')",
            ".replace(/\\bvor (\\d+) min\\b/g, 'il y a $1 min')",
            ".replace(/ · bis (\\d+)%/g, ' · to $1%')",
            ".replace(/ · bis (\\d+)%/g, ' · jusqu’à $1 %')",
            ".replace(/ · bis (\\d+)%/g, ' · fino al $1%')",
            ".replace(/\\bbis (\\d+) %/g, 'to $1%')",
            ".replace(/\\bbis (\\d+) %/g, 'jusqu’à $1 %')",
            ".replace(/\\bbis (\\d+) %/g, 'fino al $1%')",
        ):
            self.assertIn(marker, I18N)

    def test_locale_updates_are_announced_to_charts(self):
        self.assertIn("mot-language-change", I18N)
        self.assertIn("document.documentElement.lang = language", I18N)
        self.assertIn("window.MOT_I18N?.locale", APP)
        self.assertIn('window.addEventListener("mot-language-change"', HISTORY)


if __name__ == "__main__":
    unittest.main()
