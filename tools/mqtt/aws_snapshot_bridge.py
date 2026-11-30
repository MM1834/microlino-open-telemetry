#!/usr/bin/env python3
"""Fetch authorized MOT snapshots and relay state envelopes to private MQTT."""

from __future__ import annotations

import json
import os
from pathlib import Path
import random
import re
import ssl
import sys
import time
from urllib import error, parse, request

from tools.mqtt.envelope_bridge import (
    KEY_RE,
    MAX_PAYLOAD_BYTES,
    MAX_VALUES,
    VEHICLE_RE,
    StateStore,
)


ALLOWED_PREFIXES = (
    "display/", "access/", "charging/", "bms/", "system/", "journey/", "status/"
)


class BridgeError(RuntimeError):
    pass


class HttpError(BridgeError):
    def __init__(self, status: int, message: str):
        super().__init__(message)
        self.status = status


def _json_request(url, *, method="GET", headers=None, body=None, timeout=15):
    active_headers = {"accept": "application/json", **(headers or {})}
    data = None
    if body is not None:
        data = parse.urlencode(body).encode("ascii")
        active_headers["content-type"] = "application/x-www-form-urlencoded"
    outgoing = request.Request(
        url, data=data, headers=active_headers, method=method
    )
    try:
        with request.urlopen(outgoing, timeout=timeout) as response:
            raw = response.read()
    except error.HTTPError as failure:
        failure.read()  # Drain without exposing a token-bearing response body.
        raise HttpError(failure.code, f"HTTP {failure.code} from remote service") from failure
    except (error.URLError, TimeoutError, OSError) as failure:
        raise BridgeError("remote service unavailable") from failure
    try:
        decoded = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as failure:
        raise BridgeError("remote service returned invalid JSON") from failure
    if not isinstance(decoded, dict):
        raise BridgeError("remote service returned an invalid object")
    return decoded


def _cognito_idp_request(region, client_id, refresh_token, timeout=15):
    url = f"https://cognito-idp.{region}.amazonaws.com/"
    payload = json.dumps({
        "AuthFlow": "REFRESH_TOKEN_AUTH",
        "ClientId": client_id,
        "AuthParameters": {"REFRESH_TOKEN": refresh_token},
    }, separators=(",", ":")).encode("utf-8")
    outgoing = request.Request(
        url,
        data=payload,
        headers={
            "accept": "application/json",
            "content-type": "application/x-amz-json-1.1",
            "x-amz-target": "AWSCognitoIdentityProviderService.InitiateAuth",
        },
        method="POST",
    )
    try:
        with request.urlopen(outgoing, timeout=timeout) as response:
            raw = response.read()
    except error.HTTPError as failure:
        failure.read()
        raise HttpError(failure.code, f"Cognito IDP HTTP {failure.code}") from failure
    except (error.URLError, TimeoutError, OSError) as failure:
        raise BridgeError("Cognito IDP unavailable") from failure
    try:
        decoded = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as failure:
        raise BridgeError("Cognito IDP returned invalid JSON") from failure
    if not isinstance(decoded, dict):
        raise BridgeError("Cognito IDP returned an invalid object")
    return decoded


class CognitoRefreshTokens:
    def __init__(self, token_url, client_id, refresh_token, http=_json_request, clock=time.time):
        if not token_url.startswith("https://"):
            raise BridgeError("Cognito token URL must use HTTPS")
        self.token_url = token_url
        self.client_id = client_id
        self.refresh_token = refresh_token
        self.http = http
        self.clock = clock
        self.access_token = None
        self.expires_at = 0

    def get(self, force=False):
        if not force and self.access_token and self.clock() < self.expires_at - 60:
            return self.access_token
        response = self.http(
            self.token_url,
            method="POST",
            body={
                "grant_type": "refresh_token",
                "client_id": self.client_id,
                "refresh_token": self.refresh_token,
            },
        )
        token = response.get("access_token")
        expires_in = response.get("expires_in", 3600)
        if not isinstance(token, str) or not token:
            raise BridgeError("Cognito response has no access token")
        if isinstance(expires_in, bool) or not isinstance(expires_in, (int, float)):
            raise BridgeError("Cognito response has invalid expiry")
        if expires_in <= 0:
            raise BridgeError("Cognito response has expired access token")
        self.access_token = token
        self.expires_at = self.clock() + int(expires_in)
        return token


