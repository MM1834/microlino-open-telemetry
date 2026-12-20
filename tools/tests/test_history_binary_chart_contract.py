from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
HISTORY = (ROOT / "build/dashboard/current/js/history/history-chart.js").read_text()
HTML = (ROOT / "build/dashboard/current/index.html").read_text()
CSS = (ROOT / "build/dashboard/current/css/history.css").read_text()
APP = (ROOT / "build/dashboard/current/js/app.js").read_text()


class HistoryBinaryChartContractTests(unittest.TestCase):
    def test_charging_and_plugged_share_one_chart(self) -> None:
        self.assertIn("Ladezustand &amp; Ladekabel", HTML)
        self.assertEqual(1, HTML.count('id="charging-history-chart"'))
        self.assertNotIn('id="plugged-history-chart"', HTML)
        self.assertIn('binarySeries(samples,"charging"', HISTORY)
        self.assertIn('binarySeries(samples,"plugged"', HISTORY)

    def test_plugged_line_is_dashed_and_charging_is_solid(self) -> None:
        self.assertIn('"#a855f7",[])', HISTORY)
        self.assertIn('"#ec4899",[8,5])', HISTORY)
        self.assertIn("ctx.setLineDash(item.dash)", HISTORY)
        self.assertIn("history-legend-line.is-plugged", CSS)

    def test_binary_transitions_are_horizontal_then_vertical(self) -> None:
        self.assertIn("function binaryStepPath(points,endTs,maxGapMs=Infinity)", HISTORY)
        self.assertIn("path.push({ts:current.ts,value:previous.value})", HISTORY)
        self.assertIn("path.push({ts:current.ts,value:current.value, gap})", HISTORY)
        self.assertIn('[[1,"Ein"],[0,"Aus"]]', HISTORY)

    def test_automatic_render_keeps_selected_range_and_button_in_sync(self) -> None:
        self.assertIn("async function render(hours=currentRangeHours)", HISTORY)
        self.assertIn("ALLOWED_RANGES.includes(requestedHours)?requestedHours:currentRangeHours", HISTORY)
        self.assertIn("updateRangeButtons(hours)", HISTORY)
        self.assertNotIn("async function render(hours=24)", HISTORY)

    def test_failed_refresh_keeps_last_successful_charts_visible(self) -> None:
        self.assertIn('updateRequestStatus("History-Aktualisierung fehlgeschlagen · letzte Daten bleiben sichtbar",true)', HISTORY)
        self.assertIn("return false;", HISTORY)
        self.assertIn('id="history-request-status"', HTML)
        self.assertIn("requestId!==latestRenderRequest", HISTORY)
        self.assertIn("inFlightHistoryKey!==requestKey", HISTORY)

    def test_vehicle_poll_does_not_reload_history_every_five_seconds(self) -> None:
        vehicle_callback = APP.split("onVehicles: vehicles => {", 1)[1].split("onOnboardingRequired:", 1)[0]
        self.assertEqual(1, vehicle_callback.count("MOTHistoryChart?.render?.()"))
        self.assertIn("if (selected !== previous)", vehicle_callback)

    def test_history_has_explicit_refresh_for_the_selected_range(self) -> None:
        self.assertIn('id="history-refresh"', HTML)
        self.assertIn('document.getElementById("history-refresh")', HISTORY)
        self.assertIn("await render(currentRangeHours)", HISTORY)
        self.assertRegex(HTML, r'history-chart\.js\?v=[^" ]+')

    def test_net_power_history_reports_last_real_measurement_freshness(self) -> None:
        self.assertIn('id="power-history-status"', HTML)
        self.assertIn("updatePowerStatus(powerSource,resolutionSeconds)", HISTORY)
        self.assertIn('document.getElementById("power-history-status")', HISTORY)
        self.assertIn("MOTFreshness.status(last.ts,intervalMs*1.5", HISTORY)
        self.assertIn('${freshness} (${translated("Stillstand oder offline")})', HISTORY)
        status_call = HISTORY.index("updatePowerStatus(powerSource,resolutionSeconds)")
        gap_call = HISTORY.index("const powerSamples=closeInactiveGaps")
        self.assertLess(status_call, gap_call)

    def test_supply_voltage_axis_keeps_decimal_precision(self) -> None:
        supply = HISTORY.split('canvasId:"supply-history-chart"', 1)[1].split('});', 1)[0]
        self.assertIn("axisDecimals:1", supply)
        self.assertIn("toFixed(o.axisDecimals??0)", HISTORY)


if __name__ == "__main__":
    unittest.main()
