#!/usr/bin/env python3
"""Create the narrow, rollbackable NTF-EMAIL-002 Change Set."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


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

    template = aws(
        "cloudformation", "get-template", "--stack-name", args.stack_name,
        "--template-stage", "Processed",
    )["TemplateBody"]
    if isinstance(template, str):
        template = json.loads(template)

    resources = template["Resources"]
    table = resources["PreferenceTable"]["Properties"]
    definitions = table["AttributeDefinitions"]
    if not any(item["AttributeName"] == "email" for item in definitions):
        definitions.append({"AttributeName": "email", "AttributeType": "S"})
    table["GlobalSecondaryIndexes"] = [{
        "IndexName": "user-email-index",
        "KeySchema": [
            {"AttributeName": "userSub", "KeyType": "HASH"},
            {"AttributeName": "email", "KeyType": "RANGE"},
        ],
        "Projection": {"ProjectionType": "ALL"},
    }]

    topic_pattern = {
        "Fn::Sub": (
            "arn:${AWS::Partition}:sns:${AWS::Region}:${AWS::AccountId}:"
            "${ProjectName}-${Environment}-user-notifications-*"
        )
    }
    notification_statements = resources["NotificationRole"]["Properties"]["Policies"][0][
        "PolicyDocument"
    ]["Statement"]
    publish = next(item for item in notification_statements if "sns:Publish" in item["Action"])
    publish["Resource"] = [{"Ref": "EmailTopic"}, topic_pattern]
    if not any("iot:Publish" in item["Action"] for item in notification_statements):
        notification_statements.append({
            "Effect": "Allow", "Action": ["iot:Publish"],
            "Resource": {
                "Fn::Sub": (
                    "arn:${AWS::Partition}:iot:${AWS::Region}:${AWS::AccountId}:"
                    "topic/mot/*/journey/backfill/ack/v1"
                )
            },
        })

    preference_statements = resources["PreferenceApiRole"]["Properties"]["Policies"][0][
        "PolicyDocument"
    ]["Statement"]
    preference_statements.append({
        "Effect": "Allow", "Action": ["dynamodb:Query"],
        "Resource": {"Fn::Sub": "${PreferenceTable.Arn}/index/user-email-index"},
    })
    subscribe = next(item for item in preference_statements if "sns:Subscribe" in item["Action"])
    subscribe["Resource"] = [{"Ref": "EmailTopic"}, topic_pattern]
    preference_statements.append({
        "Effect": "Allow", "Action": ["sns:CreateTopic", "sns:TagResource"],
        "Resource": topic_pattern,
    })

    code = {"S3Bucket": args.code_bucket, "S3Key": args.code_key}
    resources["NotificationFunction"]["Properties"]["Code"] = code
    resources["PreferenceApiFunction"]["Properties"]["Code"] = code
    notification_env = resources["NotificationFunction"]["Properties"]["Environment"]["Variables"]
    notification_env["VEHICLE_PROFILE_TABLE_NAME"] = "mot-dev-vehicle-profiles"
    notification_env["JOURNEY_BACKFILL_ENABLED"] = "true"
    preference_env = resources["PreferenceApiFunction"]["Properties"]["Environment"]["Variables"]
    preference_env["USER_EMAIL_TOPIC_PREFIX"] = {
        "Fn::Sub": "${ProjectName}-${Environment}-user-notifications"
    }

    stack = aws("cloudformation", "describe-stacks", "--stack-name", args.stack_name)["Stacks"][0]
    parameters = [
        f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
        for item in stack.get("Parameters", [])
    ]
    with tempfile.TemporaryDirectory(prefix="ntf-email-002-") as directory:
        path = Path(directory) / "template.json"
        path.write_text(json.dumps(template), encoding="utf-8")
        created = aws(
            "cloudformation", "create-change-set",
            "--stack-name", args.stack_name,
            "--change-set-name", args.change_set_name,
            "--change-set-type", "UPDATE",
            "--template-body", f"file://{path}",
            "--capabilities", "CAPABILITY_NAMED_IAM",
            "--description", "NTF-EMAIL-002 account-isolated email confirmation",
            "--parameters", *parameters,
        )
    print(json.dumps({"changeSetId": created["Id"]}, separators=(",", ":")))


if __name__ == "__main__":
    main()
