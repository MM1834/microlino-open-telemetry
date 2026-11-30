import json
from pathlib import Path
import tempfile
import unittest

from tools.mqtt.aws_snapshot_bridge import (
    BridgeError,
    CognitoIdpRefreshTokens,
    CognitoRefreshTokens,
    HttpError,
    SnapshotRelay,
    VehicleApi,
    make_envelope,
)
from tools.mqtt.envelope_bridge import StateStore, decode_envelope


class Published:
    rc = 0

    def wait_for_publish(self, timeout):
        self.timeout = timeout

    def is_published(self):
        return True


class Mqtt:
    def __init__(self):
        self.messages = []

    def publish(self, topic, payload, qos, retain):
        self.messages.append((topic, payload, qos, retain))
        return Published()


class Api:
    def __init__(self, snapshot):
        self.value = snapshot

    def authorized_vehicle_ids(self):
        return ["other", "pioneer"]

    def snapshot(self, vehicle_id):
        value = dict(self.value)
        value["vehicleId"] = vehicle_id
        return value


class NoVehiclesApi:
    def authorized_vehicle_ids(self):
        return []


def snapshot(updated_at=1_790_426_940_000):
    return {
        "vehicleId": "pioneer",
        "updatedAt": updated_at,
        "values": {
            "display/soc": 21,
            "charging/plugged": False,
            "system/device_id": "MOT-80A2DA",
            "location/latitude": 47.1,
            "status/online": True,
            "unsupported": {"nested": True},
        },
    }


class AwsSnapshotBridgeTests(unittest.TestCase):
    def test_refreshes_and_caches_access_token_without_logging_credentials(self):
        calls = []

        def http(url, **kwargs):
            calls.append((url, kwargs))
            return {"access_token": "access", "expires_in": 3600}

        tokens = CognitoRefreshTokens(
            "https://auth.example/token", "client", "refresh", http=http, clock=lambda: 100
        )
        self.assertEqual("access", tokens.get())
        self.assertEqual("access", tokens.get())
        self.assertEqual(1, len(calls))
        self.assertEqual("refresh", calls[0][1]["body"]["refresh_token"])

    def test_api_retries_once_with_fresh_token_after_401(self):
        class Tokens:
            def __init__(self):
                self.calls = []

            def get(self, force=False):
                self.calls.append(force)
                return "new" if force else "old"

        tokens = Tokens()
        attempts = []

        def http(url, **kwargs):
            attempts.append(kwargs["headers"]["authorization"])
            if len(attempts) == 1:
                raise HttpError(401, "unauthorized")
            return {"vehicles": [{"vehicleId": "pioneer"}]}

        api = VehicleApi("https://api.example", tokens, http=http)
        self.assertEqual(["pioneer"], api.authorized_vehicle_ids())
        self.assertEqual(["Bearer old", "Bearer new"], attempts)

    def test_cognito_idp_refresh_mode_caches_access_token(self):
        calls = []

        def idp(region, client_id, refresh_token):
            calls.append((region, client_id, refresh_token))
            return {"AuthenticationResult": {"AccessToken": "access", "ExpiresIn": 3600}}

        tokens = CognitoIdpRefreshTokens(
            "eu-north-1", "client", "refresh", idp_request=idp, clock=lambda: 100
        )
        self.assertEqual("access", tokens.get())
        self.assertEqual("access", tokens.get())
        self.assertEqual([("eu-north-1", "client", "refresh")], calls)

    def test_explicit_keys_filter_an_oversized_snapshot_before_the_limit(self):
        large = snapshot()
        large["values"].update({f"system/value_{i}": i for i in range(54)})
        envelope = json.loads(make_envelope(
            large, 0, allowed_values={"display/soc", "location/latitude"}
        ))
        self.assertEqual({"display/soc": 21}, envelope["values"])

    def test_envelope_defaults_to_no_location_and_is_expander_compatible(self):
        payload = make_envelope(snapshot(), 4)
        _, vehicle, envelope = decode_envelope(
            "mot/pioneer/telemetry/state/v1", payload
        )
        self.assertEqual("pioneer", vehicle)
        self.assertNotIn("location/latitude", envelope["values"])
        self.assertIs(True, envelope["values"]["status/online"])
        self.assertEqual("MOT-80A2DA", envelope["deviceId"])

    def test_location_requires_explicit_opt_in(self):
        envelope = json.loads(make_envelope(snapshot(), 0, include_location=True))
        self.assertEqual(47.1, envelope["values"]["location/latitude"])

    def test_relay_intersects_server_authorization_and_local_allowlist(self):
        with tempfile.TemporaryDirectory() as directory:
            mqtt = Mqtt()
            state = StateStore(Path(directory) / "state.json")
            relay = SnapshotRelay(
                Api(snapshot()), mqtt, state, allowed_vehicles={"pioneer"}
            )
            self.assertEqual("published", relay.poll()[0]["status"])
            self.assertEqual("mot/pioneer/telemetry/state/v1", mqtt.messages[0][0])
            self.assertEqual(1, len(mqtt.messages))

            self.assertEqual("unchanged", relay.poll()[0]["status"])
            self.assertEqual(1, len(mqtt.messages))

            restarted = SnapshotRelay(
                Api(snapshot(1_790_426_941_000)), mqtt,
                StateStore(Path(directory) / "state.json"),
                allowed_vehicles={"pioneer"},
            )
            self.assertEqual("published", restarted.poll()[0]["status"])
            self.assertEqual(1, json.loads(mqtt.messages[-1][1])["sequence"])

            revoked = SnapshotRelay(
                NoVehiclesApi(), mqtt, StateStore(Path(directory) / "state.json"),
                allowed_vehicles={"pioneer"},
            )
            self.assertEqual("revoked", revoked.poll()[0]["status"])
            self.assertEqual(("mot/pioneer/telemetry/state/v1", b"", 1, True),
                             mqtt.messages[-1])

    def test_vehicle_cap_and_envelope_size_fail_closed(self):
        with tempfile.TemporaryDirectory() as directory:
            relay = SnapshotRelay(
                Api(snapshot()), Mqtt(), StateStore(Path(directory) / "state.json"),
                max_vehicles=1,
            )
            with self.assertRaises(BridgeError):
                relay.poll()
        oversized = snapshot()
        oversized["values"] = {f"system/value_{index}": index for index in range(41)}
        with self.assertRaises(BridgeError):
            make_envelope(oversized, 0)

    def test_remote_auth_and_api_endpoints_require_https(self):
        with self.assertRaises(BridgeError):
            CognitoRefreshTokens("http://auth.example/token", "client", "refresh")
        with self.assertRaises(BridgeError):
            VehicleApi("http://api.example", object())


if __name__ == "__main__":
    unittest.main()
