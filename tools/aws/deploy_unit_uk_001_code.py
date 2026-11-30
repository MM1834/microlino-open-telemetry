#!/usr/bin/env python3
"""Deploy UNIT-UK-001 notification code with encrypted Lambda rollbacks."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--bucket", default="mot-dev-artifacts-002581114110-eu-north-1")
    parser.add_argument("--rollback-prefix", default="unit-uk-001/rollback/20260929")
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    targets = (
        ("mot-dev-notifications", "notifications"),
        ("mot-dev-notification-preferences", "preferences"),
    )
    with tempfile.TemporaryDirectory(prefix="mot-unit-uk-001-") as directory_name:
        directory = Path(directory_name)
        rollback = {}
        for function_name, label in targets:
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

        notification_zip = directory / "notifications.zip"
        with zipfile.ZipFile(notification_zip, "w", zipfile.ZIP_DEFLATED) as package:
            for source in sorted((ROOT / "cloud/aws/notifications").glob("*.py")):
                package.write(source, source.name)

        preference_zip = directory / "preferences.zip"
        with zipfile.ZipFile(preference_zip, "w", zipfile.ZIP_DEFLATED) as package:
            package.write(
                ROOT / "cloud/aws/notifications/preference_api.py",
                "preference_api.py",
            )

        updated = []
        archives = (notification_zip, preference_zip)
        try:
            for (function_name, _), archive in zip(targets, archives):
                aws(
                    "lambda", "update-function-code", "--function-name", function_name,
                    "--revision-id", rollback[function_name]["revisionId"],
                    "--zip-file", f"fileb://{archive}",
                )
                subprocess.run(
                    ["aws", "lambda", "wait", "function-updated-v2", "--region",
                     args.region, "--function-name", function_name],
                    check=True,
                )
                current = aws(
                    "lambda", "get-function-configuration", "--function-name", function_name,
                )
                if current.get("State") != "Active" or current.get("LastUpdateStatus") != "Successful":
                    raise RuntimeError(f"{function_name} did not become healthy")
                updated.append({
                    "functionName": function_name,
                    "codeSha256": current.get("CodeSha256"),
                    "revisionId": current.get("RevisionId"),
                })
        except Exception:
            for item in reversed(updated):
                function_name = item["functionName"]
                aws(
                    "lambda", "update-function-code", "--function-name", function_name,
                    "--zip-file", f"fileb://{rollback[function_name]['archive']}",
                )
                subprocess.run(
                    ["aws", "lambda", "wait", "function-updated-v2", "--region",
                     args.region, "--function-name", function_name],
                    check=True,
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
