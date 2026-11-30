import importlib.util
import unittest
from pathlib import Path


PATH = Path(__file__).resolve().parents[1] / "aws" / "backfill_drive_since_charge_distance.py"
SPEC = importlib.util.spec_from_file_location("drive_distance_backfill", PATH)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class DriveSinceChargeDistanceBackfillTests(unittest.TestCase):
    def test_accepts_only_a_complete_matching_journey_sequence(self):
        aggregate = {
            "reference_at": 1000, "last_journey_id": "b", "journey_count": 2,
            "duration_minutes": 30, "energy_net_kwh": 1.5,
        }
        events = [
            {"eventType": "JOURNEY_SUMMARY", "journeyId": "a", "receivedAt": 2000,
             "durationMinutes": 10, "energyNetKwh": 0.5, "distanceKm": 6},
            {"eventType": "JOURNEY_SUMMARY", "journeyId": "b", "receivedAt": 3000,
             "durationMinutes": 20, "energyNetKwh": 1.0, "distanceKm": 12},
        ]
        self.assertEqual(18.0, MODULE.matching_distance(aggregate, events))

    def test_rejects_energy_or_count_mismatch(self):
        aggregate = {
            "reference_at": 1000, "last_journey_id": "a", "journey_count": 1,
            "duration_minutes": 10, "energy_net_kwh": 0.9,
        }
        events = [
            {"eventType": "JOURNEY_SUMMARY", "journeyId": "a", "receivedAt": 2000,
             "durationMinutes": 10, "energyNetKwh": 0.5, "distanceKm": 6},
        ]
        self.assertIsNone(MODULE.matching_distance(aggregate, events))

    def test_deduplicates_per_user_events_for_same_journey(self):
        aggregate = {
            "reference_at": 1000, "last_journey_id": "a", "journey_count": 1,
            "duration_minutes": 10, "energy_net_kwh": 0.5,
        }
        event = {"eventType": "JOURNEY_SUMMARY", "journeyId": "a", "receivedAt": 2000,
                 "durationMinutes": 10, "energyNetKwh": 0.5, "distanceKm": 6}
        self.assertEqual(6.0, MODULE.matching_distance(aggregate, [event, dict(event)]))


if __name__ == "__main__":
    unittest.main()
