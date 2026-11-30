import unittest

from drive_since_trip_reset_state import TripResetState, apply, apply_backfill, distance_km


class TripResetStateTests(unittest.TestCase):
    def test_detects_drop_and_counts_from_observation(self):
        state = apply(TripResetState(), 18.4, 1000)
        state = apply(state, 0.2, 2000)
        state = apply(state, 4.7, 3000)
        self.assertEqual(2000, state.reference_at)
        self.assertAlmostEqual(4.5, distance_km(state))

    def test_ignores_small_backstep_and_old_sample(self):
        state = apply(TripResetState(), 10.0, 1000)
        state = apply(state, 9.7, 2000)
        state = apply(state, 2.0, 1500)
        self.assertEqual(0, state.reference_at)
        self.assertIsNone(distance_km(state))

    def test_backfill_detects_reset_behind_newer_live_value(self):
        state = apply(TripResetState(), 3.8, 5000)
        state = apply_backfill(state, [(1000, 18.4), (2000, 0.2), (3000, 2.5)])
        self.assertEqual(2000, state.reference_at)
        self.assertEqual(0.2, state.reference_trip_km)
        self.assertEqual(5000, state.latest_at)
        self.assertEqual(3.8, state.latest_trip_km)
        self.assertAlmostEqual(3.6, distance_km(state))

    def test_backfill_replay_is_idempotent(self):
        samples = [(1000, 18.4), (2000, 0.2), (3000, 2.5)]
        state = apply_backfill(TripResetState(), samples)
        replayed = apply_backfill(state, samples)
        self.assertEqual(state, replayed)
        self.assertEqual(1, replayed.reset_count)


if __name__ == "__main__":
    unittest.main()
