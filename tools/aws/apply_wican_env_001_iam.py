#!/usr/bin/env python3
"""Add only SessionTable UpdateItem to Notification runtime IAM, with S3 rollback."""

import json
from pathlib import Path
import subprocess
import tempfile


REGION = "eu-north-1"
ROLE = "mot-dev-notifications-NotificationRole-ZxFKD1sLN8NS"
POLICY = "notification-runtime"
SESSION_ARN = "arn:aws:dynamodb:eu-north-1:002581114110:table/mot-dev-notification-sessions"
BUCKET = "mot-dev-artifacts-002581114110-eu-north-1"
ROLLBACK_KEY = "wican-env-001/rollback/20260926/notification-runtime-policy.json"


def aws(*command):
    result = subprocess.run(
        ["aws", *command, "--region", REGION, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def main():
    current = aws(
        "iam", "get-role-policy", "--role-name", ROLE, "--policy-name", POLICY
    )["PolicyDocument"]
    candidate = json.loads(json.dumps(current))
    matches = [
        statement for statement in candidate.get("Statement", [])
        if statement.get("Resource") == SESSION_ARN and statement.get("Effect") == "Allow"
    ]
    if len(matches) != 1:
        raise RuntimeError("SessionTable policy statement is not unique")
    actions = matches[0].get("Action", [])
    if isinstance(actions, str):
        actions = [actions]
    if "dynamodb:UpdateItem" in actions:
        print(json.dumps({"changed": False, "reason": "already_present"}))
        return
    actions.append("dynamodb:UpdateItem")
    matches[0]["Action"] = actions

    with tempfile.TemporaryDirectory(prefix="mot-wican-env-iam-") as directory:
        directory = Path(directory)
        rollback_path = directory / "notification-runtime-policy.json"
        rollback_path.write_text(json.dumps(current, indent=2), encoding="utf-8")
        uploaded = aws(
            "s3api", "put-object", "--bucket", BUCKET, "--key", ROLLBACK_KEY,
            "--body", str(rollback_path), "--server-side-encryption", "AES256",
        )
        candidate_path = directory / "candidate.json"
        candidate_path.write_text(json.dumps(candidate), encoding="utf-8")
        aws(
            "iam", "put-role-policy", "--role-name", ROLE, "--policy-name", POLICY,
            "--policy-document", f"file://{candidate_path}",
        )
    applied = aws(
        "iam", "get-role-policy", "--role-name", ROLE, "--policy-name", POLICY
    )["PolicyDocument"]
    applied_matches = [
        statement for statement in applied.get("Statement", [])
        if statement.get("Resource") == SESSION_ARN
    ]
    if len(applied_matches) != 1 or "dynamodb:UpdateItem" not in applied_matches[0].get("Action", []):
        raise RuntimeError("SessionTable UpdateItem permission was not applied")
    print(json.dumps({
        "changed": True,
        "rollbackKey": ROLLBACK_KEY,
        "rollbackVersionId": uploaded.get("VersionId"),
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
