import importlib.util
import json
import os
from decimal import Decimal
from pathlib import Path
import sys
import types
import unittest
from unittest.mock import patch


os.environ.update({
    "VEHICLE_ID": "ml-pilot-027",
    "CHECKPOINT_TABLE_NAME": "checkpoint",
    "ACCESS_TABLE_NAME": "access",
    "MANUAL_SOC_ENABLED": "true",
    "MANUAL_SOC_PROMPT_SECONDS": "43200",
    "MANUAL_SOC_MAX_AGE_SECONDS": "86400",
})


class Table:
    def __init__(self):
        self.items = {}

    def get_item(self, Key, **kwargs):
        del kwargs
        item = self.items.get(tuple(Key.values()))
        return {"Item": dict(item)} if item else {}

    def update_item(self, Key, UpdateExpression, ExpressionAttributeValues):
        del UpdateExpression
        item = self.items.setdefault(tuple(Key.values()), dict(Key))
        item.update({
            "manualSoc": ExpressionAttributeValues[":s"],
            "manualSocEnteredAt": ExpressionAttributeValues[":t"],
            "manualSocEnteredBy": ExpressionAttributeValues[":u"],
        })


checkpoint = Table()
access = Table()
boto3 = types.ModuleType("boto3")
boto3.resource = lambda service: types.SimpleNamespace(
    Table=lambda name: checkpoint if name == "checkpoint" else access
)
sys.modules["boto3"] = boto3

path = Path(__file__).parents[1] / "manual_soc_api.py"
spec = importlib.util.spec_from_file_location("manual_soc_api", path)
api = importlib.util.module_from_spec(spec)
spec.loader.exec_module(api)


def event(method="GET", soc=None, sub="owner", vehicle_id="ml-pilot-027"):
    value = {
        "pathParameters": {"vehicleId": vehicle_id},
        "requestContext": {
            "authorizer": {"jwt": {"claims": {"sub": sub}}},
            "http": {"method": method},
        },
    }
    if soc is not None:
        value["body"] = json.dumps({"soc": soc})
    return value


class ManualSocApiTests(unittest.TestCase):
    def setUp(self):
        checkpoint.items.clear()
        access.items.clear()
        access.items[("owner", "ml-pilot-027")] = {
            "status": "ACTIVE", "role": "OWNER"
        }
        api.ENABLED = True

    def body(self, result):
        return json.loads(result["body"])

    def test_owner_can_store_and_read_soc(self):
        with patch.object(api.time, "time", return_value=1_800_000_000):
            saved = api.handler(event("PUT", 63.47), None)
            loaded = api.handler(event(), None)
        self.assertEqual(200, saved["statusCode"])
        self.assertEqual(63.5, self.body(saved)["soc"])
        self.assertFalse(self.body(loaded)["promptDue"])
        self.assertEqual(
            Decimal("63.5"), checkpoint.items[("ml-pilot-027",)]["manualSoc"]
        )

    def test_non_owner_and_other_vehicle_are_hidden(self):
        access.items[("viewer", "ml-pilot-027")] = {
            "status": "ACTIVE", "role": "VIEWER"
        }
        self.assertEqual(404, api.handler(event(sub="viewer"), None)["statusCode"])
        self.assertEqual(
            404, api.handler(event(vehicle_id="another"), None)["statusCode"]
        )

    def test_disabled_or_invalid_updates_are_rejected(self):
        api.ENABLED = False
        self.assertEqual(403, api.handler(event("PUT", 50), None)["statusCode"])
        api.ENABLED = True
        for value in (-0.1, 100.1, "not-a-number", True):
            self.assertEqual(
                400, api.handler(event("PUT", value), None)["statusCode"]
            )

    def test_prompt_becomes_due_and_value_expires_at_configured_times(self):
        checkpoint.items[("ml-pilot-027",)] = {
            "manualSoc": Decimal("61.0"),
            "manualSocEnteredAt": 1_800_000_000_000,
        }
        status = api.public_status(1_800_000_000_000 + 43_200_000)
        self.assertTrue(status["promptDue"])
        self.assertEqual(1_800_086_400_000, status["validUntil"])


if __name__ == "__main__":
    unittest.main()
