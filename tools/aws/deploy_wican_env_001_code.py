#!/usr/bin/env python3
"""Deploy WiCAN envelope allowlist additions with encrypted Lambda rollback ZIPs."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]


def inline_code(template_path, resource_name):
    lines = template_path.read_text(encoding="utf-8").splitlines()
    start = lines.index(f"  {resource_name}:")
    zip_line = next(
        index for index in range(start, len(lines))
        if lines[index] == "        ZipFile: |"
    )
    code = []
    for line in lines[zip_line + 1:]:
        if line.strip() and not line.startswith("          "):
            break
        code.append(line[10:] if line.strip() else "")
    return "\n".join(code) + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--bucket", default="mot-dev-artifacts-002581114110-eu-north-1")
    parser.add_argument("--rollback-prefix", default="wican-env-001/rollback/20260926")
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    functions = (
        ("mot-dev-state-ingest", "state-ingest"),
        ("mot-dev-notifications", "notifications"),
    )
    with tempfile.TemporaryDirectory(prefix="mot-wican-env-001-") as directory:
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

        state_zip = directory / "state-ingest.zip"
        with zipfile.ZipFile(state_zip, "w", zipfile.ZIP_DEFLATED) as package:
            package.writestr(
                "index.py",
                inline_code(
                    ROOT / "cloud/aws/foundation/template.yaml",
                    "StateIngestFunction",
                ),
            )
        notification_zip = directory / "notifications.zip"
        with zipfile.ZipFile(notification_zip, "w", zipfile.ZIP_DEFLATED) as package:
            for source in sorted((ROOT / "cloud/aws/notifications").glob("*.py")):
                package.write(source, source.name)

        updated = []
        try:
            for (function_name, _), archive in zip(
                functions, (state_zip, notification_zip)
            ):
                result = aws(
                    "lambda", "update-function-code",
                    "--function-name", function_name,
                    "--revision-id", rollback[function_name]["revisionId"],
                    "--zip-file", f"fileb://{archive}",
                )
                subprocess.run(
                    ["aws", "lambda", "wait", "function-updated-v2", "--region",
                     args.region, "--function-name", function_name],
                    check=True,
                )
                current = aws(
                    "lambda", "get-function-configuration",
                    "--function-name", function_name,
                )
                if current.get("State") != "Active" or current.get("LastUpdateStatus") != "Successful":
                    raise RuntimeError(f"{function_name} did not become healthy")
                updated.append(function_name)
                result["verifiedCodeSha256"] = current.get("CodeSha256")
        except Exception:
            for function_name in reversed(updated):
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
                name: {key: value for key, value in item.items() if key != "archive"}
                for name, item in rollback.items()
            },
        }, separators=(",", ":")))


if __name__ == "__main__":
    main()
