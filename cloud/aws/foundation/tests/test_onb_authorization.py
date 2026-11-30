import base64
import json
import os
import sys
import types
import unittest
from pathlib import Path


TEMPLATE = Path(__file__).parents[1] / "template.yaml"


def inline_code(resource_name):
    lines = TEMPLATE.read_text(encoding="utf-8").splitlines()
    resource = f"  {resource_name}:"
    start = lines.index(resource)
    zip_line = next(
        index for index in range(start, len(lines))
        if lines[index] == "        ZipFile: |"
    )
    code = []
    for line in lines[zip_line + 1:]:
        if line.strip() and not line.startswith("          "):
            break
        code.append(line[10:] if line.strip() else "")
    return "\n".join(code) + "\n"


class KeyExpression:
    def __init__(self, name):
        self.name = name

    def eq(self, value):
        return KeyCondition(self.name, "eq", value)

    def between(self, lower, upper):
        return KeyCondition(self.name, "between", (lower, upper))


class KeyCondition:
    def __init__(self, name, operator, value):
        self.name = name
        self.operator = operator
        self.value = value

    def __and__(self, other):
        return self, other

    def __getitem__(self, index):
        return (self.name, self.value)[index]


class FakeClientError(Exception):
    def __init__(self, code="Error", status=500):
        super().__init__(code)
        self.response = {
            "Error": {"Code": code},
            "ResponseMetadata": {"HTTPStatusCode": status},
        }


class FakeManagement:
    def __init__(self):
        self.posts = []
        self.deletes = []

    def post_to_connection(self, **kwargs):
        self.posts.append(kwargs)

    def delete_connection(self, **kwargs):
        self.deletes.append(kwargs["ConnectionId"])


class FakeIotData:
    def __init__(self):
        self.publications = []

    def publish(self, **kwargs):
        self.publications.append(kwargs)


class FakeBoto3(types.ModuleType):
    def __init__(self, tables, management=None):
        super().__init__("boto3")
        self.tables = tables
        self.management = management or FakeManagement()
        self.iot_data = FakeIotData()

    def resource(self, name):
        assert name == "dynamodb"
        tables = self.tables
        return types.SimpleNamespace(Table=lambda table_name: tables[table_name])

    def client(self, name, **_kwargs):
        if name == "apigatewaymanagementapi":
            return self.management
        if name == "iot-data":
            return self.iot_data
        raise AssertionError(name)


def load_lambda(resource_name, tables, environment, management=None):
    tables = dict(tables)
    environment = dict(environment)
    if resource_name == "StateIngestFunction":
        tables.setdefault("__debug__", VehicleHistoryTable())
        environment.setdefault("DEBUG_TABLE_NAME", "__debug__")
    boto3 = FakeBoto3(tables, management)
    old_modules = {
        name: sys.modules.get(name)
        for name in (
            "boto3", "boto3.dynamodb", "boto3.dynamodb.conditions",
            "botocore", "botocore.exceptions"
        )
    }
    sys.modules["boto3"] = boto3
    sys.modules["boto3.dynamodb"] = types.ModuleType("boto3.dynamodb")
    conditions = types.ModuleType("boto3.dynamodb.conditions")
    conditions.Key = KeyExpression
    sys.modules["boto3.dynamodb.conditions"] = conditions
    sys.modules["botocore"] = types.ModuleType("botocore")
    exceptions = types.ModuleType("botocore.exceptions")
    exceptions.ClientError = FakeClientError
    sys.modules["botocore.exceptions"] = exceptions
    previous_environment = os.environ.copy()
    os.environ.update(environment)
    module = types.ModuleType(f"test_{resource_name}")
    try:
        exec(compile(inline_code(resource_name), resource_name, "exec"), module.__dict__)
    finally:
        os.environ.clear()
        os.environ.update(previous_environment)
        for name, previous_module in old_modules.items():
            if previous_module is None:
                sys.modules.pop(name, None)
            else:
                sys.modules[name] = previous_module
    return module


class AccessTable:
    def __init__(self, assignments):
        self.assignments = assignments

    def query(self, **kwargs):
        user_sub = kwargs["KeyConditionExpression"][1]
        return {"Items": [
            {"vehicleId": vehicle_id, **self._item(value)}
            for (subject, vehicle_id), value in self.assignments.items()
            if subject == user_sub
        ]}

    def get_item(self, **kwargs):
        key = kwargs["Key"]
        value = self.assignments.get((key["userSub"], key["vehicleId"]))
        return {"Item": self._item(value)} if value else {}

    @staticmethod
    def _item(value):
        if isinstance(value, tuple):
            return {"status": value[0], "role": value[1]}
        return {"status": value, "role": "OWNER"}


class VehicleStateTable:
    def query(self, **kwargs):
        vehicle_id = kwargs["KeyConditionExpression"][1]
        if vehicle_id != "alpha":
            return {"Items": []}
        return {"Items": [{
            "vehicleId": "alpha", "topicSuffix": "status/online",
            "value": True, "receivedAt": 10, "valueType": "boolean",
            "payloadBytes": 4,
        }]}


class MutableVehicleStateTable:
    def __init__(self):
        self.items = {}

    def update_item(self, Key, **kwargs):
        key = (Key["vehicleId"], Key["topicSuffix"])
        previous = self.items.get(key)
        values = kwargs["ExpressionAttributeValues"]
        if previous and previous.get("receivedAt", 0) > values[":r"]:
            raise FakeClientError("ConditionalCheckFailedException", 400)
        self.items[key] = {
            "vehicleId": Key["vehicleId"],
            "topicSuffix": Key["topicSuffix"],
            "value": values[":v"],
            "valueType": values[":t"],
            "receivedAt": values[":r"],
            "fullTopic": values[":f"],
            "category": values[":c"],
            "payloadBytes": values[":b"],
            "payloadText": values[":p"],
        }
        return {"Attributes": dict(previous)} if previous else {}


class VehicleHistoryTable:
    def __init__(self, items=None):
        self.items = list(items or [])

    def put_item(self, Item, **_kwargs):
        if any(
            item["vehicleId"] == Item["vehicleId"]
            and item["sampleKey"] == Item["sampleKey"]
            for item in self.items
        ):
            raise FakeClientError("ConditionalCheckFailedException", 400)
        self.items.append(dict(Item))

    def query(self, **kwargs):
        vehicle_condition, range_condition = kwargs["KeyConditionExpression"]
        vehicle_id = vehicle_condition.value
        lower, upper = range_condition.value
        return {"Items": [
            dict(item) for item in self.items
            if item["vehicleId"] == vehicle_id
            and lower <= item["sampleKey"] <= upper
        ]}


class JourneySessionTable:
    def __init__(self, items=None):
        self.items = dict(items or {})

    def get_item(self, **kwargs):
        item = self.items.get(kwargs["Key"]["vehicleId"])
        return {"Item": dict(item)} if item else {}


class ConnectionTable:
    def __init__(self, items=None):
        self.items = {item["connectionId"]: dict(item) for item in (items or [])}
        self.updates = []

    def put_item(self, Item):
        self.items[Item["connectionId"]] = dict(Item)

    def get_item(self, Key, **_kwargs):
        item = self.items.get(Key["connectionId"])
        return {"Item": dict(item)} if item else {}

    def update_item(self, Key, **kwargs):
        self.updates.append(kwargs)
        item = self.items[Key["connectionId"]]
        if ":v" in kwargs["ExpressionAttributeValues"]:
            item["vehicleId"] = kwargs["ExpressionAttributeValues"][":v"]

    def delete_item(self, Key):
        self.items.pop(Key["connectionId"], None)

    def query(self, **_kwargs):
        return {"Items": [
            {"connectionId": item["connectionId"]}
            for item in self.items.values()
        ]}


