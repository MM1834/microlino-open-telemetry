import os
import sys
import types
import unittest
from unittest import mock
from decimal import Decimal
from pathlib import Path


sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
os.environ.setdefault("AWS_DEFAULT_REGION", "eu-north-1")

from fleet_efficiency import (  # noqa: E402
    aggregate_values, distribution_fields, previous_zurich_month, record_event,
)


class FleetEfficiencyTests(unittest.TestCase):
    def event(self, **changes):
        event = {
            "vehicleId": "vehicle-private",
            "journeyId": "journey-private",
            "receivedAt": 1788974575199,
            "distanceKm": Decimal("100"),
            "energyDrawnKwh": Decimal("9"),
            "energyRegenKwh": Decimal("1.5"),
            "energyNetKwh": Decimal("7.5"),
            "socUsed": Decimal("50"),
            "energySource": "firmware_counter",
        }
        event.update(changes)
        return event

    def test_declared_capacity_contributes_to_soc_equivalent(self):
        values = aggregate_values(self.event(), {
            "batteryCapacityKwh": Decimal("15"),
            "batteryCapacityVerificationStatus": "DECLARED",
        })
        self.assertEqual("2026-09", values["month"])
        self.assertEqual(Decimal("7.5"), values["socEquivalentKwh"])
        self.assertEqual(Decimal(1), values["socComparisonIncludedCount"])
        self.assertEqual(Decimal(1), values["firmwareJourneyCount"])

    def test_missing_or_conflicting_capacity_excludes_only_soc_comparison(self):
        for profile in ({}, {
            "batteryCapacityKwh": Decimal("10.5"),
            "batteryCapacityVerificationStatus": "CONFLICT",
        }):
            values = aggregate_values(self.event(), profile)
            self.assertEqual(Decimal("100"), values["distanceKm"])
            self.assertEqual(Decimal("7.5"), values["energyNetKwh"])
            self.assertEqual(Decimal(0), values["socEquivalentKwh"])
            self.assertEqual(Decimal(1), values["socComparisonExcludedCount"])

    def test_marker_is_stable_but_identifiers_are_not_in_aggregate_fields(self):
        first = aggregate_values(self.event(), {})
        second = aggregate_values(self.event(), {})
        changed = aggregate_values(self.event(journeyId="other"), {})
        self.assertEqual(first["markerId"], second["markerId"])
        self.assertNotEqual(first["markerId"], changed["markerId"])
        self.assertNotIn("vehicleId", first)
        self.assertNotIn("journeyId", first)

    def test_telemetry_source_count_is_separate(self):
        values = aggregate_values(self.event(energySource="telemetry_estimate"), {})
        self.assertEqual(Decimal(0), values["firmwareJourneyCount"])
        self.assertEqual(Decimal(1), values["telemetryJourneyCount"])

    def test_journey_histograms_and_evidence_coverage_are_anonymous(self):
        values = aggregate_values(self.event(
            distanceKm=Decimal("12"), energyNetKwh=Decimal("0.9"),
            altitudeAscentM=Decimal("80"), altitudeDescentM=Decimal("30"),
        ), {})
        self.assertEqual(Decimal(1), values["journeyDistanceBin03"])
        self.assertEqual(Decimal(1), values["journeyConsumptionBin02"])
        self.assertEqual(Decimal(1), values["energyEvidenceJourneyCount"])
        self.assertEqual(Decimal(1), values["altitudeJourneyCount"])
        self.assertEqual(Decimal("12"), values["altitudeDistanceKm"])
        self.assertNotIn("vehicleId", values)

    def test_month_close_derives_bounded_journey_and_vehicle_day_quantiles(self):
        aggregate = {
            "journeyDistanceBin01": Decimal(1),
            "journeyDistanceBin02": Decimal(2),
            "journeyDistanceBin03": Decimal(1),
            "journeyConsumptionBin01": Decimal(1),
            "journeyConsumptionBin02": Decimal(2),
            "journeyConsumptionBin03": Decimal(1),
        }
        fields = distribution_fields(aggregate, [
            {"distanceKm": Decimal("8"), "energyNetKwh": Decimal("0.5")},
            {"distanceKm": Decimal("32"), "energyNetKwh": Decimal("2.8")},
        ])
        self.assertEqual(Decimal(2), fields["activeVehicleDayCount"])
        self.assertEqual(Decimal("10"), fields["journeyDistanceKmMedianBinEdge"])
        self.assertEqual(Decimal("8"), fields["journeyConsumptionKwhPer100KmMedianBinEdge"])
        self.assertEqual(Decimal("10"), fields["vehicleDayDistanceKmP25BinEdge"])
        self.assertEqual(Decimal("40"), fields["vehicleDayDistanceKmP75BinEdge"])
        self.assertEqual(Decimal(1), fields["vehicleDayDistanceBin02"])
        self.assertEqual(Decimal(1), fields["vehicleDayDistanceBin04"])

    def test_refinalization_without_temporary_days_does_not_emit_zero_day_stats(self):
        fields = distribution_fields({"journeyDistanceBin02": Decimal(3)}, [])
        self.assertEqual(Decimal("10"), fields["journeyDistanceKmMedianBinEdge"])
        self.assertNotIn("activeVehicleDayCount", fields)
        self.assertFalse(any(key.startswith("vehicleDay") for key in fields))

    def test_missing_energy_keeps_distance_distribution_but_marks_coverage_gap(self):
        values = aggregate_values(self.event(
            distanceKm=Decimal("7"), energyNetKwh=None,
        ), {})
        self.assertEqual(Decimal(1), values["journeyDistanceBin02"])
        self.assertEqual(Decimal(1), values["energyMissingJourneyCount"])
        self.assertEqual(Decimal(0), values["energyNetKwh"])

    def test_logical_journey_month_and_vehicle_day_are_one_transaction(self):
        class TypeSerializer:
            def serialize(self, value):
                if isinstance(value, Decimal):
                    return {"N": str(value)}
                if isinstance(value, int):
                    return {"N": str(value)}
                return {"S": str(value)}

        boto3_module = types.ModuleType("boto3")
        dynamodb_module = types.ModuleType("boto3.dynamodb")
        types_module = types.ModuleType("boto3.dynamodb.types")
        types_module.TypeSerializer = TypeSerializer
        boto3_module.dynamodb = dynamodb_module
        dynamodb_module.types = types_module
        class ProfileTable:
            def get_item(self, **_kwargs):
                return {"Item": {}}

        class Client:
            transaction = None

            def transact_write_items(self, **kwargs):
                self.transaction = kwargs["TransactItems"]

        client = Client()
        with mock.patch.dict(sys.modules, {
            "boto3": boto3_module,
            "boto3.dynamodb": dynamodb_module,
            "boto3.dynamodb.types": types_module,
        }):
            self.assertTrue(record_event(
                client, "markers", "monthly", "vehicle-days", ProfileTable(),
                self.event(), now=1_000,
            ))
        self.assertEqual(3, len(client.transaction))
        self.assertEqual("markers", client.transaction[0]["Put"]["TableName"])
        self.assertEqual("monthly", client.transaction[1]["Update"]["TableName"])
        self.assertEqual("vehicle-days", client.transaction[2]["Update"]["TableName"])
        day_item = client.transaction[2]["Update"]
        self.assertNotIn("vehicle-private", str(day_item))
        self.assertIn("vehicleDayKey", str(day_item))

    def test_pre_start_journey_keeps_legacy_totals_without_partial_distribution(self):
        values = aggregate_values(self.event(), {}, include_statistics=False)
        self.assertEqual(Decimal("100"), values["distanceKm"])
        self.assertEqual(Decimal("7.5"), values["energyNetKwh"])
        self.assertFalse(any("Bin" in key for key in values))
        self.assertNotIn("altitudeJourneyCount", values)

    def test_previous_month_uses_zurich_calendar(self):
        self.assertEqual("2026-08", previous_zurich_month(1789036909))


if __name__ == "__main__":
    unittest.main()
