#!/usr/bin/env python3
"""Create a narrow, default-off JNY-OFFLINE-001 Notification change set."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


BACKFILL_CLAUSE = (
    "OR (topic(3) = 'journey' AND topic(4) = 'backfill' AND topic(5) = 'v1')"
)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--stack-name", default="mot-dev-notifications")
    parser.add_argument("--change-set-name", required=True)
    parser.add_argument("--code-bucket", required=True)
    parser.add_argument("--code-key", required=True)
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    deployed = aws(
        "cloudformation", "get-template", "--stack-name", args.stack_name,
        "--template-stage", "Processed",
    )["TemplateBody"]
    if isinstance(deployed, str):
        deployed = json.loads(deployed)

    deployed.setdefault("Parameters", {})["JourneyBackfillEnabled"] = {
        "Type": "String", "Default": "false",
        "AllowedValues": ["true", "false"],
        "Description": "Global fail-closed switch for offline journey replay.",
    }
    notification = deployed["Resources"]["NotificationFunction"]["Properties"]
    notification["Code"] = {"S3Bucket": args.code_bucket, "S3Key": args.code_key}
    notification["Environment"]["Variables"]["JOURNEY_BACKFILL_ENABLED"] = {
        "Ref": "JourneyBackfillEnabled"
    }

    statements = deployed["Resources"]["NotificationRole"]["Properties"][
        "Policies"
    ][0]["PolicyDocument"]["Statement"]
    ack_resource = {
        "Fn::Sub": (
            "arn:${AWS::Partition}:iot:${AWS::Region}:${AWS::AccountId}:"
            "topic/mot/*/journey/backfill/ack/v1"
        )
    }
    if not any(statement.get("Action") == ["iot:Publish"] for statement in statements):
        statements.append({
            "Effect": "Allow", "Action": ["iot:Publish"],
            "Resource": ack_resource,
        })

    payload = deployed["Resources"]["NotificationRule"]["Properties"][
        "TopicRulePayload"
    ]
    sql = payload["Sql"]
    if "FROM 'mot/+/+/+'" not in sql:
        raise SystemExit("deployed NotificationRule source filter is unexpected")
    sql = sql.replace("FROM 'mot/+/+/+'", "FROM 'mot/+/#'", 1)
    if BACKFILL_CLAUSE not in sql:
        sql = f"{sql}\n{BACKFILL_CLAUSE}"
    payload["Sql"] = sql

    stack = aws(
        "cloudformation", "describe-stacks", "--stack-name", args.stack_name
    )["Stacks"][0]
    parameters = [
        f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
        for item in stack.get("Parameters", [])
    ]
    parameters.append("ParameterKey=JourneyBackfillEnabled,ParameterValue=false")

    with tempfile.TemporaryDirectory(prefix="mot-jny-offline-001-") as directory:
        template = Path(directory) / "template.json"
        template.write_text(json.dumps(deployed), encoding="utf-8")
        result = aws(
            "cloudformation", "create-change-set",
            "--stack-name", args.stack_name,
            "--change-set-name", args.change_set_name,
            "--change-set-type", "UPDATE",
            "--template-body", f"file://{template}",
            "--capabilities", "CAPABILITY_NAMED_IAM",
            "--description", "JNY-OFFLINE-001 default-off AWS ingest foundation",
            "--parameters", *parameters,
        )
    print(json.dumps({
        "ok": True, "changeSetId": result["Id"],
        "changeSetName": args.change_set_name,
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
