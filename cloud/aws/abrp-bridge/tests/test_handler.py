import importlib.util
import os
from decimal import Decimal
from pathlib import Path
import sys
import types
import unittest
from unittest.mock import patch


os.environ.update({
    "VEHICLE_ID": "ml-pilot-027",
    "STATE_TABLE_NAME": "state",
    "CHECKPOINT_TABLE_NAME": "checkpoint",
    "ABRP_SECRET_ARN": "arn:aws:secretsmanager:eu-north-1:123456789012:secret:test",
    "MAX_SOC_AGE_SECONDS": "300",
})


class Table:
    def __init__(self):
        self.items = {}

    def get_item(self, Key, **kwargs):
        del kwargs
        key = tuple(Key.values())
        return {"Item": self.items[key]} if key in self.items else {}

    def put_item(self, Item):
        self.items[(Item["vehicleId"],)] = dict(Item)

    def update_item(self, Key, UpdateExpression, ExpressionAttributeValues,
                    ExpressionAttributeNames=None):
        del UpdateExpression
        item = self.items.setdefault(tuple(Key.values()), dict(Key))
        names = ExpressionAttributeNames or {}
        fields = {
            ":r": "lastSourceReceivedAt", ":n": "lastSuccessAt",
            ":s": "lastSoc", ":src": names.get("#source", "source"),
            ":h": "httpStatus",
        }
        for placeholder, value in ExpressionAttributeValues.items():
            item[fields[placeholder]] = value


class Secrets:
    def get_secret_value(self, SecretId):
        del SecretId
        return {"SecretString": '{"apiKey":"api","tlmToken":"token"}'}


state = Table()
checkpoint = Table()
boto3 = types.ModuleType("boto3")
boto3.resource = lambda service: types.SimpleNamespace(
    Table=lambda name: state if name == "state" else checkpoint
)
boto3.client = lambda service: Secrets()
sys.modules.setdefault("boto3", boto3)

path = Path(__file__).parents[1] / "handler.py"
spec = importlib.util.spec_from_file_location("abrp_bridge_handler", path)
handler = importlib.util.module_from_spec(spec)
spec.loader.exec_module(handler)


