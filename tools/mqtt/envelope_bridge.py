#!/usr/bin/env python3
"""Expand MOT telemetry/state/v1 envelopes into retained legacy scalar topics."""

from __future__ import annotations

import json
import os
from pathlib import Path
import queue
import re
import ssl
import sys
import threading
import time


MAX_PAYLOAD_BYTES = 4096
MAX_VALUES = 40
MIN_SAMPLED_AT = 1_700_000_000_000
VEHICLE_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_-]{0,63}$")
KEY_RE = re.compile(r"^[a-z][a-z0-9_]*(?:/[a-z][a-z0-9_]*)+$")


class EnvelopeError(ValueError):
    pass


def decode_topic(topic: str, allowed_vehicles: set[str] | None = None):
    parts = topic.split("/")
    if len(parts) < 5 or parts[-3:] != ["telemetry", "state", "v1"]:
        raise EnvelopeError("unexpected topic")
    vehicle_id = parts[-4]
    prefix = "/".join(parts[:-4])
    if not prefix or not VEHICLE_RE.fullmatch(vehicle_id):
        raise EnvelopeError("invalid topic identity")
    if allowed_vehicles and vehicle_id not in allowed_vehicles:
        raise EnvelopeError("vehicle not allowed")
    return prefix, vehicle_id


