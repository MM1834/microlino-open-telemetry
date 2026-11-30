import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from journey_state import (  # noqa: E402
    CHARGING_MOVEMENT_GUARD_MS, FIRMWARE_COUNTER_GRACE_MS,
    FIRMWARE_COUNTER_WAIT_MS, INACTIVITY_TIMEOUT_MS, JourneyState,
    MIN_DISTANCE_KM, STOP_DELAY_MS,
    apply_inactivity_timeout, apply_journey_update, clear_journey,
    summarize_journey,
)


class JourneyStateTests(unittest.TestCase):
    def test_charging_counter_grace_allows_ten_minutes_for_delayed_upload(self):
        self.assertEqual(10 * 60 * 1000, FIRMWARE_COUNTER_GRACE_MS)

    def update(self, state, suffix, value, timestamp):
        return apply_journey_update(state, suffix, value, timestamp)

    def started(self):
        state = JourneyState()
        state = self.update(state, "display/soc", 80, 1_000)
        state = self.update(state, "display/odometer_km", 100, 1_010)
        return self.update(state, "display/speed_kmh", 20, 1_020)

    def test_recent_real_movement_marker_survives_journey_clear(self):
        state = self.started()
        self.assertEqual(1_020, state.last_observed_moving_at)
        cleared = clear_journey(state, reason="distance_too_short", completed_at=2_000)
        self.assertEqual(1_020, cleared.last_observed_moving_at)

    def eligible_estimate(self):
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", 8_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 32_000)
        state = self.update(state, "display/odometer_km", 104, 33_000)
        state = self.update(state, "display/soc", 77, 33_010)
        return self.update(state, "display/speed_kmh", 0, 33_020)

    def test_existing_telemetry_yields_labelled_estimate(self):
        state = self.eligible_estimate()
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual("telemetry_estimate", summary.energy_source)
        self.assertEqual("Telemetrie-Schätzung", summary.source_flag)
        self.assertAlmostEqual(4.0, summary.distance_km)
        self.assertAlmostEqual(0.066667, summary.energy_net_kwh, places=5)

    def test_two_kilometres_is_the_inclusive_minimum(self):
        self.assertEqual(2.0, MIN_DISTANCE_KM)
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", 8_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 32_000)
        state = self.update(state, "display/odometer_km", 102, 33_000)
        state = self.update(state, "display/soc", 78, 33_010)
        state = self.update(state, "display/speed_kmh", 0, 33_020)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual(2.0, summary.distance_km)

    def test_less_than_two_kilometres_remains_too_short(self):
        state = self.started()
        state = self.update(state, "display/odometer_km", 101.9, 33_000)
        state = self.update(state, "display/soc", 78, 33_010)
        state = self.update(state, "display/speed_kmh", 0, 33_020)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertIsNone(summary)
        self.assertEqual("distance_too_short", reason)

    def test_backward_odometer_outlier_does_not_discard_complete_journey(self):
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", 8_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 32_000)
        state = self.update(state, "display/odometer_km", 102, 33_000)

        # A stale value after a sufficiently long interval used to mark the
        # whole journey invalid. Keep the last trusted endpoint instead.
        state = self.update(state, "display/odometer_km", 17, 64_000)
        self.assertEqual(102, state.last_odometer)
        self.assertEqual(102, state.latest_odometer)
        self.assertTrue(state.odometer_valid)
        self.assertEqual(1, state.odometer_anomaly_count)

        state = self.update(state, "display/odometer_km", 104, 95_000)
        state = self.update(state, "display/soc", 77, 95_010)
        state = self.update(state, "display/speed_kmh", 0, 95_020)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual(4, summary.distance_km)
        self.assertEqual(1, summary.odometer_anomaly_count)

    def test_altitude_uses_throttling_deadband_and_rejects_implausible_jump(self):
        state = JourneyState()
        state = self.update(state, "location/altitude_m", 400, 1_000)
        state = self.update(state, "display/soc", 80, 1_010)
        state = self.update(state, "display/odometer_km", 100, 1_020)
        state = self.update(state, "display/speed_kmh", 20, 1_030)
        state = self.update(state, "location/altitude_m", 403, 31_000)
        self.assertEqual(0, state.altitude_ascent_m)
        state = self.update(state, "location/altitude_m", 408, 61_000)
        self.assertEqual(8, state.altitude_ascent_m)
        state = self.update(state, "location/altitude_m", 2500, 91_000)
        self.assertEqual(8, state.altitude_ascent_m)
        state = self.update(state, "location/altitude_m", 398, 121_000)
        self.assertEqual(10, state.altitude_descent_m)

    def test_summary_contains_filtered_ascent_descent_and_net_delta(self):
        state = self.started()
        state = self.update(state, "location/altitude_m", 400, 31_000)
        state = self.update(state, "location/altitude_m", 412, 61_000)
        state = self.update(state, "location/altitude_m", 405, 91_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 92_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 122_000)
        state = self.update(state, "display/odometer_km", 104, 123_000)
        state = self.update(state, "display/soc", 77, 123_010)
        state = self.update(state, "display/speed_kmh", 0, 123_020)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual(12, summary.altitude_ascent_m)
        self.assertEqual(7, summary.altitude_descent_m)
        self.assertEqual(5, summary.altitude_delta_m)

    def test_short_stop_does_not_split_journey(self):
        state = self.started()
        state = self.update(state, "display/speed_kmh", 0, 2_000)
        state = self.update(state, "display/speed_kmh", 10, 100_000)
        self.assertEqual(0, state.stopped_at)
        summary, reason = summarize_journey(state, 2_000 + STOP_DELAY_MS)
        self.assertIsNone(summary)
        self.assertEqual("not_due", reason)

    def test_frequent_speed_samples_keep_full_journey_duration(self):
        state = self.started()
        for timestamp in range(6_020, 20 * 60 * 1000, 5_000):
            state = self.update(state, "display/speed_kmh", 45, timestamp)
        state = self.update(state, "display/odometer_km", 114, 20 * 60 * 1000)
        state = self.update(state, "display/soc", 71, 20 * 60 * 1000 + 10)
        state = self.update(state, "display/speed_kmh", 0, 20 * 60 * 1000 + 30_030)
        state = self.update(state, "journey/energy_counter_id", "duration-test", 20 * 60 * 1000 + 30_040)
        state = self.update(state, "journey/energy_drawn_wh", 1_000, 20 * 60 * 1000 + 30_050)
        state = self.update(state, "journey/energy_regen_wh", 0, 20 * 60 * 1000 + 30_060)
        state = self.update(state, "journey/energy_net_wh", 1_000, 20 * 60 * 1000 + 30_070)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual(20, summary.duration_minutes)
        self.assertGreater(state.last_observed_moving_at - state.started_at, 19 * 60 * 1000)

    def test_offline_waits_for_inactivity_timeout_without_terminal_signal(self):
        state = self.started()
        state = self.update(state, "status/online", False, 2_000)
        self.assertEqual(0, state.stopped_at)
        self.assertEqual(2_000, state.offline_at)

    def test_inactivity_timeout_seals_at_last_received_signal(self):
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", 8_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 32_000)
        state = self.update(state, "display/odometer_km", 104, 33_000)
        state = self.update(state, "display/soc", 77, 33_010)
        before = apply_inactivity_timeout(
            state, 33_010 + INACTIVITY_TIMEOUT_MS - 1
        )
        self.assertEqual(0, before.stopped_at)
        timed_out = apply_inactivity_timeout(
            state, 33_010 + INACTIVITY_TIMEOUT_MS
        )
        self.assertEqual(33_010, timed_out.stopped_at)
        self.assertEqual("telemetry_timeout", timed_out.stop_trigger)
        summary, reason = summarize_journey(
            timed_out, 33_010 + INACTIVITY_TIMEOUT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual("telemetry_timeout", summary.completion_trigger)

    def test_new_telemetry_cancels_pending_offline_marker(self):
        state = self.started()
        state = self.update(state, "status/online", False, 2_000)
        state = self.update(state, "display/soc", 79, 3_000)
        self.assertEqual(0, state.offline_at)
        self.assertTrue(state.latest_online)

    def test_long_power_gap_is_closed_at_zero(self):
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", 10_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 10_000, 100_000)
        self.assertEqual(0, state.estimated_drawn_kwh)

    def test_bms_power_takes_priority_over_display_fallback(self):
        state = self.started()
        state = self.update(state, "charging/power_signed", 80, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 3_000)
        unchanged = self.update(state, "charging/power_signed", 80, 4_000)
        self.assertEqual(state, unchanged)

    def test_firmware_counter_takes_priority_when_valid(self):
        state = self.eligible_estimate()
        state = self.update(state, "journey/energy_counter_id", "boot-7-trip-1", 33_100)
        state = self.update(state, "journey/energy_drawn_wh", 700, 33_110)
        state = self.update(state, "journey/energy_regen_wh", 100, 33_120)
        state = self.update(state, "journey/energy_net_wh", 600, 33_130)
        state = self.update(state, "journey/regen_peak_w", 7_850, 33_140)
        summary, reason = summarize_journey(state, state.stopped_at + STOP_DELAY_MS)
        self.assertEqual("eligible", reason)
        self.assertEqual("Firmware-Zähler", summary.source_flag)
        self.assertAlmostEqual(0.6, summary.energy_net_kwh)
        self.assertEqual(7_850, summary.regen_peak_w)
        self.assertEqual("firmware_counter", summary.regen_peak_source)
        cleared = clear_journey(state, reason="eligible", completed_at=700_000)
        self.assertEqual(7_850, cleared.last_completed_regen_peak_w)
        self.assertEqual(7_850, cleared.max_regen_peak_w)
        self.assertEqual("boot-7-trip-1", cleared.max_regen_peak_journey_id)
        self.assertEqual("firmware_counter", cleared.max_regen_peak_source)

    def test_existing_bms_power_builds_aws_observed_peak_while_moving(self):
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", -5_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", -7_250, 3_000)
        self.assertEqual(7_250, state.telemetry_regen_peak_w)
        self.assertEqual(3_000, state.telemetry_regen_peak_at)
        state = self.update(state, "bms/vehicle_power_w", 10_000, 32_000)
        state = self.update(state, "bms/vehicle_power_w", 10_000, 62_000)
        state = self.update(state, "display/odometer_km", 104, 63_000)
        state = self.update(state, "display/soc", 77, 63_010)
        state = self.update(state, "display/speed_kmh", 0, 63_020)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual(7_250, summary.regen_peak_w)
        self.assertEqual("aws_observed", summary.regen_peak_source)
        cleared = clear_journey(state, reason="eligible", completed_at=800_000)
        self.assertEqual("aws_observed", cleared.last_completed_regen_peak_source)
        self.assertEqual("aws_observed", cleared.max_regen_peak_source)

    def test_aws_peak_ignores_stopped_stale_and_out_of_range_power(self):
        state = self.started()
        state = self.update(state, "display/speed_kmh", 0, 2_000)
        state = self.update(state, "bms/vehicle_power_w", -8_000, 3_000)
        self.assertIsNone(state.telemetry_regen_peak_w)
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", -21_000, 2_000)
        self.assertIsNone(state.telemetry_regen_peak_w)
        state = self.update(state, "bms/vehicle_power_w", -6_000, 40_000)
        self.assertIsNone(state.telemetry_regen_peak_w)

    def test_regen_peak_is_monotonic_and_bounded(self):
        state = self.started()
        state = self.update(state, "journey/regen_peak_w", 4_000, 2_000)
        state = self.update(state, "journey/regen_peak_w", 3_900, 3_000)
        self.assertTrue(state.firmware_counter_invalid)
        state = self.started()
        state = self.update(state, "journey/regen_peak_w", 20_001, 2_000)
        self.assertTrue(state.firmware_counter_invalid)

    def test_drawn_and_regen_counters_derive_net_without_net_topic(self):
        state = self.eligible_estimate()
        state = self.update(state, "journey/energy_counter_id", "boot-8-trip-2", 33_100)
        state = self.update(state, "journey/energy_drawn_wh", 750, 33_110)
        state = self.update(state, "journey/energy_regen_wh", 150, 33_120)
        summary, reason = summarize_journey(state, state.stopped_at + STOP_DELAY_MS)
        self.assertEqual("eligible", reason)
        self.assertEqual("firmware_counter", summary.energy_source)
        self.assertAlmostEqual(0.75, summary.energy_drawn_kwh)
        self.assertAlmostEqual(0.15, summary.energy_regen_kwh)
        self.assertAlmostEqual(0.6, summary.energy_net_kwh)

    def test_stale_firmware_checkpoint_falls_back_to_estimate(self):
        state = self.eligible_estimate()
        state = self.update(state, "journey/energy_counter_id", "boot-8-trip-3", 32_000)
        state = self.update(state, "journey/energy_drawn_wh", 750, 32_010)
        state = self.update(state, "journey/energy_regen_wh", 150, 32_020)
        state = self.update(state, "display/speed_kmh", 20, 34_000)
        state = self.update(state, "display/speed_kmh", 0, 34_020)
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual("telemetry_estimate", summary.energy_source)
        self.assertEqual("Telemetrie-Schätzung", summary.source_flag)

    def test_counter_change_falls_back_to_estimate(self):
        state = self.eligible_estimate()
        state = self.update(state, "journey/energy_counter_id", "one", 33_100)
        state = self.update(state, "journey/energy_counter_id", "two", 33_110)
        state = self.update(state, "journey/energy_net_wh", 600, 33_120)
        summary, _ = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS + FIRMWARE_COUNTER_WAIT_MS
        )
        self.assertEqual("Telemetrie-Schätzung", summary.source_flag)
        self.assertEqual("speed_zero", summary.completion_trigger)

    def test_normal_stop_waits_for_late_firmware_counter(self):
        state = self.eligible_estimate()
        summary, reason = summarize_journey(
            state, state.stopped_at + STOP_DELAY_MS
        )
        self.assertIsNone(summary)
        self.assertEqual("not_due", reason)

        counter_at = state.stopped_at + STOP_DELAY_MS + 6 * 60 * 1000
        state = self.update(state, "journey/energy_counter_id", "late-trip", counter_at)
        state = self.update(state, "journey/energy_drawn_wh", 823, counter_at + 1)
        state = self.update(state, "journey/energy_regen_wh", 163, counter_at + 2)
        summary, reason = summarize_journey(state, counter_at + 2)
        self.assertEqual("eligible", reason)
        self.assertEqual("firmware_counter", summary.energy_source)
        self.assertAlmostEqual(0.66, summary.energy_net_kwh)

    def test_resumed_movement_can_finalize_stable_stop_before_counter_wait(self):
        state = self.eligible_estimate()
        resumed_at = state.stopped_at + STOP_DELAY_MS + 4 * 60 * 1000
        summary, reason = summarize_journey(
            state, resumed_at, finalize_stable_stop=True
        )
        self.assertEqual("eligible", reason)
        self.assertEqual("telemetry_estimate", summary.energy_source)
        self.assertEqual(state.stopped_at, summary.ended_at)

    def test_standard_can_charging_seals_active_journey(self):
        state = self.started()
        state = self.update(state, "bms/vehicle_power_w", 8_000, 2_000)
        state = self.update(state, "bms/vehicle_power_w", 8_000, 32_000)
        state = self.update(state, "display/odometer_km", 104, 33_000)
        state = self.update(state, "display/soc", 77, 33_010)
        state = self.update(state, "charging/is_charging", True, 33_015)
        self.assertFalse(state.charging_after_stop)
        accepted_at = state.last_moving_at + CHARGING_MOVEMENT_GUARD_MS
        state = self.update(state, "charging/is_charging", True, accepted_at)
        summary, reason = summarize_journey(
            state, accepted_at + FIRMWARE_COUNTER_GRACE_MS
        )
        self.assertIsNotNone(summary)
        self.assertEqual("eligible", reason)
        self.assertTrue(state.charging_after_stop)

    def test_standard_can_charging_after_speed_zero_seals_immediately(self):
        state = self.eligible_estimate()
        state = self.update(state, "charging/plugged", True, 34_000)
        self.assertTrue(state.charging_after_stop)
        self.assertEqual("speed_zero", state.stop_trigger)
        summary, reason = summarize_journey(state, 34_000)
        self.assertIsNone(summary)
        self.assertEqual("not_due", reason)

    def test_legacy_firmware_falls_back_after_counter_grace(self):
        state = self.eligible_estimate()
        state = self.update(state, "charging/plugged", True, 34_000)
        repeated = self.update(state, "charging/is_charging", True, 39_000)
        self.assertEqual(state.firmware_wait_until, repeated.firmware_wait_until)
        summary, reason = summarize_journey(
            repeated, 34_000 + FIRMWARE_COUNTER_GRACE_MS
        )
        self.assertEqual("eligible", reason)
        self.assertEqual("telemetry_estimate", summary.energy_source)

    def test_complete_firmware_counter_ends_grace_early(self):
        state = self.eligible_estimate()
        state = self.update(state, "charging/plugged", True, 34_000)
        state = self.update(state, "journey/energy_counter_id", "boot-trip", 34_010)
        state = self.update(state, "journey/energy_drawn_wh", 750, 34_020)
        state = self.update(state, "journey/energy_regen_wh", 150, 34_030)
        summary, reason = summarize_journey(state, 34_030)
        self.assertEqual("eligible", reason)
        self.assertEqual("firmware_counter", summary.energy_source)

    def test_charging_glitch_during_recent_movement_does_not_split_journey(self):
        state = self.started()
        state = self.update(state, "display/speed_kmh", 60, 62_000)
        unchanged = self.update(state, "charging/plugged", True, 62_500)
        self.assertEqual(state, unchanged)
        resumed = self.update(unchanged, "display/speed_kmh", 50, 122_000)
        self.assertEqual(state.active_id, resumed.active_id)
        self.assertFalse(resumed.charging_after_stop)

    def test_charging_after_stop_does_not_reject_completed_journey(self):
        state = self.eligible_estimate()
        state = self.update(state, "charging/is_charging", True, 34_000)
        summary, reason = summarize_journey(
            state, 34_000 + FIRMWARE_COUNTER_GRACE_MS
        )
        self.assertEqual("eligible", reason)
        self.assertIsNotNone(summary)

    def test_speed_noise_after_charging_cannot_reopen_sealed_journey(self):
        state = self.eligible_estimate()
        state = self.update(state, "charging/plugged", True, 34_000)
        sealed_stop = state.stopped_at
        state = self.update(state, "display/speed_kmh", 10, 40_000)
        self.assertEqual(sealed_stop, state.stopped_at)
        self.assertTrue(state.charging_after_stop)
        summary, reason = summarize_journey(
            state, 34_000 + FIRMWARE_COUNTER_GRACE_MS
        )
        self.assertIsNotNone(summary)
        self.assertEqual("eligible", reason)

    def test_clear_retains_endpoint_cache_for_next_start(self):
        state = clear_journey(self.eligible_estimate())
        self.assertIsNone(state.active_id)
        self.assertEqual(104, state.latest_odometer)
        self.assertEqual(77, state.latest_soc)

    def test_clear_persists_latest_exclusion_diagnostics(self):
        active = self.eligible_estimate()
        state = clear_journey(
            active, reason="charging_observed", completed_at=700_000
        )
        self.assertEqual(active.active_id, state.last_completed_journey_id)
        self.assertEqual(700_000, state.last_completion_at)
        self.assertEqual("charging_observed", state.last_completion_reason)
        self.assertEqual("charging_observed", state.last_exclusion_reason)

    def test_eligible_completion_clears_previous_exclusion(self):
        active = self.eligible_estimate()
        active = active.__class__(
            **{
                **active.__dict__,
                "last_exclusion_reason": "distance_too_short",
                "last_completion_reason": "distance_too_short",
            }
        )
        state = clear_journey(active, reason="eligible", completed_at=800_000)
        self.assertEqual("eligible", state.last_completion_reason)
        self.assertIsNone(state.last_exclusion_reason)


if __name__ == "__main__":
    unittest.main()
