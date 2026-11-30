#!/usr/bin/env python3
"""Smoke-test WiCAN 12-V envelope acceptance and remove isolated test state."""

import base64
import json
from pathlib import Path
import subprocess
import tempfile
import time


REGION = "eu-north-1"
VEHICLE_ID = "wican-env-001-smoke"
STATE_TABLE = "mot-dev-vehicle-state"
SESSION_TABLE = "mot-dev-notification-sessions"
FUNCTIONS = ("mot-dev-state-ingest", "mot-dev-notifications")
SIGNALS = ("system/supply_voltage", "system/supply_undervoltage")


def aws(*command):
    result = subprocess.run(
        ["aws", *command, "--region", REGION, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def main():
    now_ms = int(time.time() * 1000)
    envelope = {
        "version": 1,
        "vehicleId": VEHICLE_ID,
        "deviceId": "wican-env-smoke-device",
        "sequence": 1,
        "sampledAt": now_ms,
        "values": {
            "system/supply_voltage": 12.47,
            "system/supply_undervoltage": False,
        },
    }
    event = {
        "mqttTopic": f"mot/{VEHICLE_ID}/telemetry/state/v1",
        "receivedAt": now_ms,
        "payloadBase64": base64.b64encode(
            json.dumps(envelope, separators=(",", ":")).encode()
        ).decode(),
    }
    results = {}
    try:
        with tempfile.TemporaryDirectory(prefix="mot-wican-env-smoke-") as directory:
            for function_name in FUNCTIONS:
                response_path = Path(directory) / f"{function_name}.json"
                aws(
                    "lambda", "invoke", "--function-name", function_name,
                    "--cli-binary-format", "raw-in-base64-out",
                    "--payload", json.dumps(event, separators=(",", ":")),
                    str(response_path),
                )
                response = json.loads(response_path.read_text(encoding="utf-8"))
                if not response.get("accepted") or response.get("format") != "telemetry-state-v1":
                    raise RuntimeError(f"{function_name} rejected smoke envelope: {response}")
                if response.get("signals") != 2:
                    raise RuntimeError(f"{function_name} normalized unexpected signal count: {response}")
                results[function_name] = response
    finally:
        for signal in SIGNALS:
            aws(
                "dynamodb", "delete-item", "--table-name", STATE_TABLE,
                "--key", json.dumps({
                    "vehicleId": {"S": VEHICLE_ID},
                    "topicSuffix": {"S": signal},
                }, separators=(",", ":")),
            )
        aws(
            "dynamodb", "delete-item", "--table-name", SESSION_TABLE,
            "--key", json.dumps({"vehicleId": {"S": VEHICLE_ID}}, separators=(",", ":")),
        )
    print(json.dumps({"accepted": True, "results": results, "cleanup": True}, separators=(",", ":")))


if __name__ == "__main__":
    main()