class CognitoIdpRefreshTokens:
    def __init__(self, region, client_id, refresh_token,
                 idp_request=_cognito_idp_request, clock=time.time):
        if not re.fullmatch(r"[a-z]{2}(?:-gov)?-[a-z]+-\d", region):
            raise BridgeError("invalid Cognito region")
        self.region = region
        self.client_id = client_id
        self.refresh_token = refresh_token
        self.idp_request = idp_request
        self.clock = clock
        self.access_token = None
        self.expires_at = 0

    def get(self, force=False):
        if not force and self.access_token and self.clock() < self.expires_at - 60:
            return self.access_token
        response = self.idp_request(
            self.region, self.client_id, self.refresh_token
        )
        result = response.get("AuthenticationResult")
        if not isinstance(result, dict):
            raise BridgeError("Cognito IDP response has no authentication result")
        token = result.get("AccessToken")
        expires_in = result.get("ExpiresIn", 3600)
        if not isinstance(token, str) or not token:
            raise BridgeError("Cognito IDP response has no access token")
        if (isinstance(expires_in, bool)
                or not isinstance(expires_in, (int, float))
                or expires_in <= 0):
            raise BridgeError("Cognito IDP response has invalid expiry")
        self.access_token = token
        self.expires_at = self.clock() + int(expires_in)
        return token


class VehicleApi:
    def __init__(self, base_url, tokens, http=_json_request):
        if not base_url.startswith("https://"):
            raise BridgeError("Vehicle API URL must use HTTPS")
        self.base_url = base_url.rstrip("/")
        self.tokens = tokens
        self.http = http

    def get(self, path):
        for attempt in range(2):
            token = self.tokens.get(force=attempt > 0)
            try:
                return self.http(
                    self.base_url + path,
                    headers={"authorization": f"Bearer {token}"},
                )
            except HttpError as failure:
                if failure.status != 401 or attempt:
                    raise
        raise BridgeError("authorization retry failed")

    def authorized_vehicle_ids(self):
        response = self.get("/api/vehicles")
        vehicles = response.get("vehicles")
        if not isinstance(vehicles, list):
            raise BridgeError("vehicle list is invalid")
        result = []
        for item in vehicles:
            vehicle_id = item.get("vehicleId") if isinstance(item, dict) else None
            if not isinstance(vehicle_id, str) or not VEHICLE_RE.fullmatch(vehicle_id):
                raise BridgeError("vehicle list contains an invalid identity")
            result.append(vehicle_id)
        return sorted(set(result))

    def snapshot(self, vehicle_id):
        return self.get(
            f"/api/vehicles/{parse.quote(vehicle_id, safe='')}/snapshot"
        )


def make_envelope(snapshot, sequence, include_location=False, allowed_values=None):
    vehicle_id = snapshot.get("vehicleId")
    updated_at = snapshot.get("updatedAt")
    source_values = snapshot.get("values")
    if not isinstance(vehicle_id, str) or not VEHICLE_RE.fullmatch(vehicle_id):
        raise BridgeError("snapshot has invalid vehicle identity")
    if isinstance(updated_at, bool) or not isinstance(updated_at, int) or updated_at <= 0:
        raise BridgeError("snapshot has invalid update time")
    if not isinstance(source_values, dict):
        raise BridgeError("snapshot values are invalid")

    prefixes = ALLOWED_PREFIXES + (("location/",) if include_location else ())
    values = {}
    for key, value in source_values.items():
        if not isinstance(key, str) or not KEY_RE.fullmatch(key):
            continue
        if not key.startswith(prefixes):
            continue
        if allowed_values is not None and key not in allowed_values:
            continue
        if value is None or isinstance(value, (dict, list)):
            continue
        if not isinstance(value, (bool, int, float, str)):
            continue
        if isinstance(value, float) and (value != value or abs(value) == float("inf")):
            continue
        if isinstance(value, str) and len(value) > 256:
            continue
        values[key] = value

    if not values:
        raise BridgeError("snapshot has no relayable values")
    if len(values) > MAX_VALUES:
        raise BridgeError(f"snapshot has {len(values)} relayable values; maximum is {MAX_VALUES}")
    device_id = values.get("system/device_id", "aws-vehicle-api")
    if not isinstance(device_id, str) or not 1 <= len(device_id) <= 128:
        device_id = "aws-vehicle-api"
    envelope = {
        "version": 1,
        "vehicleId": vehicle_id,
        "deviceId": device_id,
        "sequence": sequence,
        "sampledAt": updated_at,
        "values": values,
    }
    payload = json.dumps(
        envelope, ensure_ascii=False, separators=(",", ":"), allow_nan=False
    ).encode("utf-8")
    if len(payload) > MAX_PAYLOAD_BYTES:
        raise BridgeError(f"envelope is {len(payload)} bytes; maximum is {MAX_PAYLOAD_BYTES}")
    return payload


