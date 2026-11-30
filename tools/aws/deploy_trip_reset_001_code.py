#!/usr/bin/env python3
"""Deploy TRIP-RESET-001 code narrowly to the four existing Lambda functions."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import textwrap
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]


def inline_code(template, logical_id):
    start = template.index(f"  {logical_id}:\n")
    zip_at = template.index("      ZipFile: |\n", start)
    block_start = zip_at + len("      ZipFile: |\n")
    lines = []
    for line in template[block_start:].splitlines():
        if line.strip() and len(line) - len(line.lstrip()) < 10:
            break
        lines.append("" if not line.strip() else line)
    block = "\n".join(lines)
    return textwrap.dedent(block).lstrip("\n") + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--bucket", default="mot-dev-artifacts-002581114110-eu-north-1")
    parser.add_argument("--prefix", default="trip-reset-001/20261103")
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    foundation = (ROOT / "cloud/aws/foundation/template.yaml").read_text(encoding="utf-8")
    functions = {
        "mot-dev-state-ingest": inline_code(foundation, "StateIngestFunction"),
        "mot-dev-history-backfill": inline_code(foundation, "OfflineHistoryBackfillFunction"),
        "mot-dev-vehicle-api": inline_code(foundation, "VehicleApiFunction"),
    }
    with tempfile.TemporaryDirectory(prefix="mot-trip-reset-001-") as directory:
        directory = Path(directory)
        rollback = {}
        archives = {}
        for name in (*functions, "mot-dev-notifications"):
            current = aws("lambda", "get-function", "--function-name", name)
            archive = directory / f"rollback-{name}.zip"
            urllib.request.urlretrieve(current["Code"]["Location"], archive)
            key = f"{args.prefix}/rollback/{name}.zip"
            aws("s3api", "put-object", "--bucket", args.bucket, "--key", key,
                "--body", str(archive), "--server-side-encryption", "AES256")
            rollback[name] = (archive, current["Configuration"]["RevisionId"])

        for name, source in functions.items():
            archive = directory / f"{name}.zip"
            with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as package:
                package.writestr("index.py", source)
            archives[name] = archive

        notification_dir = directory / "notifications"
        notification_dir.mkdir()
        with zipfile.ZipFile(rollback["mot-dev-notifications"][0]) as package:
            package.extractall(notification_dir)
        for source in (ROOT / "cloud/aws/notifications").glob("*.py"):
            (notification_dir / source.name).write_bytes(source.read_bytes())
        notification_zip = directory / "mot-dev-notifications.zip"
        with zipfile.ZipFile(notification_zip, "w", zipfile.ZIP_DEFLATED) as package:
            for source in sorted(notification_dir.rglob("*")):
                if source.is_file() and "__pycache__" not in source.parts:
                    package.write(source, source.relative_to(notification_dir))
        archives["mot-dev-notifications"] = notification_zip

        updated = []
        try:
            for name, archive in archives.items():
                aws("lambda", "update-function-code", "--function-name", name,
                    "--revision-id", rollback[name][1], "--zip-file", f"fileb://{archive}")
                subprocess.run(["aws", "lambda", "wait", "function-updated-v2",
                                "--region", args.region, "--function-name", name], check=True)
                updated.append(name)
        except Exception:
            for name in reversed(updated):
                aws("lambda", "update-function-code", "--function-name", name,
                    "--zip-file", f"fileb://{rollback[name][0]}")
                subprocess.run(["aws", "lambda", "wait", "function-updated-v2",
                                "--region", args.region, "--function-name", name], check=True)
            raise
        print(json.dumps({"updated": updated, "rollbackPrefix": args.prefix}, separators=(",", ":")))


if __name__ == "__main__":
    main()