def rest_event(path, subject=None, vehicle_id=None):
    claims = {"sub": subject} if subject else {}
    return {
        "rawPath": path,
        "pathParameters": {"vehicleId": vehicle_id} if vehicle_id else {},
        "requestContext": {
            "http": {"method": "GET"},
            "authorizer": {"jwt": {"claims": claims}},
        },
    }


class VehicleApiAuthorizationTests(unittest.TestCase):
    def setUp(self):
        self.access = AccessTable({
            ("user-a", "alpha"): "ACTIVE",
            ("user-a", "beta"): "REVOKED",
            ("user-b", "beta"): "ACTIVE",
            ("viewer", "alpha"): ("ACTIVE", "VIEWER"),
            ("unknown-role", "alpha"): ("ACTIVE", "SUPPORT"),
        })
        self.history = VehicleHistoryTable([{
            "vehicleId": "alpha", "sampleKey": "soc#1700000000",
            "signal": "soc", "sampledAt": 1_700_000_000_000,
            "receivedAt": 1_700_000_001_000, "value": 55,
        }])
        self.journeys = JourneySessionTable()
        self.module = load_lambda(
            "VehicleApiFunction",
            {
                "state": VehicleStateTable(), "access": self.access,
                "history": self.history, "journeys": self.journeys,
            },
            {
                "TABLE_NAME": "state", "ACCESS_TABLE_NAME": "access",
                "HISTORY_TABLE_NAME": "history",
                "JOURNEY_SESSION_TABLE_NAME": "journeys",
            },
        )
        self.module.time = types.SimpleNamespace(time=lambda: 1_700_000_100)

    def test_missing_subject_is_denied(self):
        result = self.module.handler(rest_event("/api/vehicles"), None)
        self.assertEqual(401, result["statusCode"])

    def test_list_contains_only_active_assignments(self):
        result = self.module.handler(rest_event("/api/vehicles", "user-a"), None)
        body = json.loads(result["body"])
        self.assertEqual(["alpha"], [item["vehicleId"] for item in body["vehicles"]])

    def test_viewer_can_list_and_read_shared_vehicle(self):
        listed = self.module.handler(rest_event("/api/vehicles", "viewer"), None)
        self.assertEqual(["alpha"], [
            item["vehicleId"] for item in json.loads(listed["body"])["vehicles"]
        ])
        snapshot = self.module.handler(
            rest_event("/api/vehicles/alpha/snapshot", "viewer", "alpha"), None
        )
        self.assertEqual(200, snapshot["statusCode"])

    def test_unknown_active_role_is_denied(self):
        listed = self.module.handler(rest_event("/api/vehicles", "unknown-role"), None)
        self.assertEqual([], json.loads(listed["body"])["vehicles"])
        snapshot = self.module.handler(
            rest_event("/api/vehicles/alpha/snapshot", "unknown-role", "alpha"), None
        )
        self.assertEqual(404, snapshot["statusCode"])

    def test_snapshot_of_unassigned_vehicle_is_not_disclosed(self):
        result = self.module.handler(
            rest_event("/api/vehicles/beta/snapshot", "user-a", "beta"), None
        )
        self.assertEqual(404, result["statusCode"])
        self.assertNotIn("beta", result["body"])

    def test_history_of_unassigned_vehicle_is_not_disclosed(self):
        result = self.module.handler(
            rest_event("/api/vehicles/beta/history", "user-a", "beta"), None
        )
        self.assertEqual(404, result["statusCode"])
        self.assertNotIn("beta", result["body"])

        result = self.module.handler(
            rest_event("/api/vehicles/beta/current-journey", "user-a", "beta"), None
        )
        self.assertEqual(404, result["statusCode"])
        self.assertNotIn("beta", result["body"])

        result = self.module.handler(
            rest_event("/api/vehicles/beta/range-forecast", "user-a", "beta"), None
        )
        self.assertEqual(404, result["statusCode"])
        self.assertNotIn("beta", result["body"])

    def test_history_uses_existing_access_and_fixed_range(self):
        event = rest_event("/api/vehicles/alpha/history", "user-a", "alpha")
        event["queryStringParameters"] = {"hours": "24"}
        result = self.module.handler(event, None)
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(300, body["resolutionSeconds"])
        self.assertEqual(55, body["points"][0]["soc"])
        self.assertNotIn("rangeForecast", body)

        event["queryStringParameters"] = {"hours": "25"}
        result = self.module.handler(event, None)
        self.assertEqual(400, result["statusCode"])

    def test_viewer_can_read_assigned_vehicle_history(self):
        event = rest_event("/api/vehicles/alpha/history", "viewer", "alpha")
        event["queryStringParameters"] = {"hours": "24"}
        result = self.module.handler(event, None)
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(55, body["points"][0]["soc"])

    def test_range_forecast_is_loaded_through_separate_route(self):
        event = rest_event(
            "/api/vehicles/alpha/range-forecast", "user-a", "alpha"
        )
        result = self.module.handler(event, None)
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertEqual("alpha", body["vehicleId"])
        self.assertEqual(30, body["windowDays"])
        self.assertIn("rangeForecast", body)
        self.assertFalse(body["adapterProfilePublished"])
        self.assertEqual(1, len(self.module.iot_data.publications))
        publication = self.module.iot_data.publications[0]
        self.assertEqual("mot/alpha/range/profile/v1", publication["topic"])
        self.assertEqual(1, publication["qos"])
        self.assertTrue(publication["retain"])
        profile = json.loads(publication["payload"])
        self.assertEqual("alpha", profile["vehicleId"])
        self.assertFalse(profile["valid"])

    def test_viewer_cannot_publish_adapter_range_profile(self):
        event = rest_event(
            "/api/vehicles/alpha/range-forecast", "viewer", "alpha"
        )
        result = self.module.handler(event, None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual([], self.module.iot_data.publications)

    def test_owner_publishes_valid_vehicle_profile_from_history(self):
        self.history.items.extend([
            {"vehicleId": "alpha", "sampleKey": "odometer#1700000000",
             "signal": "odometer", "sampledAt": 1_700_000_000_000,
             "value": 100.0},
            {"vehicleId": "alpha", "sampleKey": "odometer#1700000060",
             "signal": "odometer", "sampledAt": 1_700_000_060_000,
             "value": 110.0},
            {"vehicleId": "alpha", "sampleKey": "soc#1700000001",
             "signal": "soc", "sampledAt": 1_700_000_000_000,
             "value": 80.0},
            {"vehicleId": "alpha", "sampleKey": "soc#1700000060",
             "signal": "soc", "sampledAt": 1_700_000_060_000,
             "value": 75.0},
        ])
        result = self.module.handler(rest_event(
            "/api/vehicles/alpha/range-forecast", "user-a", "alpha"
        ), None)
        body = json.loads(result["body"])
        self.assertTrue(body["adapterProfilePublished"])
        profile = json.loads(self.module.iot_data.publications[0]["payload"])
        self.assertTrue(profile["valid"])
        self.assertEqual(0, profile["targetSocPercent"])
        self.assertEqual(10, profile["confidencePercent"])
        self.assertAlmostEqual(1.46, profile["effectiveKmPerSoc"], places=2)
        self.assertEqual(7 * 24 * 3600,
                         profile["expiresAt"] - profile["calculatedAt"])

    def test_current_journey_returns_inactive_without_session(self):
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertFalse(body["active"])
        self.assertEqual([], body["points"])

    def test_current_journey_returns_last_qualified_charge_reference(self):
        self.journeys.items["alpha"] = {"chargingSummary": {
            "last_charge_soc": 92,
            "last_charge_odometer": 1200.5,
            "last_charge_at": 1_700_000_000_000,
        }}
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual({
            "soc": 92,
            "odometer": 1200.5,
            "at": 1_700_000_000_000,
        }, body["chargeReference"])

    def test_current_journey_returns_last_charge_energy_quality(self):
        self.journeys.items["alpha"] = {"chargingSummary": {
            "last_charge_soc": 91,
            "last_charge_energy_kwh": 0.4,
            "last_charge_energy_at": 1_700_000_000_000,
            "last_charge_coverage_percent": 38,
            "last_charge_soc_estimate_kwh": 1.05,
            "last_charge_start_soc": 81,
            "last_charge_end_soc": 91,
        }}
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual({
            "energyKwh": 0.4,
            "at": 1_700_000_000_000,
            "coveragePercent": 38,
            "socEstimateKwh": 1.05,
            "startSoc": 81,
            "endSoc": 91,
        }, body["lastCharge"])

    def test_current_journey_prefers_finalized_display_charge_balance(self):
        self.journeys.items["alpha"] = {
            "chargingSummary": {
                "last_charge_energy_kwh": 0.2,
                "last_charge_energy_at": 1_700_000_000_000,
            },
            "chargingDisplay": {
                "last_energy_kwh": 3.4,
                "last_discharged_kwh": 0.2,
                "last_net_kwh": 3.2,
                "last_coverage_percent": 92,
                "last_soc_estimate_kwh": 3.15,
                "last_start_soc": 45,
                "last_peak_soc": 77,
                "last_end_soc": 75,
                "last_session_count": 2,
                "last_charge_at": 1_700_000_100_000,
                "last_finalized_at": 1_700_000_200_000,
                "last_reference_soc": 75,
                "last_reference_odometer": 1201.5,
            },
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual(3.4, body["lastCharge"]["energyKwh"])
        self.assertEqual(0.2, body["lastCharge"]["dischargedKwh"])
        self.assertEqual(3.2, body["lastCharge"]["netKwh"])
        self.assertEqual(77, body["lastCharge"]["peakSoc"])
        self.assertEqual(2, body["lastCharge"]["sessionCount"])
        self.assertTrue(body["lastCharge"]["finalized"])
        self.assertEqual({
            "soc": 75,
            "odometer": 1201.5,
            "at": 1_700_000_100_000,
        }, body["chargeReference"])

    def test_current_journey_projects_finalized_driving_since_charge(self):
        reference_at = 1_699_999_000_000
        self.journeys.items["alpha"] = {"chargingSummary": {
            "last_charge_soc": 80,
            "last_charge_odometer": 1200.0,
            "last_charge_at": reference_at,
        }}
        self.journeys.items["journey#alpha"] = {
            "driveSinceCharge": {
                "reference_at": reference_at,
                "last_journey_id": "journey-2",
                "journey_count": 2,
                "duration_minutes": 48,
                "distance_km": 30.0,
                "energy_drawn_kwh": 2.7,
                "energy_regen_kwh": 0.3,
                "energy_net_kwh": 2.4,
            },
            "journey": {
                "latest_odometer": 1230.0,
                "last_completed_journey_id": "journey-2",
                "last_completion_at": 1_700_000_000_000,
            },
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual({
            "referenceAt": reference_at,
            "distanceKm": 30.0,
            "durationMinutes": 48,
            "energyNetKwh": 2.4,
            "consumptionKwhPer100Km": 8.0,
            "journeyCount": 2,
            "provisional": False,
            "distanceComplete": True,
        }, body["driveSinceCharge"])

    def test_current_journey_adds_active_values_without_persisting_them(self):
        reference_at = 1_699_999_000_000
        self.journeys.items["alpha"] = {"chargingSummary": {
            "last_charge_soc": 80,
            "last_charge_odometer": 1200.0,
            "last_charge_at": reference_at,
        }}
        self.journeys.items["journey#alpha"] = {
            "driveSinceCharge": {
                "reference_at": reference_at,
                "last_journey_id": "journey-1",
                "journey_count": 1,
                "duration_minutes": 20,
                "distance_km": 18.0,
                "energy_net_kwh": 1.2,
            },
            "journey": {
                "active_id": "journey-2",
                "started_at": 1_700_000_000_000,
                "last_moving_at": 1_700_000_060_000,
                "start_odometer": 1218.0,
                "last_odometer": 1220.0,
                "estimated_drawn_kwh": 0.4,
                "estimated_regen_kwh": 0.1,
            },
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])["driveSinceCharge"]
        self.assertEqual(20.0, body["distanceKm"])
        self.assertEqual(21, body["durationMinutes"])
        self.assertAlmostEqual(1.5, body["energyNetKwh"])
        self.assertAlmostEqual(7.5, body["consumptionKwhPer100Km"])
        self.assertEqual(2, body["journeyCount"])
        self.assertTrue(body["provisional"])
        self.assertTrue(body["distanceComplete"])

    def test_current_journey_does_not_mix_legacy_energy_with_odometer_distance(self):
        reference_at = 1_699_999_000_000
        self.journeys.items["alpha"] = {"chargingSummary": {
            "last_charge_soc": 80,
            "last_charge_odometer": 1200.0,
            "last_charge_at": reference_at,
        }}
        self.journeys.items["journey#alpha"] = {
            "driveSinceCharge": {
                "reference_at": reference_at,
                "last_journey_id": "journey-1",
                "journey_count": 1,
                "duration_minutes": 20,
                "energy_net_kwh": 1.2,
            },
            "journey": {"latest_odometer": 1233.0},
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])["driveSinceCharge"]
        self.assertIsNone(body["distanceKm"])
        self.assertIsNone(body["consumptionKwhPer100Km"])
        self.assertFalse(body["distanceComplete"])

    def test_current_journey_fails_closed_when_odometer_exceeds_paired_distance(self):
        reference_at = 1_699_999_000_000
        self.journeys.items["alpha"] = {"chargingDisplay": {
            "last_reference_soc": 99,
            "last_reference_odometer": 1200.0,
            "last_charge_at": reference_at,
        }}
        self.journeys.items["journey#alpha"] = {
            "driveSinceCharge": {
                "reference_at": reference_at,
                "last_journey_id": "journey-1",
                "last_journey_at": 1_700_000_100_000,
                "journey_count": 1,
                "duration_minutes": 14,
                "distance_km": 12.0,
                "energy_net_kwh": 1.578,
            },
            "journey": {
                "latest_odometer": 1220.0,
                "latest_odometer_at": 1_700_000_200_000,
                "last_completed_journey_id": "journey-1",
            },
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])["driveSinceCharge"]
        self.assertIsNone(body["distanceKm"])
        self.assertIsNone(body["consumptionKwhPer100Km"])
        self.assertFalse(body["distanceComplete"])
        self.assertEqual(20.0, body["odometerDistanceKm"])
        self.assertEqual(8.0, body["distanceMismatchKm"])

    def test_current_journey_fails_closed_for_unresolved_offline_drive(self):
        reference_at = 1_699_999_000_000
        self.journeys.items["alpha"] = {
            "chargingDisplay": {
                "last_reference_soc": 80,
                "last_reference_odometer": 1200.0,
                "last_charge_at": reference_at,
                "offline_activity_status": "offline_drive",
                "offline_activity_at": reference_at + 600_000,
                "offline_distance_km": 6.0,
            }
        }
        self.journeys.items["journey#alpha"] = {
            "driveSinceCharge": {
                "reference_at": reference_at,
                "last_journey_id": "journey-1",
                "journey_count": 1,
                "duration_minutes": 20,
                "distance_km": 18.0,
                "energy_net_kwh": 1.2,
            },
            "journey": {"last_completed_journey_id": "journey-1"},
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])["driveSinceCharge"]
        self.assertIsNone(body["distanceKm"])
        self.assertIsNone(body["consumptionKwhPer100Km"])
        self.assertFalse(body["distanceComplete"])
        self.assertEqual("offline_drive", body["offlineActivity"])
        self.assertEqual(6.0, body["offlineDistanceKm"])

    def test_current_journey_accepts_reference_finalized_during_first_drive(self):
        reference_at = 1_700_000_075_000
        self.journeys.items["alpha"] = {"chargingDisplay": {
            "last_reference_soc": 80,
            "last_reference_odometer": 1200.0,
            "last_charge_at": reference_at,
            "last_finalized_at": reference_at,
        }}
        self.journeys.items["journey#alpha"] = {"journey": {
            "active_id": "journey-first",
            "started_at": 1_700_000_000_000,
            "last_moving_at": 1_700_000_090_000,
            "start_odometer": 1200.0,
            "last_odometer": 1201.0,
            "estimated_drawn_kwh": 0.08,
            "estimated_regen_kwh": 0.01,
        }}
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])["driveSinceCharge"]
        self.assertTrue(body["provisional"])
        self.assertEqual(1, body["journeyCount"])
        self.assertTrue(body["distanceComplete"])
        self.assertAlmostEqual(7.0, body["consumptionKwhPer100Km"])

    def test_new_charge_reference_hides_previous_aggregate(self):
        self.journeys.items["alpha"] = {"chargingSummary": {
            "last_charge_soc": 90,
            "last_charge_odometer": 1300.0,
            "last_charge_at": 1_700_000_000_000,
        }}
        self.journeys.items["journey#alpha"] = {
            "driveSinceCharge": {
                "reference_at": 1_699_000_000_000,
                "journey_count": 3,
                "duration_minutes": 60,
                "energy_net_kwh": 3.0,
            },
            "journey": {"latest_odometer": 1300.0},
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])["driveSinceCharge"]
        self.assertEqual(0.0, body["distanceKm"])
        self.assertEqual(0, body["durationMinutes"])
        self.assertIsNone(body["consumptionKwhPer100Km"])
        self.assertEqual(0, body["journeyCount"])
        self.assertTrue(body["distanceComplete"])

    def test_current_journey_exposes_open_display_charge_balance(self):
        self.journeys.items["alpha"] = {"chargingDisplay": {
            "block_open": True,
            "block_started_at": 1_700_000_000_000,
            "block_start_soc": 40,
            "block_peak_soc": 72,
            "block_gross_kwh": 3.0,
            "block_discharged_kwh": 0.1,
            "block_covered_ms": 90_000,
            "block_session_count": 2,
            "block_last_charge_at": 1_700_000_100_000,
            "block_capacity_kwh": 10.5,
            "last_soc": 70,
        }}
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual(3.0, body["lastCharge"]["energyKwh"])
        self.assertEqual(2.9, body["lastCharge"]["netKwh"])
        self.assertEqual(3.15, body["lastCharge"]["socEstimateKwh"])
        self.assertEqual(2, body["lastCharge"]["sessionCount"])
        self.assertFalse(body["lastCharge"]["finalized"])

    def test_current_journey_uses_canonical_start_and_native_points(self):
        self.journeys.items["journey#alpha"] = {"journey": {
            "active_id": "journey-17",
            "started_at": 1_700_000_040_000,
            "last_moving_at": 1_700_000_090_000,
            "stopped_at": 0,
            "start_soc": 72,
            "last_soc": 71,
            "start_altitude_m": 400,
            "last_altitude_m": 425,
            "altitude_ascent_m": 31,
            "altitude_descent_m": 6,
            "altitude_sample_count": 8,
        }}
        self.history.items.extend([
            {
                "vehicleId": "alpha", "sampleKey": "speed#1700000030",
                "signal": "speed", "sampledAt": 1_700_000_030_000,
                "receivedAt": 1_700_000_030_000, "value": 4,
            },
            {
                "vehicleId": "alpha", "sampleKey": "speed#1700000060",
                "signal": "speed", "sampledAt": 1_700_000_060_000,
                "receivedAt": 1_700_000_060_000, "value": 23,
            },
            {
                "vehicleId": "alpha", "sampleKey": "power#1700000060",
                "signal": "power", "sampledAt": 1_700_000_060_000,
                "receivedAt": 1_700_000_060_000, "value": 4200,
            },
        ])
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertTrue(body["active"])
        self.assertEqual("journey-17", body["journeyId"])
        self.assertEqual(1_700_000_040_000, body["startedAt"])
        self.assertEqual(25, body["altitudeDeltaM"])
        self.assertEqual(31, body["altitudeAscentM"])
        self.assertEqual(6, body["altitudeDescentM"])
        self.assertEqual(
            [{"ts": 1_700_000_060_000, "speed": 23, "power": 4200}],
            body["points"],
        )

    def test_current_journey_returns_last_completed_until_next_start(self):
        self.journeys.items["journey#alpha"] = {"journey": {
            "active_id": None,
            "last_completed_journey_id": "1700000040000",
            "last_completion_at": 1_700_000_095_000,
            "last_completion_reason": "eligible",
        }}
        self.history.items.extend([
            {
                "vehicleId": "alpha", "sampleKey": "speed#1700000060",
                "signal": "speed", "sampledAt": 1_700_000_060_000,
                "receivedAt": 1_700_000_060_000, "value": 23,
            },
            {
                "vehicleId": "alpha", "sampleKey": "power#1700000090",
                "signal": "power", "sampledAt": 1_700_000_090_000,
                "receivedAt": 1_700_000_090_000, "value": -1800,
            },
        ])
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertFalse(body["active"])
        self.assertTrue(body["available"])
        self.assertEqual("completed", body["status"])
        self.assertEqual(1_700_000_040_000, body["startedAt"])
        self.assertEqual(1_700_000_090_000, body["endedAt"])
        self.assertEqual(2, len(body["points"]))

    def test_current_journey_exposes_trip_reset_distance_without_finalized_journey(self):
        self.journeys.items["journey#alpha"] = {
            "journey": {"active_id": None},
            "tripReset": {
                "reference_at": 1_700_000_040_000,
                "reference_trip_km": 0.0,
                "latest_at": 1_700_000_090_000,
                "latest_trip_km": 0.5,
                "reset_count": 2,
            },
            "driveSinceTripReset": {
                "reference_at": 1_700_000_040_000,
                "distance_km": None,
                "duration_minutes": 0,
                "energy_net_kwh": 0,
                "journey_count": 0,
            },
        }
        result = self.module.handler(
            rest_event(
                "/api/vehicles/alpha/current-journey", "user-a", "alpha"
            ), None
        )
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(0.5, body["driveSinceTripReset"]["distanceKm"])
        self.assertEqual(0, body["driveSinceTripReset"]["durationMinutes"])
        self.assertEqual(0, body["driveSinceTripReset"]["journeyCount"])

    def test_speed_history_is_averaged_per_api_resolution(self):
        self.history.items.extend([
            {
                "vehicleId": "alpha", "sampleKey": "speed#1700000100",
                "signal": "speed", "sampledAt": 1_700_000_100_000,
                "receivedAt": 1_700_000_100_000, "value": 20,
            },
            {
                "vehicleId": "alpha", "sampleKey": "speed#1700000160",
                "signal": "speed", "sampledAt": 1_700_000_160_000,
                "receivedAt": 1_700_000_160_000, "value": 40,
            },
            {
                "vehicleId": "alpha", "sampleKey": "speed#1700000220",
                "signal": "speed", "sampledAt": 1_700_000_220_000,
                "receivedAt": 1_700_000_220_000, "value": 0,
            },
        ])
        points = self.module.load_history(
            "alpha", 1_700_000_000_000, 1_700_000_299_000, 300
        )
        speed_point = next(point for point in points if "speed" in point)
        self.assertEqual(20.0, speed_point["speed"])
        self.assertEqual(0, speed_point["speedMin"])
        self.assertEqual(40, speed_point["speedMax"])

    def test_power_history_is_averaged_per_api_resolution(self):
        self.history.items.extend([
            {
                "vehicleId": "alpha", "sampleKey": "power#1700000100",
                "signal": "power", "sampledAt": 1_700_000_100_000,
                "receivedAt": 1_700_000_100_000, "value": 120,
            },
            {
                "vehicleId": "alpha", "sampleKey": "power#1700000160",
                "signal": "power", "sampledAt": 1_700_000_160_000,
                "receivedAt": 1_700_000_160_000, "value": -40,
            },
        ])
        points = self.module.load_history(
            "alpha", 1_700_000_000_000, 1_700_000_299_000, 300
        )
        power_point = next(point for point in points if "power" in point)
        self.assertEqual(40.0, power_point["power"])
        self.assertEqual(-40, power_point["powerMin"])
        self.assertEqual(120, power_point["powerMax"])

    def test_bm6_supply_history_exposes_distinct_source(self):
        self.history.items.append({
            "vehicleId": "alpha", "sampleKey": "supplyVoltage#1700000000",
            "signal": "supplyVoltage", "sampledAt": 1_700_000_000_000,
            "receivedAt": 1_700_000_100_000, "value": 12.64,
            "source": "bm6-history-backfill-v1",
        })
        points = self.module.load_history(
            "alpha", 1_699_999_900_000, 1_700_000_100_000, 300
        )
        supply_point = next(point for point in points if "supplyVoltage" in point)
        self.assertEqual("bm6_ble_history", supply_point["supplySource"])

    def test_range_forecast_uses_valid_recent_trips_and_blends_small_sample(self):
        def item(signal, seconds, value):
            return {
                "vehicleId": "alpha",
                "sampleKey": f"{signal}#{seconds:010d}",
                "signal": signal,
                "sampledAt": seconds * 1000,
                "receivedAt": seconds * 1000,
                "value": value,
            }

        self.history.items.extend([
            item("soc", 1_700_000_000, 80),
            item("odometer", 1_700_000_000, 1000),
            item("soc", 1_700_000_600, 72),
            item("odometer", 1_700_000_600, 1010),
            item("soc", 1_700_004_000, 70),
            item("odometer", 1_700_004_000, 1020),
            item("soc", 1_700_004_600, 63),
            item("odometer", 1_700_004_600, 1030),
        ])
        forecast = self.module.calculate_range_forecast(
            "alpha", 1_699_999_000_000, 1_700_005_000_000
        )
        self.assertEqual(20.0, forecast["distanceKm"])
        self.assertEqual(15.0, forecast["socUsed"])
        self.assertEqual(2, forecast["tripCount"])
        self.assertEqual(0.2, forecast["confidence"])
        self.assertAlmostEqual(1.3867, forecast["effectiveKmPerSoc"], places=4)