class SnapshotRelay:
    def __init__(self, api, mqtt_client, state_store, allowed_vehicles=None,
                 include_location=False, max_vehicles=10, allowed_values=None):
        self.api = api
        self.mqtt = mqtt_client
        self.state = state_store
        self.allowed = allowed_vehicles
        self.include_location = include_location
        self.max_vehicles = max_vehicles
        self.allowed_values = allowed_values

    def poll(self):
        authorized = self.api.authorized_vehicle_ids()
        if self.allowed is not None:
            authorized = [vehicle for vehicle in authorized if vehicle in self.allowed]
        if len(authorized) > self.max_vehicles:
            raise BridgeError("authorized vehicle count exceeds configured limit")
        results = []
        for vehicle_id in sorted(set(self.state.data) - set(authorized)):
            topic = f"mot/{vehicle_id}/telemetry/state/v1"
            info = self.mqtt.publish(topic, b"", qos=1, retain=True)
            if getattr(info, "rc", 0) != 0:
                raise BridgeError(f"MQTT tombstone failed for {vehicle_id}: rc={info.rc}")
            if hasattr(info, "wait_for_publish"):
                info.wait_for_publish(timeout=15)
                if hasattr(info, "is_published") and not info.is_published():
                    raise BridgeError(f"MQTT tombstone acknowledgement timed out for {vehicle_id}")
            self.state.data.pop(vehicle_id, None)
            self.state.save()
            results.append({"vehicleId": vehicle_id, "status": "revoked"})
        for vehicle_id in authorized:
            snapshot = self.api.snapshot(vehicle_id)
            if snapshot.get("vehicleId") != vehicle_id:
                raise BridgeError("vehicle API returned a mismatched snapshot")
            previous = self.state.data.get(vehicle_id, {})
            updated_at = snapshot.get("updatedAt")
            if isinstance(updated_at, int) and updated_at <= previous.get("updatedAt", 0):
                results.append({"vehicleId": vehicle_id, "status": "unchanged"})
                continue
            sequence = (int(previous.get("sequence", -1)) + 1) & 0xFFFFFFFF
            payload = make_envelope(snapshot, sequence, self.include_location, self.allowed_values)
            topic = f"mot/{vehicle_id}/telemetry/state/v1"
            info = self.mqtt.publish(topic, payload, qos=1, retain=True)
            if getattr(info, "rc", 0) != 0:
                raise BridgeError(f"MQTT publish failed for {vehicle_id}: rc={info.rc}")
            if hasattr(info, "wait_for_publish"):
                info.wait_for_publish(timeout=15)
                if hasattr(info, "is_published") and not info.is_published():
                    raise BridgeError(f"MQTT publish acknowledgement timed out for {vehicle_id}")
            self.state.data[vehicle_id] = {
                "updatedAt": updated_at,
                "sequence": sequence,
            }
            self.state.save()
            results.append({"vehicleId": vehicle_id, "status": "published"})
        return results


def required(name):
    value = os.environ.get(name, "").strip()
    if not value:
        raise SystemExit(f"Missing required environment variable: {name}")
    return value