def decode_envelope(topic: str, payload: bytes, allowed_vehicles: set[str] | None = None):
    if len(payload) > MAX_PAYLOAD_BYTES:
        raise EnvelopeError("oversized envelope")
    prefix, vehicle_id = decode_topic(topic, allowed_vehicles)
    try:
        envelope = json.loads(payload.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise EnvelopeError("invalid JSON") from error
    if not isinstance(envelope, dict) or envelope.get("version") != 1:
        raise EnvelopeError("unsupported envelope version")
    if envelope.get("vehicleId") != vehicle_id:
        raise EnvelopeError("topic/payload vehicle mismatch")
    device_id = envelope.get("deviceId")
    sequence = envelope.get("sequence")
    sampled_at = envelope.get("sampledAt")
    values = envelope.get("values")
    if not isinstance(device_id, str) or not 1 <= len(device_id) <= 128:
        raise EnvelopeError("invalid deviceId")
    if isinstance(sequence, bool) or not isinstance(sequence, int) or not 0 <= sequence <= 0xFFFFFFFF:
        raise EnvelopeError("invalid sequence")
    if isinstance(sampled_at, bool) or not isinstance(sampled_at, int) or sampled_at < MIN_SAMPLED_AT:
        raise EnvelopeError("invalid sampledAt")
    if not isinstance(values, dict) or not 1 <= len(values) <= MAX_VALUES:
        raise EnvelopeError("invalid values")
    for key, value in values.items():
        if not isinstance(key, str) or not KEY_RE.fullmatch(key):
            raise EnvelopeError(f"invalid value key: {key!r}")
        if key.startswith("telemetry/state/"):
            raise EnvelopeError("recursive telemetry state key")
        if isinstance(value, (dict, list)) or value is None:
            raise EnvelopeError(f"non-scalar value: {key}")
        if not isinstance(value, (bool, int, float, str)):
            raise EnvelopeError(f"unsupported value type: {key}")
        if isinstance(value, float) and (value != value or abs(value) == float("inf")):
            raise EnvelopeError(f"non-finite number: {key}")
        if isinstance(value, str) and len(value) > 256:
            raise EnvelopeError(f"oversized string: {key}")
    return prefix, vehicle_id, envelope


def scalar_payload(value) -> bytes:
    if isinstance(value, str):
        return value.encode("utf-8")
    return json.dumps(value, separators=(",", ":"), allow_nan=False).encode("utf-8")


class StateStore:
    def __init__(self, path: Path):
        self.path = path
        try:
            loaded = json.loads(path.read_text(encoding="utf-8"))
            self.data = loaded if isinstance(loaded, dict) else {}
        except (FileNotFoundError, json.JSONDecodeError, OSError):
            self.data = {}

    def save(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        temporary = self.path.with_suffix(self.path.suffix + ".tmp")
        temporary.write_text(
            json.dumps(self.data, sort_keys=True, separators=(",", ":")),
            encoding="utf-8",
        )
        temporary.replace(self.path)


class EnvelopeBridge:
    def __init__(self, client, state_store: StateStore, allowed_vehicles=None):
        self.client = client
        self.state_store = state_store
        self.allowed_vehicles = allowed_vehicles

    def expand(self, topic: str, payload: bytes):
        if payload == b"":
            prefix, vehicle_id = decode_topic(topic, self.allowed_vehicles)
            state_key = f"{prefix}/{vehicle_id}"
            previous = self.state_store.data.get(state_key, {})
            cleared = []
            for key in sorted(set(previous.get("keys", []))):
                output_topic = f"{prefix}/{vehicle_id}/{key}"
                info = self.client.publish(output_topic, b"", qos=1, retain=True)
                if getattr(info, "rc", 0) != 0:
                    raise RuntimeError(f"tombstone failed for {output_topic}: rc={info.rc}")
                cleared.append(output_topic)
            self.state_store.data.pop(state_key, None)
            self.state_store.save()
            return {
                "status": "cleared",
                "vehicleId": vehicle_id,
                "cleared": len(cleared),
            }
        prefix, vehicle_id, envelope = decode_envelope(
            topic, payload, self.allowed_vehicles
        )
        state_key = f"{prefix}/{vehicle_id}"
        previous = self.state_store.data.get(state_key, {})
        sampled_at = envelope["sampledAt"]
        sequence = envelope["sequence"]
        if sampled_at < previous.get("sampledAt", 0):
            return {"status": "ignored", "reason": "out_of_order"}
        if sampled_at == previous.get("sampledAt") and sequence <= previous.get("sequence", -1):
            return {"status": "ignored", "reason": "duplicate"}

        values = envelope["values"]
        current_keys = set(values)
        previous_keys = set(previous.get("keys", []))
        published = []
        cleared = []
        for key, value in values.items():
            output_topic = f"{prefix}/{vehicle_id}/{key}"
            info = self.client.publish(output_topic, scalar_payload(value), qos=1, retain=True)
            if getattr(info, "rc", 0) != 0:
                raise RuntimeError(f"publish failed for {output_topic}: rc={info.rc}")
            published.append(output_topic)
        for key in sorted(previous_keys - current_keys):
            output_topic = f"{prefix}/{vehicle_id}/{key}"
            info = self.client.publish(output_topic, b"", qos=1, retain=True)
            if getattr(info, "rc", 0) != 0:
                raise RuntimeError(f"tombstone failed for {output_topic}: rc={info.rc}")
            cleared.append(output_topic)

        self.state_store.data[state_key] = {
            "deviceId": envelope["deviceId"],
            "sampledAt": sampled_at,
            "sequence": sequence,
            "keys": sorted(current_keys),
        }
        self.state_store.save()
        return {
            "status": "expanded",
            "vehicleId": vehicle_id,
            "published": len(published),
            "cleared": len(cleared),
        }


def required(name: str) -> str:
    value = os.environ.get(name, "").strip()
    if not value:
        raise SystemExit(f"Missing required environment variable: {name}")
    return value


def main():
    try:
        import paho.mqtt.client as mqtt
    except ImportError as error:
        raise SystemExit("Install dependency: python3 -m pip install paho-mqtt") from error

    host = required("MOT_MQTT_HOST")
    port = int(os.environ.get("MOT_MQTT_PORT", "8883"))
    input_topic = os.environ.get("MOT_MQTT_INPUT", "mot/+/telemetry/state/v1")
    state_path = Path(os.environ.get(
        "MOT_MQTT_STATE_FILE", "/var/lib/mot-envelope-bridge/state.json"
    ))
    allowed = {
        item.strip() for item in os.environ.get("MOT_MQTT_VEHICLES", "").split(",")
        if item.strip()
    } or None
    client_id = os.environ.get("MOT_MQTT_CLIENT_ID", "mot-envelope-bridge")
    try:
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
    except AttributeError:
        client = mqtt.Client(client_id=client_id)
    username = os.environ.get("MOT_MQTT_USERNAME")
    password = os.environ.get("MOT_MQTT_PASSWORD")
    if username:
        client.username_pw_set(username, password or "")
    context = ssl.create_default_context(cafile=os.environ.get("MOT_MQTT_CA_FILE") or None)
    certificate = os.environ.get("MOT_MQTT_CLIENT_CERT")
    private_key = os.environ.get("MOT_MQTT_CLIENT_KEY")
    if bool(certificate) != bool(private_key):
        raise SystemExit("MOT_MQTT_CLIENT_CERT and MOT_MQTT_CLIENT_KEY must be set together")
    if certificate:
        context.load_cert_chain(certificate, private_key)
    client.tls_set_context(context)
    client.tls_insecure_set(False)

    bridge = EnvelopeBridge(client, StateStore(state_path), allowed)
    work = queue.Queue(maxsize=100)

    def worker():
        while True:
            topic, payload = work.get()
            try:
                result = bridge.expand(topic, payload)
                print(json.dumps(result, separators=(",", ":")), flush=True)
            except Exception as error:  # keep daemon alive; never log credentials/payload
                print(json.dumps({"status": "rejected", "error": str(error)}),
                      file=sys.stderr, flush=True)
            finally:
                work.task_done()

    def on_connect(active_client, userdata, flags, reason_code, properties=None):
        if reason_code != 0:
            print(f"MQTT connection failed: {reason_code}", file=sys.stderr, flush=True)
            return
        active_client.subscribe(input_topic, qos=1)
        print(json.dumps({"status": "connected", "subscription": input_topic}), flush=True)

    def on_message(active_client, userdata, message):
        try:
            work.put_nowait((message.topic, bytes(message.payload)))
        except queue.Full:
            print('{"status":"rejected","error":"work queue full"}',
                  file=sys.stderr, flush=True)

    client.on_connect = on_connect
    client.on_message = on_message
    threading.Thread(target=worker, name="mot-envelope-worker", daemon=True).start()
    client.connect(host, port, keepalive=60)
    try:
        client.loop_forever(retry_first_connection=True)
    except KeyboardInterrupt:
        print('{"status":"stopping","reason":"keyboard_interrupt"}', flush=True)
    finally:
        client.disconnect()


if __name__ == "__main__":
    main()