class LiveAuthorizationTests(unittest.TestCase):
    def setUp(self):
        self.connections = ConnectionTable()
        self.access = AccessTable({("user-a", "alpha"): "ACTIVE"})
        self.management = FakeManagement()
        self.module = load_lambda(
            "LiveHandlerFunction",
            {"connections": self.connections, "access": self.access},
            {
                "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access",
                "WEBSOCKET_API_ID": "api", "WEBSOCKET_STAGE": "$default",
                "AWS_REGION": "eu-north-1",
            },
            self.management,
        )
        self.module.time = types.SimpleNamespace(time=lambda: 1000)

    def test_connect_ttl_equals_access_token_expiry(self):
        event = {"requestContext": {
            "routeKey": "$connect", "connectionId": "c1",
            "authorizer": {"sub": "user-a", "exp": "1100"},
        }}
        self.assertEqual(200, self.module.handler(event, None)["statusCode"])
        self.assertEqual(1100, self.connections.items["c1"]["expiresAt"])

    def test_subscribe_requires_active_assignment(self):
        self.connections.items["c1"] = {
            "connectionId": "c1", "userSub": "user-a", "expiresAt": 1100
        }
        denied = self.module.handler({
            "requestContext": {"routeKey": "subscribe", "connectionId": "c1"},
            "body": json.dumps({"vehicleId": "beta"}),
        }, None)
        self.assertEqual(404, denied["statusCode"])
        self.assertNotIn("vehicleId", self.connections.items["c1"])

    def test_viewer_can_subscribe_but_unknown_role_cannot(self):
        self.connections.items["viewer"] = {
            "connectionId": "viewer", "userSub": "viewer", "expiresAt": 1100
        }
        self.connections.items["unknown"] = {
            "connectionId": "unknown", "userSub": "unknown", "expiresAt": 1100
        }
        self.access.assignments[("viewer", "alpha")] = ("ACTIVE", "VIEWER")
        self.access.assignments[("unknown", "alpha")] = ("ACTIVE", "SUPPORT")
        allowed = self.module.handler({
            "requestContext": {"routeKey": "subscribe", "connectionId": "viewer"},
            "body": json.dumps({"vehicleId": "alpha"}),
        }, None)
        denied = self.module.handler({
            "requestContext": {"routeKey": "subscribe", "connectionId": "unknown"},
            "body": json.dumps({"vehicleId": "alpha"}),
        }, None)
        self.assertEqual(200, allowed["statusCode"])
        self.assertEqual(404, denied["statusCode"])

    def test_ping_does_not_extend_expiry(self):
        self.connections.items["c1"] = {
            "connectionId": "c1", "userSub": "user-a", "expiresAt": 1100
        }
        result = self.module.handler({
            "requestContext": {"routeKey": "ping", "connectionId": "c1"},
            "body": "{}",
        }, None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual([], self.connections.updates)
        self.assertEqual(1100, self.connections.items["c1"]["expiresAt"])

    def test_ping_disconnects_revoked_subscription(self):
        self.connections.items["c1"] = {
            "connectionId": "c1", "userSub": "user-a",
            "vehicleId": "beta", "expiresAt": 1100
        }
        result = self.module.handler({
            "requestContext": {"routeKey": "ping", "connectionId": "c1"},
            "body": "{}",
        }, None)
        self.assertEqual(401, result["statusCode"])
        self.assertNotIn("c1", self.connections.items)
        self.assertEqual(["c1"], self.management.deletes)


class IngestAuthorizationTests(unittest.TestCase):
    @staticmethod
    def envelope_event(envelope, vehicle_id="alpha", received_at=1_800_000_000_000):
        return {
            "mqttTopic": f"mot/{vehicle_id}/telemetry/state/v1",
            "receivedAt": received_at,
            "payloadBase64": base64.b64encode(
                json.dumps(envelope).encode("utf-8")
            ).decode("ascii"),
        }

    def load_ingest(self, state, history=None, connections=None, management=None, scope="alpha"):
        return load_lambda(
            "StateIngestFunction",
            {
                "state": state,
                "connections": connections or ConnectionTable(),
                "access": AccessTable({("user-a", "alpha"): "ACTIVE"}),
                "history": history or VehicleHistoryTable(),
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "true",
                "HISTORY_VEHICLE_ALLOWLIST": scope,
                "HISTORY_CORE_INTERVAL_SECONDS": "300",
                "HISTORY_MOTION_INTERVAL_SECONDS": "60",
            },
            management,
        )

    def test_history_default_covers_new_vehicle_and_empty_scope_blocks_it(self):
        for scope, allowed in (("*", True), ("alpha", False), ("", False)):
            module = self.load_ingest(MutableVehicleStateTable(), scope=scope)
            self.assertEqual(allowed, module.is_history_candidate("new-vehicle", "display/soc"))

    def test_state_envelope_normalizes_to_existing_scalar_contract(self):
        state = MutableVehicleStateTable()
        history = VehicleHistoryTable()
        connections = ConnectionTable([
            {"connectionId": "active", "userSub": "user-a", "expiresAt": 2_000_000_000},
        ])
        management = FakeManagement()
        module = self.load_ingest(state, history, connections, management)
        module.time = types.SimpleNamespace(time=lambda: 1_800_000_000)
        envelope = {
            "version": 1, "vehicleId": "alpha", "deviceId": "mot-c6-01",
            "sequence": 7, "sampledAt": 1_800_000_000_000,
            "values": {
                "display/soc": 72.5,
                "charging/plugged": False,
                "bms/pack_voltage": 51.234,
                "system/supply_temperature_valid": False,
                "system/supply_temperature_stale": False,
                "system/supply_temperature_c": 21.4,
                "system/supply_temperature_source": "bm6_ble",
                "system/supply_temperature_source_age_s": 3,
                "vehicle/vcu_software_version": "7.23.1885",
                "vehicle/ipc_software_version": "1.3.0",
                "vehicle/bdu_software_version": "1.1.0",
            },
        }
        result = module.handler(self.envelope_event(envelope), None)
        self.assertEqual("telemetry-state-v1", result["format"])
        self.assertEqual(11, result["signals"])
        self.assertEqual(11, result["stored"])
        self.assertEqual(72.5, float(state.items[("alpha", "display/soc")]["value"]))
        self.assertIs(False, state.items[("alpha", "charging/plugged")]["value"])
        self.assertIs(
            False,
            state.items[("alpha", "system/supply_temperature_valid")]["value"],
        )
        self.assertEqual(
            21.4,
            float(state.items[("alpha", "system/supply_temperature_c")]["value"]),
        )
        self.assertEqual(
            "1.3.0",
            state.items[("alpha", "vehicle/ipc_software_version")]["value"],
        )
        self.assertEqual(11, len(management.posts))
        live = json.loads(management.posts[0]["Data"])
        self.assertEqual("telemetry", live["type"])
        self.assertIn("topicSuffix", live)

    def test_state_envelope_rejects_identity_and_type_before_writes(self):
        state = MutableVehicleStateTable()
        module = self.load_ingest(state)
        base = {
            "version": 1, "vehicleId": "other", "deviceId": "mot-c6-01",
            "sequence": 1, "sampledAt": 1_800_000_000_000,
            "values": {"display/soc": 72},
        }
        result = module.handler(self.envelope_event(base), None)
        self.assertFalse(result["accepted"])
        self.assertEqual({}, state.items)
        base["vehicleId"] = "alpha"
        base["values"] = {"display/soc": True}
        result = module.handler(self.envelope_event(base), None)
        self.assertFalse(result["accepted"])
        self.assertEqual({}, state.items)

    def test_backfill_topics_never_reach_live_state_or_websocket(self):
        state = VehicleStateTable()
        connections = ConnectionTable([
            {"connectionId": "active", "userSub": "user-a", "expiresAt": 1100},
        ])
        management = FakeManagement()
        module = load_lambda(
            "StateIngestFunction",
            {
                "state": state, "connections": connections,
                "access": AccessTable({("user-a", "alpha"): "ACTIVE"}),
                "history": VehicleHistoryTable(),
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "true",
                "HISTORY_VEHICLE_ALLOWLIST": "alpha",
            },
            management,
        )
        for suffix in (
            "history/backfill/v1", "history/backfill/ack/v1",
            "journey/backfill/v1", "journey/backfill/ack/v1",
        ):
            result = module.handler({"mqttTopic": f"mot/alpha/{suffix}"}, None)
            self.assertEqual(
                {"accepted": False, "reason": "backfill_isolated"}, result
            )
        self.assertEqual([], management.posts)

    def test_fanout_drops_expired_and_revoked_connections(self):
        connections = ConnectionTable([
            {"connectionId": "active", "userSub": "user-a", "expiresAt": 1100},
            {"connectionId": "expired", "userSub": "user-a", "expiresAt": 999},
            {"connectionId": "revoked", "userSub": "user-b", "expiresAt": 1100},
        ])
        access = AccessTable({
            ("user-a", "alpha"): "ACTIVE",
            ("user-b", "alpha"): "REVOKED",
        })
        management = FakeManagement()
        module = load_lambda(
            "StateIngestFunction",
            {
                "state": VehicleStateTable(), "connections": connections,
                "access": access, "history": VehicleHistoryTable(),
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "false",
            },
            management,
        )
        module.time = types.SimpleNamespace(time=lambda: 1000)
        result = module.broadcast_live_update(
            "alpha", "mot/alpha/status/online", "status/online", True, "boolean", 1
        )
        self.assertEqual({"sent": 1, "removed": 2}, result)
        self.assertEqual(["active"], [post["ConnectionId"] for post in management.posts])
        self.assertEqual(["expired", "revoked"], management.deletes)

    def test_history_bucket_is_bounded_and_deduplicated(self):
        history = VehicleHistoryTable()
        module = load_lambda(
            "StateIngestFunction",
            {
                "state": VehicleStateTable(), "connections": ConnectionTable(),
                "access": AccessTable({}), "history": history,
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "true",
                "HISTORY_RETENTION_DAYS": "31",
                "HISTORY_MOTION_ENABLED": "false",
                "HISTORY_VEHICLE_ALLOWLIST": "alpha",
                "HISTORY_CORE_INTERVAL_SECONDS": "300",
                "HISTORY_MOTION_INTERVAL_SECONDS": "900",
            },
        )
        self.assertTrue(module.store_history(
            "alpha", "display/soc", 55, "number", 1_700_000_001_000
        ))
        self.assertFalse(module.store_history(
            "alpha", "display/soc", 56, "number", 1_700_000_002_000
        ))
        self.assertEqual(1, len(history.items))
        self.assertEqual("soc", history.items[0]["signal"])
        self.assertLessEqual(
            history.items[0]["expiresAt"] - history.items[0]["sampledAt"] // 1000,
            31 * 86400,
        )
        self.assertFalse(module.store_history(
            "alpha", "display/speed_kmh", 42, "number", 1_700_000_001_000
        ))
        self.assertFalse(module.is_history_candidate("beta", "display/soc"))
        self.assertTrue(module.is_history_candidate("alpha", "display/soc"))
        self.assertEqual(300, module.HISTORY_SIGNALS["display/soc"][1])
        self.assertEqual(("socInternal", 300), module.HISTORY_SIGNALS["bms/soc_internal"])
        self.assertTrue(module.store_history(
            "alpha", "bms/soc_internal", 48, "number", 1_700_000_301_000
        ))
        self.assertEqual(300, module.HISTORY_SIGNALS["charging/plugged"][1])
        self.assertEqual(900, module.HISTORY_SIGNALS["display/speed_kmh"][1])
        self.assertEqual(900, module.HISTORY_SIGNALS["charging/power_signed"][1])
        self.assertEqual(300, module.HISTORY_SIGNALS["display/odometer_km"][1])
        self.assertTrue(module.store_history(
            "alpha", "display/odometer_km", 1234, "number",
            1_700_000_301_000, 1_700_000_001_000, 1233
        ))
        self.assertFalse(module.store_history(
            "alpha", "display/odometer_km", 1234, "number",
            1_700_000_601_000, 1_700_000_301_000, 1234
        ))
        self.assertTrue(module.store_history(
            "alpha", "charging/plugged", True, "boolean", 1_700_000_301_000
        ))

    def test_debug_capture_is_vehicle_scoped_expiring_and_non_location(self):
        debug = VehicleHistoryTable()
        module = load_lambda(
            "StateIngestFunction",
            {
                "state": VehicleStateTable(), "connections": ConnectionTable(),
                "access": AccessTable({}), "history": VehicleHistoryTable(),
                "debug": debug,
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "false",
                "DEBUG_TABLE_NAME": "debug", "DEBUG_ENABLED": "true",
                "DEBUG_VEHICLE_ALLOWLIST": "alpha",
                "DEBUG_CAPTURE_UNTIL_EPOCH_SECONDS": "1700000100",
                "DEBUG_VEHICLE_EXPIRY_OVERRIDES": "alpha=1700000050",
                "DEBUG_RETENTION_DAYS": "7",
            },
        )
        module.time = types.SimpleNamespace(time=lambda: 1_700_000_000)
        received_at = 1_700_000_001_123
        self.assertTrue(module.store_debug(
            "alpha", "bms/pack_voltage", 52, "number", received_at
        ))
        self.assertTrue(module.store_debug(
            "alpha", "bms/future_confirmed_pid", 123, "number", received_at + 1
        ))
        self.assertFalse(module.is_debug_candidate(
            "alpha", "bms/soc_internal", 48, 1_700_000_051_000
        ))
        self.assertFalse(module.store_debug(
            "beta", "bms/pack_current", -20, "number", received_at + 2
        ))
        self.assertFalse(module.store_debug(
            "alpha", "location/latitude", 47, "number", received_at + 3
        ))
        self.assertFalse(module.store_debug(
            "alpha", "bms/json", {"raw": 1}, "json_object", received_at + 4
        ))
        self.assertEqual(2, len(debug.items))
        self.assertEqual(
            f"{received_at:013d}#bms/pack_voltage", debug.items[0]["sampleKey"]
        )
        self.assertEqual(
            7 * 86400,
            debug.items[0]["expiresAt"] - debug.items[0]["receivedAt"] // 1000,
        )
        module.time = types.SimpleNamespace(time=lambda: 1_700_000_101)
        self.assertFalse(module.store_debug(
            "alpha", "bms/pack_voltage", 53, "number", received_at + 5
        ))

    def test_speed_history_samples_driving_minutes_and_one_stop(self):
        history = VehicleHistoryTable()
        module = load_lambda(
            "StateIngestFunction",
            {
                "state": VehicleStateTable(), "connections": ConnectionTable(),
                "access": AccessTable({}), "history": history,
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "true",
                "HISTORY_RETENTION_DAYS": "31",
                "HISTORY_MOTION_ENABLED": "true",
                "HISTORY_VEHICLE_ALLOWLIST": "alpha",
                "HISTORY_CORE_INTERVAL_SECONDS": "300",
                "HISTORY_MOTION_INTERVAL_SECONDS": "60",
            },
        )
        self.assertTrue(module.store_history(
            "alpha", "display/speed_kmh", 30, "number", 1_700_000_001_000,
            1_699_999_930_000, 20
        ))
        self.assertFalse(module.store_history(
            "alpha", "display/speed_kmh", 35, "number", 1_700_000_020_000,
            1_700_000_001_000, 30
        ))
        self.assertTrue(module.store_history(
            "alpha", "display/speed_kmh", 0, "number", 1_700_000_025_000,
            1_700_000_020_000, 35
        ))
        self.assertFalse(module.store_history(
            "alpha", "display/speed_kmh", 0, "number", 1_700_000_040_000,
            1_700_000_025_000, 0
        ))
        self.assertEqual([30, 0], [item["value"] for item in history.items])

    def test_power_history_samples_active_minutes_and_one_zero(self):
        history = VehicleHistoryTable()
        module = load_lambda(
            "StateIngestFunction",
            {
                "state": VehicleStateTable(), "connections": ConnectionTable(),
                "access": AccessTable({}), "history": history,
            },
            {
                "TABLE_NAME": "state", "CONNECTION_TABLE_NAME": "connections",
                "ACCESS_TABLE_NAME": "access", "WEBSOCKET_API_ID": "api",
                "WEBSOCKET_STAGE": "$default", "AWS_REGION": "eu-north-1",
                "HISTORY_TABLE_NAME": "history", "HISTORY_ENABLED": "true",
                "HISTORY_RETENTION_DAYS": "31",
                "HISTORY_MOTION_ENABLED": "true",
                "HISTORY_VEHICLE_ALLOWLIST": "alpha",
                "HISTORY_CORE_INTERVAL_SECONDS": "300",
                "HISTORY_MOTION_INTERVAL_SECONDS": "60",
            },
        )
        self.assertTrue(module.store_history(
            "alpha", "charging/power_signed", -80, "number",
            1_700_000_001_000, 1_699_999_930_000, -20
        ))
        self.assertFalse(module.store_history(
            "alpha", "charging/power_signed", -90, "number",
            1_700_000_020_000, 1_700_000_001_000, -80
        ))
        self.assertTrue(module.store_history(
            "alpha", "charging/power_signed", 0, "number",
            1_700_000_025_000, 1_700_000_020_000, -90
        ))
        self.assertFalse(module.store_history(
            "alpha", "charging/power_signed", 0, "number",
            1_700_000_040_000, 1_700_000_025_000, 0
        ))
        self.assertEqual([-80, 0], [item["value"] for item in history.items])


class OfflineHistoryBackfillTests(unittest.TestCase):
    def load(self, history, scope="cache-b025-n16-01"):
        return load_lambda(
            "OfflineHistoryBackfillFunction",
            {"history": history},
            {
                "HISTORY_TABLE_NAME": "history",
                "VEHICLE_ALLOWLIST": scope,
                "RETENTION_DAYS": "31",
                "MAX_BATCH_SAMPLES": "60",
                "MAX_SAMPLE_AGE_SECONDS": "2678400",
            },
        )

    def test_default_scope_accepts_new_vehicle_but_not_invalid_topic(self):
        module = self.load(VehicleHistoryTable(), scope="*")
        self.assertEqual("new-vehicle", module.parse_topic("mot/new-vehicle/history/backfill/v1"))
        with self.assertRaises(module.Rejected):
            module.parse_topic("mot/+/history/backfill/v1")

    @staticmethod
    def event(envelope, topic="mot/cache-b025-n16-01/history/backfill/v1"):
        return {
            "mqttTopic": topic,
            "receivedAt": 1_800_000_000_000,
            "payloadBase64": base64.b64encode(
                json.dumps(envelope).encode("utf-8")
            ).decode("ascii"),
        }

    def test_accepts_allowlisted_soc_speed_supply_voltage_and_deduplicates(self):
        history = VehicleHistoryTable()
        module = self.load(history)
        envelope = {
            "version": 1,
            "vehicleId": "cache-b025-n16-01",
            "batchId": "boot-0001",
            "samples": [
                {"signal": "soc", "sampledAt": 1_799_999_700_000, "value": 72},
                {"signal": "speed", "sampledAt": 1_799_999_760_000, "value": 34.5},
                {"signal": "supplyVoltage", "sampledAt": 1_799_999_880_000, "value": 12.42},
            ],
        }
        first = module.handler(self.event(envelope), None)
        second = module.handler(self.event(envelope), None)
        self.assertEqual((3, 0), (first["stored"], first["duplicates"]))
        self.assertEqual((0, 3), (second["stored"], second["duplicates"]))
        self.assertEqual(3, len(history.items))
        supply = next(item for item in history.items if item["signal"] == "supplyVoltage")
        self.assertEqual("bm2-history-backfill-v1", supply["source"])

    def test_rejects_implausible_supply_voltage(self):
        history = VehicleHistoryTable()
        module = self.load(history)
        envelope = {
            "version": 1,
            "vehicleId": "cache-b025-n16-01",
            "batchId": "boot-bad-voltage",
            "samples": [
                {"signal": "supplyVoltage", "sampledAt": 1_799_999_880_000, "value": 24.0},
            ],
        }
        result = module.handler(self.event(envelope), None)
        self.assertFalse(result["accepted"])
        self.assertEqual([], history.items)

    def test_accepts_bm6_supply_voltage_with_30_minute_bucket(self):
        history = VehicleHistoryTable()
        module = self.load(history)
        envelope = {
            "version": 1,
            "vehicleId": "cache-b025-n16-01",
            "batchId": "bm6-history-0001",
            "samples": [{
                "signal": "supplyVoltage",
                "sampledAt": 1_799_999_999_000,
                "value": 12.64,
                "source": "bm6-history-backfill-v1",
            }],
        }
        result = module.handler(self.event(envelope), None)
        self.assertTrue(result["accepted"])
        self.assertEqual("bm6-history-backfill-v1", history.items[0]["source"])
        self.assertEqual("supplyVoltage#1799998200", history.items[0]["sampleKey"])

    def test_rejects_unknown_supply_history_source(self):
        history = VehicleHistoryTable()
        module = self.load(history)
        envelope = {
            "version": 1,
            "vehicleId": "cache-b025-n16-01",
            "batchId": "unknown-source",
            "samples": [{
                "signal": "supplyVoltage",
                "sampledAt": 1_799_999_880_000,
                "value": 12.64,
                "source": "untrusted",
            }],
        }
        result = module.handler(self.event(envelope), None)
        self.assertFalse(result["accepted"])
        self.assertEqual("invalid_sample_source", result["reason"])
        self.assertEqual([], history.items)

    def test_rejects_wrong_vehicle_without_writing(self):
        history = VehicleHistoryTable()
        module = self.load(history)
        envelope = {
            "version": 1, "vehicleId": "other", "batchId": "boot-0001",
            "samples": [{"signal": "soc", "sampledAt": 1_799_999_700_000, "value": 72}],
        }
        result = module.handler(
            self.event(envelope, "mot/other/history/backfill/v1"), None
        )
        self.assertFalse(result["accepted"])
        self.assertEqual([], history.items)


class TemplateStructureTests(unittest.TestCase):
    def test_inline_python_compiles(self):
        for resource in (
            "StateIngestFunction", "VehicleApiFunction",
            "LiveAuthorizerFunction", "LiveHandlerFunction",
            "OfflineHistoryBackfillFunction",
        ):
            compile(inline_code(resource), resource, "exec")

    def test_history_guardrails_are_fail_closed(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        self.assertIn("EnableTelemetryHistory:", template)
        self.assertIn("EnableHistoryMotionSignals:", template)
        self.assertIn("HistoryVehicleAllowlist:", template)
        self.assertIn("HistoryCoreIntervalSeconds:", template)
        self.assertIn("HistoryMotionIntervalSeconds:", template)
        self.assertIn("EnableOfflineHistoryBackfill:", template)
        self.assertIn("OfflineHistoryBackfillVehicleAllowlist:", template)
        self.assertIn("OfflineHistoryBackfillIsEnabled:", template)
        self.assertIn("FROM 'mot/+/history/backfill/v1'", template)
        self.assertIn('"history/backfill/ack/v1"', template)
        self.assertIn('Default: ""', template)
        self.assertIn("MaxValue: 31", template)
        self.assertIn("VehicleHistoryDailyWriteAlarm:", template)
        self.assertIn('RouteKey: "GET /api/vehicles/{vehicleId}/history"', template)
        self.assertIn('RouteKey: "GET /api/vehicles/{vehicleId}/range-forecast"', template)

    def test_debug_guardrails_are_fail_closed_and_separate(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        self.assertIn("EnableTelemetryDebug:", template)
        self.assertIn("TelemetryDebugVehicleAllowlist:", template)
        self.assertIn("TelemetryDebugCaptureUntilEpochSeconds:", template)
        self.assertIn("TelemetryDebugVehicleExpiryOverrides:", template)
        self.assertIn("DEBUG_VEHICLE_EXPIRY_OVERRIDES", template)
        self.assertIn("TelemetryDebugRetentionDays:", template)
        self.assertIn("VehicleDebugHistoryTable:", template)
        self.assertIn("VehicleDebugHistoryDailyWriteAlarm:", template)
        self.assertIn('Default: "false"', template)
        self.assertIn('Default: ""', template)
        self.assertIn("Default: 0", template)
        self.assertIn('not topic_suffix.startswith(("display/", "charging/", "bms/"))', template)
        self.assertNotIn('topic_suffix.startswith(("location/"', template)

    def test_vehicle_api_has_capacity_for_thirty_day_history(self):
        template = TEMPLATE.read_text(encoding="utf-8")
        vehicle_api = template.split("  VehicleApiFunction:", 1)[1].split("  VehicleApiLogGroup:", 1)[0]
        self.assertIn("      Timeout: 25", vehicle_api)
        self.assertIn("      MemorySize: 256", vehicle_api)


if __name__ == "__main__":
    unittest.main()
