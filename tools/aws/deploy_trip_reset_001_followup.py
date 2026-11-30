#!/usr/bin/env python3
"""Deploy the TRIP-RESET-001 offline follow-up with rollback artifacts."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]
FUNCTION = "mot-dev-notifications"
RULE = "mot_dev_notifications"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--bucket", default="mot-dev-artifacts-002581114110-eu-north-1")
    parser.add_argument("--prefix", default="trip-reset-001/20261104-followup")
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    with tempfile.TemporaryDirectory(prefix="mot-trip-reset-followup-") as temp:
        temp = Path(temp)
        current = aws("lambda", "get-function", "--function-name", FUNCTION)
        rollback_zip = temp / "rollback-notifications.zip"
        urllib.request.urlretrieve(current["Code"]["Location"], rollback_zip)
        rollback_rule = aws("iot", "get-topic-rule", "--rule-name", RULE)["rule"]
        rollback_rule_path = temp / "rollback-topic-rule.json"
        rollback_rule_path.write_text(
            json.dumps(rollback_rule, indent=2, default=str), encoding="utf-8"
        )
        for path, key in (
            (rollback_zip, f"{args.prefix}/rollback/{FUNCTION}.zip"),
            (rollback_rule_path, f"{args.prefix}/rollback/{RULE}.json"),
        ):
            aws("s3api", "put-object", "--bucket", args.bucket, "--key", key,
                "--body", str(path), "--server-side-encryption", "AES256")

        source_dir = temp / "notifications"
        source_dir.mkdir()
        with zipfile.ZipFile(rollback_zip) as package:
            package.extractall(source_dir)
        for source in (ROOT / "cloud/aws/notifications").glob("*.py"):
            (source_dir / source.name).write_bytes(source.read_bytes())
        release_zip = temp / "notifications.zip"
        with zipfile.ZipFile(release_zip, "w", zipfile.ZIP_DEFLATED) as package:
            for source in sorted(source_dir.rglob("*")):
                if source.is_file() and "__pycache__" not in source.parts:
                    package.write(source, source.relative_to(source_dir))

        rule_payload = {
            key: value for key, value in rollback_rule.items()
            if key in {"sql", "description", "actions", "ruleDisabled",
                       "awsIotSqlVersion", "errorAction"}
        }
        history_clause = (
            " OR (topic(3) = 'history' AND topic(4) = 'backfill' "
            "AND topic(5) = 'v1')"
        )
        if "topic(3) = 'history'" not in rule_payload["sql"]:
            rule_payload["sql"] += history_clause
        payload_path = temp / "topic-rule.json"
        payload_path.write_text(json.dumps(rule_payload), encoding="utf-8")

        updated_lambda = False
        try:
            aws("lambda", "update-function-code", "--function-name", FUNCTION,
                "--revision-id", current["Configuration"]["RevisionId"],
                "--zip-file", f"fileb://{release_zip}")
            subprocess.run([
                "aws", "lambda", "wait", "function-updated-v2", "--region", args.region,
                "--function-name", FUNCTION,
            ], check=True)
            updated_lambda = True
            aws("iot", "replace-topic-rule", "--rule-name", RULE,
                "--topic-rule-payload", f"file://{payload_path}")
        except Exception:
            if updated_lambda:
                aws("lambda", "update-function-code", "--function-name", FUNCTION,
                    "--zip-file", f"fileb://{rollback_zip}")
                subprocess.run([
                    "aws", "lambda", "wait", "function-updated-v2", "--region", args.region,
                    "--function-name", FUNCTION,
                ], check=True)
            raise
        print(json.dumps({
            "updated": [FUNCTION, RULE], "rollbackPrefix": args.prefix,
        }, separators=(",", ":")))


if __name__ == "__main__":
    main()
