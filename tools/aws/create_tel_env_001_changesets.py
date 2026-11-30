#!/usr/bin/env python3
"""Create narrow, rollbackable TEL-ENV-001 Foundation and Notification change sets."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
FOUNDATION_LOCAL = ROOT / "cloud/aws/foundation/template.yaml"
ENVELOPE_CLAUSE = (
    "OR (topic(3) = 'telemetry' AND topic(4) = 'state' AND topic(5) = 'v1')"
)
NOTIFICATION_ANCHOR = "OR (topic(3) = 'journey' AND topic(4) IN"


def extract(text, start, end):
    begin = text.index(start)
    finish = text.index(end, begin)
    return text[begin:finish]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--foundation-stack", default="mot-aws-3-1")
    parser.add_argument("--notification-stack", default="mot-dev-notifications")
    parser.add_argument("--foundation-change-set", required=True)
    parser.add_argument("--notification-change-set", required=True)
    parser.add_argument("--code-bucket", required=True)
    parser.add_argument("--code-key", required=True)
    parser.add_argument(
        "--foundation-template-key",
        default="tel-env-001/foundation-20260926.yaml",
    )
    args = parser.parse_args()

    def run(*command, output="json"):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", output],
            capture_output=True, text=True,
        )
        if result.returncode:
            raise SystemExit(result.stderr.strip() or "AWS command failed")
        return result.stdout

    def aws_json(*command):
        return json.loads(run(*command) or "{}")

    def previous_parameters(stack_name):
        stack = aws_json(
            "cloudformation", "describe-stacks", "--stack-name", stack_name
        )["Stacks"][0]
        return [
            f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
            for item in stack.get("Parameters", [])
        ]

    local = FOUNDATION_LOCAL.read_text(encoding="utf-8")
    schema = extract(
        local,
        "          ENVELOPE_SIGNAL_TYPES = {\n",
        "          def is_history_candidate",
    )
    envelope_handler = extract(
        local,
        '              if topic_suffix == "telemetry/state/v1":\n',
        "              try:\n                  update_result = table.update_item",
    )

    foundation = aws_json(
        "cloudformation", "get-template", "--stack-name", args.foundation_stack,
        "--template-stage", "Original",
    )["TemplateBody"]
    if not isinstance(foundation, str):
        raise SystemExit("Foundation original template was not returned as YAML text")
    if "ENVELOPE_SIGNAL_TYPES" in foundation or 'topic_suffix == "telemetry/state/v1"' in foundation:
        raise SystemExit("Foundation envelope support is already present or partially present")
    schema_anchor = "          def is_history_candidate"
    handler_anchor = "              try:\n                  update_result = table.update_item"
    if foundation.count(schema_anchor) != 1 or foundation.count(handler_anchor) != 1:
        raise SystemExit("Foundation insertion anchors are not unique")
    foundation = foundation.replace(schema_anchor, schema + schema_anchor, 1)
    foundation = foundation.replace(handler_anchor, envelope_handler + handler_anchor, 1)

    notification = aws_json(
        "cloudformation", "get-template", "--stack-name", args.notification_stack,
        "--template-stage", "Original",
    )["TemplateBody"]
    if isinstance(notification, str):
        raise SystemExit("Notification processed template was not returned as JSON")
    resources = notification["Resources"]
    resources["NotificationFunction"]["Properties"]["Code"] = {
        "S3Bucket": args.code_bucket,
        "S3Key": args.code_key,
    }
    sql = resources["NotificationRule"]["Properties"]["TopicRulePayload"]["Sql"]
    if ENVELOPE_CLAUSE not in sql:
        if sql.count(NOTIFICATION_ANCHOR) != 1:
            raise SystemExit("Notification Rule insertion anchor is not unique")
        sql = sql.replace(
            NOTIFICATION_ANCHOR,
            f"{ENVELOPE_CLAUSE}\n{NOTIFICATION_ANCHOR}",
            1,
        )
    resources["NotificationRule"]["Properties"]["TopicRulePayload"]["Sql"] = sql

    with tempfile.TemporaryDirectory(prefix="mot-tel-env-001-") as directory:
        directory = Path(directory)
        foundation_path = directory / "foundation.yaml"
        notification_path = directory / "notification.json"
        foundation_path.write_text(foundation, encoding="utf-8")
        notification_path.write_text(json.dumps(notification), encoding="utf-8")
        aws_json(
            "s3api", "put-object",
            "--bucket", args.code_bucket,
            "--key", args.foundation_template_key,
            "--body", str(foundation_path),
            "--server-side-encryption", "AES256",
        )
        foundation_result = aws_json(
            "cloudformation", "create-change-set",
            "--stack-name", args.foundation_stack,
            "--change-set-name", args.foundation_change_set,
            "--change-set-type", "UPDATE",
            "--template-url", (
                f"https://{args.code_bucket}.s3.{args.region}.amazonaws.com/"
                f"{args.foundation_template_key}"
            ),
            "--capabilities", "CAPABILITY_NAMED_IAM",
            "--description", "TEL-ENV-001 exact StateIngest envelope support",
            "--parameters", *previous_parameters(args.foundation_stack),
        )
        notification_result = aws_json(
            "cloudformation", "create-change-set",
            "--stack-name", args.notification_stack,
            "--change-set-name", args.notification_change_set,
            "--change-set-type", "UPDATE",
            "--template-body", f"file://{notification_path}",
            "--capabilities", "CAPABILITY_NAMED_IAM",
            "--description", "TEL-ENV-001 Notification envelope support",
            "--parameters", *previous_parameters(args.notification_stack),
        )
    print(json.dumps({
        "foundationChangeSetId": foundation_result["Id"],
        "notificationChangeSetId": notification_result["Id"],
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
