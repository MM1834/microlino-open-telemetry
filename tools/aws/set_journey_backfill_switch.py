#!/usr/bin/env python3
"""Set the global Journey-backfill Lambda switch while preserving all settings."""

import argparse
import json
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--function-name", default="mot-dev-notifications")
    parser.add_argument("--enabled", required=True, choices=("true", "false"))
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    current = aws(
        "lambda", "get-function-configuration",
        "--function-name", args.function_name,
    )
    variables = dict(current.get("Environment", {}).get("Variables", {}))
    variables["JOURNEY_BACKFILL_ENABLED"] = args.enabled
    result = aws(
        "lambda", "update-function-configuration",
        "--function-name", args.function_name,
        "--environment", json.dumps({"Variables": variables}),
    )
    subprocess.run([
        "aws", "lambda", "wait", "function-updated-v2",
        "--region", args.region, "--function-name", args.function_name,
    ], check=True)
    print(json.dumps({
        "functionName": args.function_name,
        "state": result.get("State"),
        "lastUpdateStatus": result.get("LastUpdateStatus"),
        "journeyBackfillEnabled": args.enabled,
        "preservedVariableCount": len(variables) - 1,
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
