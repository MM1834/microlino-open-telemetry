import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
MAIN_HTML = (ROOT / "build/dashboard/current/index.html").read_text(encoding="utf-8")
MAIN_JS = (ROOT / "build/dashboard/current/js/app.js").read_text(encoding="utf-8")
HTML = (ROOT / "build/dashboard/current/drive/index.html").read_text(encoding="utf-8")
JS = (ROOT / "build/dashboard/current/js/drive.js").read_text(encoding="utf-8")
CSS = (ROOT / "build/dashboard/current/css/drive.css").read_text(encoding="utf-8")
I18N = (ROOT / "build/dashboard/current/js/i18n.js").read_text(encoding="utf-8")


class DashboardChargeRangeContractTests(unittest.TestCase):
    def test_vehicle_trip_fields_use_one_since_charge_summary(self):
        for element_id in ("trip", "consumption", "drive-time"):
            self.assertIn(f'id="{element_id}"', MAIN_HTML)
        renderer = MAIN_JS.split("function renderDriveSinceCharge()", 1)[1].split(
            "async function loadLastCharge", 1
        )[0]
        for field in (
            "distanceKm", "consumptionKwhPer100Km", "durationMinutes",
        ):
            self.assertIn(field, renderer)
        self.assertIn("result?.driveSinceCharge", MAIN_JS)
        self.assertIn("formatDistance(distance)", renderer)
        self.assertIn("20261001-layout-fix1", MAIN_HTML)
        self.assertIn('id="drive-since-charge-incomplete"', MAIN_HTML)
        self.assertIn("distanceComplete === false", renderer)

    def test_drive_view_displays_all_odometer_distances_as_whole_kilometres(self):
        self.assertGreaterEqual(JS.count("unitSystem(), locale(), 0"), 3)
        self.assertNotIn("minimumFractionDigits: 1, maximumFractionDigits: 1 })} km", JS)
        self.assertIn("20261001-layout-fix2", HTML)

    def test_main_dashboard_shows_last_charge_with_quality(self):
        self.assertIn('id="charge-energy"', MAIN_HTML)
        self.assertIn('id="charge-energy-detail"', MAIN_HTML)
        renderer = MAIN_JS.split("function renderLastCharge()", 1)[1].split(
            "async function loadLastCharge", 1
        )[0]
        for field in (
            "energyKwh", "dischargedKwh", "netKwh", "coveragePercent",
            "socEstimateKwh", "peakSoc", "sessionCount", "finalized",
        ):
            self.assertIn(field, renderer)
        self.assertIn("coverage < 95", renderer)
        self.assertIn("coverage >= 5", renderer)
        self.assertIn("Messenergie nicht verfügbar", renderer)
        self.assertIn("getCurrentJourney", MAIN_JS)
        self.assertIn("year: '2-digit'", renderer)

    def test_drive_page_exposes_distance_odometer_and_charge_reference(self):
        for element_id in (
            "drive-distance", "drive-odometer", "drive-charge-summary",
            "drive-charge-heading",
            "drive-since-charge-distance", "drive-since-charge-consumption", "drive-since-charge-zero",
            "drive-since-charge-reserve", "drive-last-charge-energy",
            "drive-last-charge-detail",
            "drive-elevation",
            "drive-regen-peak", "drive-regen-record",
            "drive-power-freshness",
        ):
            self.assertIn(f'id="{element_id}"', HTML)
        self.assertIn(".charge-reference-card", CSS)
        self.assertIn("Verbrauch seit letztem Laden", HTML)
        self.assertIn("Erwartete Gesamtstrecke", HTML)
        self.assertIn('id="drive-since-charge-reserve-label"', HTML)
        self.assertIn("formatReserveLabel(reserve)", JS)
        self.assertIn("document.querySelectorAll('.charge-reference-card')", JS)
        self.assertIn("const setReady = ready => cards.forEach", JS)
        self.assertLess(
            HTML.index('id="drive-since-charge-distance"'),
            HTML.index('id="drive-since-charge-consumption"'),
        )
        self.assertLess(
            HTML.index('id="drive-since-charge-consumption"'),
            HTML.index('id="drive-since-charge-zero"'),
        )
        self.assertLess(
            HTML.index('id="drive-chart"'),
            HTML.index('id="drive-distance"'),
        )
        self.assertLess(
            HTML.index('id="drive-chart"'),
            HTML.index('id="drive-charge-summary"'),
        )
        self.assertIn("20261001-layout-fix2", HTML)
        self.assertIn("altitudeAscentM", JS)
        self.assertIn("altitudeDescentM", JS)
        self.assertIn("location/altitude_m", JS)
        self.assertIn("regenPeakW", JS)
        self.assertIn("vehicleMaxRegenPeakW", JS)
        self.assertIn("regenPeakSource", JS)
        self.assertIn("vehicleMaxRegenPeakSource", JS)

    def test_live_altitude_is_visible_without_growing_drive_layout(self):
        self.assertIn('id="location-altitude"', MAIN_HTML)
        self.assertIn("function renderLocationAltitude()", MAIN_JS)
        self.assertIn("location/altitude_m", MAIN_JS)
        self.assertIn("Letzte Höhe", MAIN_JS)
        self.assertIn("Aktuelle Höhe", JS)
        self.assertIn("Letzte Höhe", JS)
        self.assertNotIn('id="drive-altitude"', HTML)
        self.assertIn('id="drive-power-altitude" class="eyebrow power-altitude"', HTML)
        self.assertIn(".power-altitude{margin-top:8px;font-size:1rem;font-weight:800;color:var(--text)!important}", CSS)

    def test_projection_has_conservative_minimum_evidence(self):
        renderer = JS.split("function renderChargeReference()", 1)[1].split(
            "function appendLivePoint", 1
        )[0]
        self.assertIn("distance >= 5", renderer)
        self.assertIn("socUsed >= 5", renderer)
        self.assertIn("distance / socUsed", renderer)
        self.assertIn("driveSinceCharge?.distanceKm", renderer)
        self.assertIn("distanceComplete !== false", renderer)
        self.assertIn("rangeReserveSoc", renderer)
        self.assertIn("coverage < 95", renderer)
        self.assertIn("socEstimateKwh", renderer)
        self.assertIn("value === null || value === undefined || value === ''", JS)
        self.assertIn("year: '2-digit'", renderer)
        self.assertIn("lastCharge?.finalized === false", renderer)
        self.assertIn("driveSinceCharge?.consumptionKwhPer100Km", renderer)
        self.assertIn("drive-since-charge-consumption", renderer)
        self.assertIn("drive-charge-heading", renderer)
        self.assertIn("Aktueller Ladeblock", renderer)
        self.assertIn("Ladebilanz wird mit der nächsten Fahrt abgeschlossen", renderer)

    def test_all_portal_languages_cover_new_runtime_wording(self):
        for wording in (
            "Seit letzter Ladung",
            "Noch keine Ladereferenz",
            "Hochrechnung ab 5 km und 5 verbrauchten SOC-Punkten",
            "Geladene Energie",
            "Datenabdeckung",
            "SoC-Schätzung",
            "Ladebilanz",
            "Geladen gesamt",
            "Netto im Akku",
            "Entladung vor Fahrt",
            "Ladevorgänge",
            "Ladebilanz offen",
            "Aktueller Ladeblock",
            "Verbrauch seit letztem Laden",
            "Erwartete Gesamtstrecke",
            "SOC-Punkte geladen",
            "Ladebilanz wird mit der nächsten Fahrt abgeschlossen",
            "Seit letzter Ladung unvollständig: Ein Teil der Fahrt wurde offline aufgezeichnet.",
            "Fahrtdaten seit letzter Ladung unvollständig",
            "Ein Teil der Fahrt wurde offline aufgezeichnet. Verbrauch und Reichweite werden deshalb nicht berechnet.",
            "Ø Verbrauch",
            "Rekuperationspeak",
            "Fahrzeugmaximum",
            "AWS-Messpunkt",
            "lokal gemessen",
        ):
            self.assertGreaterEqual(I18N.count(wording), 3)

    def test_drive_screen_uses_a_visible_resilient_wake_lock_control(self):
        self.assertIn('id="drive-wake-lock"', HTML)
        self.assertIn("navigator.wakeLock.request('screen')", JS)
        self.assertIn("document.visibilityState!=='visible'", JS)
        self.assertIn("visibilitychange", JS)
        self.assertIn("pagehide", JS)
        self.assertIn("sentinel.release()", JS)
        for wording in (
            "Bildschirm aktiv halten", "Bildschirm bleibt aktiv",
            "Bildschirmsperre verhindern", "Bildschirmsperre erlaubt",
            "Bildschirmsteuerung nicht unterstützt",
        ):
            self.assertGreaterEqual(I18N.count(wording), 3)

    def test_drive_screen_has_a_persisted_mobile_light_theme(self):
        self.assertIn('id="drive-theme-toggle"', HTML)
        self.assertIn("const DRIVE_THEME_KEY = 'mot-drive-theme'", JS)
        self.assertIn('localStorage.setItem(DRIVE_THEME_KEY', JS)
        self.assertIn(':root[data-drive-theme=light]', CSS)
        self.assertIn('.drive-theme-toggle{display:inline-flex', CSS)
        for wording in ('Helles Design', 'Dunkles Design'):
            self.assertGreaterEqual(I18N.count(wording), 3)


if __name__ == "__main__":
    unittest.main()
