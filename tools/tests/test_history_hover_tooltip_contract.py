import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
HISTORY = (ROOT / "build/dashboard/current/js/history/history-chart.js").read_text()
CSS = (ROOT / "build/dashboard/current/css/history.css").read_text()
HTML = (ROOT / "build/dashboard/current/index.html").read_text()


class HistoryHoverTooltipContractTests(unittest.TestCase):
    def test_hover_is_limited_to_mouse_like_input(self):
        self.assertIn('(hover: hover) and (pointer: fine)', HISTORY)
        self.assertIn('if(!finePointerQuery?.matches)', HISTORY)

    def test_all_history_charts_share_one_timestamp(self):
        self.assertIn('let sharedHoverTimestamp=null', HISTORY)
        self.assertIn('function renderSharedHover()', HISTORY)
        self.assertIn('hoverCharts.forEach(drawHoverChart)', HISTORY)

    def test_numeric_and_binary_tooltips_are_supported(self):
        self.assertIn('function numericTooltipRows(series,timestamp,resolutionMs)', HISTORY)
        self.assertIn('function binaryTooltipRows(series,timestamp,resolutionMs)', HISTORY)
        self.assertIn('value:point.value?"Ein":"Aus"', HISTORY)

    def test_tooltips_do_not_carry_values_into_empty_time_buckets(self):
        self.assertIn('function pointInTimeBucket(points,timestamp,resolutionMs)', HISTORY)
        self.assertIn('pointInTimeBucket(item.points,timestamp,resolutionMs)', HISTORY)
        self.assertNotIn('nearestPoint(item.points,timestamp)', HISTORY)
        self.assertNotIn('stepPointAt(item.points,timestamp)', HISTORY)

    def test_hover_snaps_to_a_real_primary_measurement(self):
        self.assertIn('function nearestChartTimestamp(chart,timestamp)', HISTORY)
        self.assertIn('sharedHoverTimestamp=nearestChartTimestamp(active,pointerTimestamp)', HISTORY)
        self.assertIn('const primaryPoints=chart?.series?.[0]?.points', HISTORY)

    def test_tooltip_is_non_interactive_and_cache_busted(self):
        self.assertIn('.history-hover-tooltip', CSS)
        self.assertIn('pointer-events:none', CSS)
        self.assertIn('history.css?v=20260921-history-tooltips1', HTML)
        self.assertIn('history-chart.js?v=20261106-hover-gaps2', HTML)


if __name__ == "__main__":
    unittest.main()
