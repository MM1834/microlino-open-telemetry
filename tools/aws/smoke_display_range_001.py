#!/usr/bin/env python3
"""Smoke-test the deployed vehicle-owned range profile publisher."""

import argparse
import base64
import json
from pathlib import Path
import subprocess
import tempfile


PREFERRED_VEHICLES = ("pioneer", "ml-pilot-025")


def aws(region, *args):
    result = subprocess.run(
        ["aws", *args, "--region", region, "--output", "json"],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(result.stdout or "{}")


def active_owners(region):
    items = []
    start_key = None
    while True:
        args = [
            "dynamodb", "scan",
            "--table-name", "mot-dev-user-vehicle-access",
            "--filter-expression", "#status = :active AND #role = :owner",
            "--projection-expression", "userSub,vehicleId",
            "--expression-attribute-names",
            json.dumps({"#status": "status", "#role": "role"}),
            "--expression-attribute-values",
            json.dumps({":active": {"S": "ACTIVE"}, ":owner": {"S": "OWNER"}}),
        ]
        if start_key:
            args.extend(["--exclusive-start-key", json.dumps(start_key)])
        page = aws(region, *args)
        items.extend(page.get("Items", []))
        start_key = page.get("LastEvaluatedKey")
        if not start_key:
            return items


def select_owner(items):
    decoded = [
        (item.get("vehicleId", {}).get("S", ""), item.get("userSub", {}).get("S", ""))
        for item in items
    ]
    for preferred in PREFERRED_VEHICLES:
        for vehicle_id, user_sub in decoded:
            if vehicle_id == preferred and user_sub:
                return vehicle_id, user_sub
    for vehicle_id, user_sub in decoded:
        if vehicle_id and user_sub:
            return vehicle_id, user_sub
    raise SystemExit("no active OWNER assignment found")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    args = parser.parse_args()

    vehicle_id, user_sub = select_owner(active_owners(args.region))
    event = {
        "rawPath": f"/api/vehicles/{vehicle_id}/range-forecast",
        "requestContext": {
            "http": {"method": "GET"},
            "authorizer": {"jwt": {"claims": {"sub": user_sub}}},
        },
        "pathParameters": {"vehicleId": vehicle_id},
    }
    with tempfile.TemporaryDirectory(prefix="mot-display-range-smoke-") as directory:
        payload_path = Path(directory) / "request.json"
        response_path = Path(directory) / "response.json"
        payload_path.write_text(json.dumps(event), encoding="utf-8")
        aws(
            args.region,
            "lambda", "invoke",
            "--function-name", "mot-dev-vehicle-api",
            "--cli-binary-format", "raw-in-base64-out",
            "--payload", f"fileb://{payload_path}",
            str(response_path),
        )
        envelope = json.loads(response_path.read_text(encoding="utf-8"))

    if envelope.get("statusCode") != 200:
        raise SystemExit(f"vehicle API returned {envelope.get('statusCode')}")
    body = json.loads(envelope.get("body") or "{}")
    if body.get("vehicleId") != vehicle_id:
        raise SystemExit("vehicle API returned wrong vehicle identity")
    if "adapterProfilePublished" not in body:
        raise SystemExit("vehicle API response lacks adapterProfilePublished")

    retained = aws(
        args.region,
        "iot-data", "get-retained-message",
        "--topic", f"mot/{vehicle_id}/range/profile/v1",
    )
    profile = json.loads(base64.b64decode(retained["payload"]).decode("utf-8"))
    if profile.get("version") != 1 or profile.get("vehicleId") != vehicle_id:
        raise SystemExit("retained range profile contract mismatch")
    if not isinstance(profile.get("revision"), int) or profile["revision"] <= 0:
        raise SystemExit("retained range profile revision invalid")
    print(json.dumps({
        "vehicleId": vehicle_id,
        "statusCode": envelope["statusCode"],
        "adapterProfilePublished": body["adapterProfilePublished"],
        "profileValid": profile.get("valid"),
        "profileVersion": profile["version"],
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
