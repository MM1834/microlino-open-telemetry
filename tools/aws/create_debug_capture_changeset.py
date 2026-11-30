#!/usr/bin/env python3
"""Create a parameter-only change set for one bounded telemetry debug capture."""

from __future__ import annotations

import argparse
from datetime import datetime, timedelta, timezone
import json
import subprocess


def aws(region: str, *args: str):
    result = subprocess.run(
        ["aws", *args, "--region", region, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def parse_csv(value: str):
    return [part for part in value.split(",") if part]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--stack", default="mot-aws-3-1")
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--vehicle", required=True)
    parser.add_argument("--days", type=int, default=10)
    parser.add_argument("--retention-days", type=int, default=14)
    parser.add_argument("--change-set-name", required=True)
    args = parser.parse_args()
    if not 1 <= args.days <= 14 or not 1 <= args.retention_days <= 14:
        raise SystemExit("days and retention-days must be in the range 1..14")

    stack = aws(args.region, "cloudformation", "describe-stacks", "--stack-name", args.stack)["Stacks"][0]
    current = {item["ParameterKey"]: item.get("ParameterValue", "") for item in stack["Parameters"]}
    deadline = int((datetime.now(timezone.utc) + timedelta(days=args.days)).timestamp())

    allowlist = parse_csv(current.get("TelemetryDebugVehicleAllowlist", ""))
    if args.vehicle not in allowlist:
        allowlist.append(args.vehicle)
    override_map = {}
    for item in parse_csv(current.get("TelemetryDebugVehicleExpiryOverrides", "")):
        vehicle, expiry = item.split("=", 1)
        override_map[vehicle] = expiry
    override_map[args.vehicle] = str(deadline)

    changes = {
        "EnableTelemetryDebug": "true",
        "TelemetryDebugVehicleAllowlist": ",".join(allowlist),
        "TelemetryDebugCaptureUntilEpochSeconds": str(deadline),
        "TelemetryDebugVehicleExpiryOverrides": ",".join(f"{vehicle}={expiry}" for vehicle, expiry in override_map.items()),
        "TelemetryDebugRetentionDays": str(args.retention_days),
    }
    parameters = []
    for key in current:
        if key in changes:
            parameters.append({"ParameterKey": key, "ParameterValue": changes[key]})
        else:
            parameters.append({"ParameterKey": key, "UsePreviousValue": True})

    result = aws(
        args.region, "cloudformation", "create-change-set",
        "--stack-name", args.stack,
        "--change-set-name", args.change_set_name,
        "--change-set-type", "UPDATE",
        "--use-previous-template",
        "--capabilities", "CAPABILITY_NAMED_IAM",
        "--parameters", json.dumps(parameters),
        "--description", f"Enable bounded debug capture for {args.vehicle} for {args.days} days",
    )
    print(json.dumps({
        "changeSetId": result["Id"],
        "deadlineEpoch": deadline,
        "deadlineUtc": datetime.fromtimestamp(deadline, timezone.utc).isoformat(),
        "changes": changes,
    }, indent=2))


if __name__ == "__main__":
    main()
