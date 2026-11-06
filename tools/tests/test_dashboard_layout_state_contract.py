import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DASHBOARD = ROOT / "build" / "dashboard" / "current"
PORTAL_STATE = (DASHBOARD / "js" / "portal-state.js").read_text(encoding="utf-8")
LAYOUT = (DASHBOARD / "js" / "dashboard-layout.js").read_text(encoding="utf-8")
LAYOUT_CSS = (DASHBOARD / "css" / "layout-editor.css").read_text(encoding="utf-8")


class DashboardLayoutStateContractTests(unittest.TestCase):
    def page(self, path):
        return (DASHBOARD / path).read_text(encoding="utf-8")

    def test_vehicle_preference_is_user_scoped_validated_and_linked(self):
        self.assertIn("claims.sub || claims.username", PORTAL_STATE)
        self.assertIn("allowed.has(candidate)", PORTAL_STATE)
        self.assertIn("url.searchParams.set('vehicle', vehicleId)", PORTAL_STATE)
        self.assertIn("data-portal-screen", self.page("index.html"))
        for script in ("app.js", "drive.js", "lite.js", "lite-drive.js"):
            source = self.page(f"js/{script}")
            self.assertIn("resolveVehicle(vehicles", source)
            self.assertIn("setVehicle(vehicleId)", source)

    def test_only_supported_portal_screens_can_be_restored(self):
        for declaration in ("main: './'", "drive: 'drive/'", "lite: 'lite/'", "'lite-drive': 'lite/drive/'"):
            self.assertIn(declaration, PORTAL_STATE)
        self.assertIn("resumeFromMain", PORTAL_STATE)
        self.assertIn("query.has('view')", PORTAL_STATE)
        self.assertIn("options.afterLogin", PORTAL_STATE)
        self.assertIn("resume-consumed", PORTAL_STATE)
        self.assertNotIn("settings:", PORTAL_STATE)
        self.assertNotIn("administration:", PORTAL_STATE)

    def test_sortable_is_local_versioned_and_edit_mode_only(self):
        vendor = DASHBOARD / "vendor" / "Sortable-1.15.7.min.js"
        license_file = DASHBOARD / "vendor" / "Sortable-LICENSE-1.15.7.txt"
        self.assertTrue(vendor.is_file())
        self.assertTrue(license_file.is_file())
        self.assertIn("new window.Sortable", LAYOUT)
        self.assertIn("if (!editing) return", LAYOUT)
        self.assertIn("handle: '.layout-drag-handle'", LAYOUT)
        sortable_options = LAYOUT.split("new window.Sortable", 1)[1].split("}));", 1)[0]
        self.assertNotIn("resizable", sortable_options.lower())

    def test_layouts_are_per_user_page_and_breakpoint(self):
        self.assertIn("const SCHEMA_VERSION = 2", LAYOUT)
        self.assertIn("layout.${page}.${targetMode}.v${SCHEMA_VERSION}", LAYOUT)
        self.assertIn("'mobile' : 'desktop'", LAYOUT)
        self.assertIn("portal.writePreference", LAYOUT)
        self.assertIn("Standard wiederherstellen", LAYOUT)
        self.assertIn("ArrowUp", LAYOUT)
        self.assertIn("ArrowDown", LAYOUT)
        self.assertIn("orderValue(definition, index)", LAYOUT)
        self.assertIn("orderBase: { mobile: 19, desktop: 0 }", self.page("js/app.js"))
        self.assertIn("orderBase: { mobile: 49, desktop: 0 }", self.page("js/app.js"))

    def test_all_four_pages_load_shared_layout_assets(self):
        pages = ("index.html", "drive/index.html", "lite/index.html", "lite/drive/index.html")
        for page in pages:
            html = self.page(page)
            self.assertIn("layout-editor.css", html)
            self.assertIn("portal-state.js", html)
            self.assertIn("Sortable-1.15.7.min.js", html)
            self.assertIn("dashboard-layout.js", html)
            self.assertIn("data-layout-id", html)
        self.assertIn(".layout-editing .layout-drag-handle", LAYOUT_CSS)

    def test_layout_editor_is_appended_discreetly_after_page_content(self):
        self.assertIn("document.querySelector(parentSelector)", LAYOUT)
        self.assertIn("parent.appendChild(bar)", LAYOUT)
        self.assertIn("toolbar.dataset.layoutPage = page", LAYOUT)
        self.assertIn(".layout-toolbar[data-layout-page=main]{order:89", LAYOUT_CSS)
        for script, parent in (
            ("app.js", "'.main'"),
            ("drive.js", "'.drive-shell'"),
            ("lite.js", "'.lite-shell'"),
            ("lite-drive.js", "'.lite-drive-shell'"),
        ):
            self.assertIn(f"toolbarParent:{parent}", self.page(f"js/{script}").replace(" ", ""))

    def test_drive_charge_information_is_split_into_sortable_cards(self):
        html = self.page("drive/index.html")
        for layout_id in ("charge-summary", "since-charge-consumption", "since-charge-forecast"):
            self.assertIn(f'data-layout-id="{layout_id}"', html)
        self.assertLess(html.index('data-layout-id="charge-summary"'), html.index('data-layout-id="since-charge-consumption"'))
        self.assertLess(html.index('data-layout-id="since-charge-consumption"'), html.index('data-layout-id="since-charge-forecast"'))


if __name__ == "__main__":
    unittest.main()