def main():
    try:
        import paho.mqtt.client as mqtt
    except ImportError as failure:
        raise SystemExit("Install dependency: python3 -m pip install paho-mqtt") from failure

    username = os.environ.get("MOT_MQTT_USERNAME", "").strip()
    certificate = os.environ.get("MOT_MQTT_CLIENT_CERT", "").strip()
    private_key = os.environ.get("MOT_MQTT_CLIENT_KEY", "").strip()
    password = os.environ.get("MOT_MQTT_PASSWORD", "")
    if username and not password:
        raise SystemExit("MOT_MQTT_PASSWORD is required with MOT_MQTT_USERNAME")
    if not username and not (certificate and private_key):
        raise SystemExit("Configure dedicated MQTT username/password or mTLS credentials")
    if bool(certificate) != bool(private_key):
        raise SystemExit("MOT_MQTT_CLIENT_CERT and MOT_MQTT_CLIENT_KEY must be set together")

    try:
        client = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION2,
            client_id=os.environ.get("MOT_MQTT_CLIENT_ID", "mot-aws-snapshot-bridge"),
        )
    except AttributeError:
        client = mqtt.Client(
            client_id=os.environ.get("MOT_MQTT_CLIENT_ID", "mot-aws-snapshot-bridge")
        )
    if username:
        client.username_pw_set(username, password)
    context = ssl.create_default_context(cafile=os.environ.get("MOT_MQTT_CA_FILE") or None)
    if certificate:
        context.load_cert_chain(certificate, private_key)
    client.tls_set_context(context)
    client.tls_insecure_set(False)
    client.connect(required("MOT_MQTT_HOST"), int(os.environ.get("MOT_MQTT_PORT", "8883")), 60)
    client.loop_start()

    refresh_mode = os.environ.get("MOT_COGNITO_REFRESH_MODE", "oauth").strip().lower()
    if refresh_mode == "idp":
        tokens = CognitoIdpRefreshTokens(
            required("MOT_COGNITO_REGION"),
            required("MOT_COGNITO_CLIENT_ID"),
            required("MOT_COGNITO_REFRESH_TOKEN"),
        )
    elif refresh_mode == "oauth":
        tokens = CognitoRefreshTokens(
            required("MOT_COGNITO_TOKEN_URL"),
            required("MOT_COGNITO_CLIENT_ID"),
            required("MOT_COGNITO_REFRESH_TOKEN"),
        )
    else:
        raise SystemExit("MOT_COGNITO_REFRESH_MODE must be oauth or idp")
    api = VehicleApi(required("MOT_VEHICLE_API_URL"), tokens)
    allowed = {
        value.strip() for value in os.environ.get("MOT_BRIDGE_VEHICLES", "").split(",")
        if value.strip()
    } or None
    allowed_values = {
        key.strip() for key in os.environ.get("MOT_BRIDGE_VALUE_KEYS", "").split(",")
        if key.strip()
    } or None
    if allowed_values and (
        len(allowed_values) > MAX_VALUES
        or any(not KEY_RE.fullmatch(key) for key in allowed_values)
    ):
        raise SystemExit("MOT_BRIDGE_VALUE_KEYS requires at most 40 exact MQTT value suffixes")
    relay = SnapshotRelay(
        api,
        client,
        StateStore(Path(os.environ.get(
            "MOT_BRIDGE_STATE_FILE", "/var/lib/mot-aws-snapshot-bridge/state.json"
        ))),
        allowed_vehicles=allowed,
        allowed_values=allowed_values,
        include_location=os.environ.get("MOT_BRIDGE_INCLUDE_LOCATION", "false").lower() == "true",
        max_vehicles=int(os.environ.get("MOT_BRIDGE_MAX_VEHICLES", "10")),
    )
    interval = max(15, int(os.environ.get("MOT_BRIDGE_POLL_SECONDS", "60")))
    failures = 0
    try:
        while True:
            started = time.monotonic()
            try:
                for result in relay.poll():
                    print(json.dumps(result, separators=(",", ":")), flush=True)
                failures = 0
            except Exception as failure:  # keep daemon alive; never log secrets/payloads
                failures += 1
                print(json.dumps({"status": "error", "error": str(failure)},
                                 separators=(",", ":")), file=sys.stderr, flush=True)
            delay = interval if not failures else min(300, interval * (2 ** min(failures, 4)))
            delay += random.uniform(0, min(5, delay * 0.1))
            time.sleep(max(0, delay - (time.monotonic() - started)))
    finally:
        client.loop_stop()
        client.disconnect()


if __name__ == "__main__":
    main()
