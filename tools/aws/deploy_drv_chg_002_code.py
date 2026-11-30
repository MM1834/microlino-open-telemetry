#!/usr/bin/env python3
"""Deploy the narrow DRV-CHG-002 fix from the currently running Lambda ZIPs."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]


def patch_vehicle_api(source):
    old_setup = '''        journey_count = int(aggregate.get("journey_count") or 0) if matched else 0
        active_not_finalized = (
'''
    new_setup = '''        journey_count = int(aggregate.get("journey_count") or 0) if matched else 0
        distance_complete = (
            not matched or journey_count == 0
            or aggregate.get("distance_km") is not None
        )
        distance = (
            float(aggregate.get("distance_km") or 0)
            if distance_complete else None
        )
        active_not_finalized = (
'''
    old_active = '''            journey_count += 1
        latest_odometer = journey.get("last_odometer")
        if not isinstance(latest_odometer, (int, float)):
            latest_odometer = journey.get("latest_odometer")
        distance = (
            float(latest_odometer) - float(charge_reference["odometer"])
            if isinstance(latest_odometer, (int, float)) else None
        )
        if distance is not None and distance < 0:
            distance = None
        rate = (
'''
    new_active = '''            active_start_odometer = journey.get("start_odometer")
            active_last_odometer = journey.get("last_odometer")
            active_distance = (
                float(active_last_odometer) - float(active_start_odometer)
                if isinstance(active_start_odometer, (int, float))
                and isinstance(active_last_odometer, (int, float))
                else None
            )
            if active_distance is None or active_distance < 0:
                distance = None
                distance_complete = False
            elif distance is not None:
                distance += active_distance
            journey_count += 1
        rate = (
'''
    old_result = '''            "provisional": active_not_finalized,
        }
'''
    new_result = '''            "provisional": active_not_finalized,
            "distanceComplete": distance_complete,
        }
'''
    for old, new, label in (
        (old_setup, new_setup, "aggregate distance setup"),
        (old_active, new_active, "active journey distance"),
        (old_result, new_result, "distance completeness response"),
    ):
        if source.count(old) != 1:
            raise RuntimeError(f"live Vehicle API does not match {label} precondition")
        source = source.replace(old, new, 1)
    return source


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--bucket", default="mot-dev-artifacts-002581114110-eu-north-1")
    parser.add_argument("--rollback-prefix", default="drv-chg-002/rollback/20261003")
    parser.add_argument("--vehicle-function", default="mot-dev-vehicle-api")
    parser.add_argument("--notification-function", default="mot-dev-notifications")
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    functions = (
        (args.notification_function, "notifications"),
        (args.vehicle_function, "vehicle-api"),
    )
    with tempfile.TemporaryDirectory(prefix="mot-drv-chg-002-") as directory:
        directory = Path(directory)
        rollback = {}
        for function_name, label in functions:
            current = aws("lambda", "get-function", "--function-name", function_name)
            archive = directory / f"rollback-{label}.zip"
            urllib.request.urlretrieve(current["Code"]["Location"], archive)
            key = f"{args.rollback_prefix}/{label}.zip"
            uploaded = aws(
                "s3api", "put-object", "--bucket", args.bucket, "--key", key,
                "--body", str(archive), "--server-side-encryption", "AES256",
            )
            rollback[function_name] = {
                "archive": archive,
                "key": key,
                "versionId": uploaded.get("VersionId"),
                "codeSha256": current["Configuration"]["CodeSha256"],
                "revisionId": current["Configuration"]["RevisionId"],
            }

        notification_dir = directory / "notifications"
        notification_dir.mkdir()
        with zipfile.ZipFile(rollback[args.notification_function]["archive"]) as package:
            package.extractall(notification_dir)
        (notification_dir / "drive_since_charge_state.py").write_bytes(
            (ROOT / "cloud/aws/notifications/drive_since_charge_state.py").read_bytes()
        )
        notification_zip = directory / "notifications.zip"
        with zipfile.ZipFile(notification_zip, "w", zipfile.ZIP_DEFLATED) as package:
            for source in sorted(notification_dir.rglob("*")):
                if source.is_file():
                    package.write(source, source.relative_to(notification_dir))

        vehicle_dir = directory / "vehicle-api"
        vehicle_dir.mkdir()
        with zipfile.ZipFile(rollback[args.vehicle_function]["archive"]) as package:
            package.extractall(vehicle_dir)
        vehicle_source = vehicle_dir / "index.py"
        vehicle_source.write_text(
            patch_vehicle_api(vehicle_source.read_text(encoding="utf-8")),
            encoding="utf-8",
        )
        vehicle_zip = directory / "vehicle-api.zip"
        with zipfile.ZipFile(vehicle_zip, "w", zipfile.ZIP_DEFLATED) as package:
            for source in sorted(vehicle_dir.rglob("*")):
                if source.is_file():
                    package.write(source, source.relative_to(vehicle_dir))

        archives = {
            args.notification_function: notification_zip,
            args.vehicle_function: vehicle_zip,
        }
        updated = []
        try:
            for function_name, _ in functions:
                aws(
                    "lambda", "update-function-code",
                    "--function-name", function_name,
                    "--revision-id", rollback[function_name]["revisionId"],
                    "--zip-file", f"fileb://{archives[function_name]}",
                )
                subprocess.run(
                    ["aws", "lambda", "wait", "function-updated-v2", "--region",
                     args.region, "--function-name", function_name], check=True,
                )
                current = aws(
                    "lambda", "get-function-configuration", "--function-name", function_name
                )
                if current.get("State") != "Active" or current.get("LastUpdateStatus") != "Successful":
                    raise RuntimeError(f"{function_name} did not become healthy")
                updated.append(function_name)
        except Exception:
            for function_name in reversed(updated):
                aws(
                    "lambda", "update-function-code", "--function-name", function_name,
                    "--zip-file", f"fileb://{rollback[function_name]['archive']}",
                )
                subprocess.run(
                    ["aws", "lambda", "wait", "function-updated-v2", "--region",
                     args.region, "--function-name", function_name], check=True,
                )
            raise

        print(json.dumps({
            "updated": updated,
            "rollback": {
                name: {key: value for key, value in details.items() if key != "archive"}
                for name, details in rollback.items()
            },
        }, separators=(",", ":")))


if __name__ == "__main__":
    main()