class AbrpBridgeTests(unittest.TestCase):
    def setUp(self):
        state.items.clear()
        checkpoint.items.clear()
        handler.MANUAL_SOC_ENABLED = False

    def set_charging(self, *, charging=False, plugged=False, received_at=2000):
        state.items[("ml-pilot-027", "charging/is_charging")] = {
            "value": charging, "receivedAt": Decimal(str(received_at))
        }
        state.items[("ml-pilot-027", "charging/plugged")] = {
            "value": plugged, "receivedAt": Decimal(str(received_at))
        }

    def set_power(self, value=-2200, received_at=2000,
                  suffix="bms/vehicle_power_w"):
        state.items[("ml-pilot-027", suffix)] = {
            "value": Decimal(str(value)), "receivedAt": Decimal(str(received_at))
        }

    def test_selects_newest_valid_canonical_soc(self):
        state.items[("ml-pilot-027", "display/soc")] = {
            "value": Decimal("70"), "receivedAt": Decimal("1000")
        }
        state.items[("ml-pilot-027", "bms/soc_display")] = {
            "value": Decimal("71"), "receivedAt": Decimal("2000")
        }
        self.assertEqual((71.0, 2000, "bms/soc_display"), handler._read_soc())

    def test_v2_request_contains_only_soc_and_secret_headers(self):
        captured = {}

        class Response:
            status = 200
            def __enter__(self): return self
            def __exit__(self, *args): return False
            def read(self, limit): return b"{}"

        def open_request(outgoing, timeout):
            captured["headers"] = dict(outgoing.header_items())
            captured["body"] = outgoing.data.decode()
            captured["timeout"] = timeout
            return Response()

        with patch.object(handler.request, "urlopen", open_request):
            self.assertEqual(200, handler._send(
                "api", "token", 75.0, 1_800_000_000_000,
                "PLUGGED_IN", 1_800_000_001_000,
                -2200, 1_800_000_001_000,
            ))
        self.assertIn('"soc":{"time":', captured["body"])
        self.assertIn('"frac":0.75', captured["body"])
        self.assertIn('"chargingState":{"time":', captured["body"])
        self.assertIn('"state":"PLUGGED_IN"', captured["body"])
        self.assertIn('"power":{"time":', captured["body"])
        self.assertIn('"w":-2200', captured["body"])
        self.assertNotIn("speed", captured["body"])
        self.assertEqual("api", captured["headers"]["X-api-key"])
        self.assertEqual("token", captured["headers"]["X-tlm-token"])

    def test_stale_or_unchanged_soc_is_not_sent(self):
        now_ms = int(handler.datetime.now(handler.timezone.utc).timestamp() * 1000)
        self.set_charging(received_at=now_ms)
        self.set_power(received_at=now_ms)
        state.items[("ml-pilot-027", "display/soc")] = {
            "value": 55, "receivedAt": now_ms - 301_000
        }
        self.assertEqual("stale_soc", handler.handler({}, None)["reason"])

        state.items[("ml-pilot-027", "display/soc")]["receivedAt"] = now_ms
        checkpoint.items[("ml-pilot-027",)] = {"lastSourceReceivedAt": now_ms}
        self.assertEqual("unchanged", handler.handler({}, None)["reason"])

    def test_maps_charging_and_plugged_states(self):
        self.set_charging(charging=True, plugged=True)
        self.assertEqual(("CHARGING_UNKNOWN", 2000), handler._charging_state())
        self.set_charging(charging=False, plugged=True)
        self.assertEqual(("PLUGGED_IN", 2000), handler._charging_state())
        self.set_charging(charging=False, plugged=False)
        self.assertEqual(("NOT_CHARGING", 2000), handler._charging_state())

    def test_rejects_incomplete_charging_state(self):
        self.set_charging(charging=True, plugged=True)
        del state.items[("ml-pilot-027", "charging/plugged")]
        with self.assertRaises(handler.BridgeError):
            handler._charging_state()

    def test_power_prefers_fresh_watts_and_scales_compatibility_value(self):
        self.set_power(value=-2100, received_at=2000)
        self.set_power(
            value=-22, received_at=1000, suffix="charging/power_signed"
        )
        self.assertEqual(
            (-2100.0, 2000, "bms/vehicle_power_w"), handler._read_power_w()
        )
        state.items.pop(("ml-pilot-027", "bms/vehicle_power_w"))
        self.assertEqual(
            (-2200.0, 1000, "charging/power_signed"), handler._read_power_w()
        )

    def test_manual_mode_sends_only_fresh_soc(self):
        now_ms = int(handler.datetime.now(handler.timezone.utc).timestamp() * 1000)
        checkpoint.items[("ml-pilot-027",)] = {
            "vehicleId": "ml-pilot-027",
            "manualSoc": Decimal("64.5"),
            "manualSocEnteredAt": now_ms,
        }
        handler.MANUAL_SOC_ENABLED = True
        with patch.object(handler, "_credentials", return_value=("api", "token")), \
                patch.object(handler, "_send", return_value=200) as send:
            result = handler.handler({}, None)
        self.assertEqual("sent", result["status"])
        send.assert_called_once_with("api", "token", 64.5, now_ms)
        saved = checkpoint.items[("ml-pilot-027",)]
        self.assertEqual("manual/portal", saved["source"])
        self.assertEqual(now_ms, saved["lastSourceReceivedAt"])

    def test_manual_mode_rejects_missing_stale_and_unchanged_values(self):
        now_ms = int(handler.datetime.now(handler.timezone.utc).timestamp() * 1000)
        handler.MANUAL_SOC_ENABLED = True
        self.assertEqual("manual_soc_missing", handler.handler({}, None)["reason"])

        checkpoint.items[("ml-pilot-027",)] = {
            "manualSoc": Decimal("64.5"),
            "manualSocEnteredAt": now_ms - 86_401_000,
        }
        self.assertEqual("stale_manual_soc", handler.handler({}, None)["reason"])

        checkpoint.items[("ml-pilot-027",)] = {
            "manualSoc": Decimal("64.5"),
            "manualSocEnteredAt": now_ms,
            "lastSourceReceivedAt": now_ms,
        }
        self.assertEqual("unchanged", handler.handler({}, None)["reason"])


if __name__ == "__main__":
    unittest.main()
