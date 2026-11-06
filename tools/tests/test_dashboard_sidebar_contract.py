from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
DASHBOARD = ROOT / "build/dashboard/current"
HTML = (DASHBOARD / "index.html").read_text(encoding="utf-8")
CSS = (DASHBOARD / "css/dashboard.css").read_text(encoding="utf-8")


class DashboardSidebarContractTests(unittest.TestCase):
    def test_desktop_sidebar_scrolls_without_changing_mobile_navigation(self) -> None:
        desktop = CSS.split("@media(min-width:901px){", 1)[1]
        self.assertIn("height:calc(100dvh - 32px)", desktop)
        self.assertIn("overflow-y:auto", desktop)
        self.assertIn("overflow-x:hidden", desktop)
        self.assertIn("-webkit-overflow-scrolling:touch", desktop)
        self.assertIn(".sidebar>.brand,.sidebar>.nav,.sidebar>.side-status{flex:0 0 auto}", desktop)
        self.assertIn("@media (max-width:900px)", CSS)
        self.assertIn(".sidebar{display:none}", CSS)

    def test_dashboard_uses_sidebar_scroll_cache_version(self) -> None:
        self.assertIn("dashboard.css?v=20261103-trip-reset1", HTML)


if __name__ == "__main__":
    unittest.main()
