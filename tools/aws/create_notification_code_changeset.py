#!/usr/bin/env python3
"""Create a narrow Notification Lambda code-only CloudFormation change set."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def aws(region, *args):
    result = subprocess.run(
        ["aws", *args, "--region", region, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--stack-name", default="mot-dev-notifications")
    parser.add_argument("--change-set-name", required=True)
    parser.add_argument("--code-bucket", required=True)
    parser.add_argument("--code-key", required=True)
    parser.add_argument("--description", required=True)
    args = parser.parse_args()

    body = aws(
        args.region, "cloudformation", "get-template",
        "--stack-name", args.stack_name, "--template-stage", "Processed",
    )["TemplateBody"]
    template = json.loads(body) if isinstance(body, str) else body
    template["Resources"]["NotificationFunction"]["Properties"]["Code"] = {
        "S3Bucket": args.code_bucket,
        "S3Key": args.code_key,
    }
    stack = aws(
        args.region, "cloudformation", "describe-stacks",
        "--stack-name", args.stack_name,
    )["Stacks"][0]
    parameters = [
        f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
        for item in stack.get("Parameters", [])
    ]
    with tempfile.TemporaryDirectory(prefix="mot-notification-code-") as directory:
        path = Path(directory) / "template.json"
        path.write_text(json.dumps(template), encoding="utf-8")
        result = aws(
            args.region, "cloudformation", "create-change-set",
            "--stack-name", args.stack_name,
            "--change-set-name", args.change_set_name,
            "--change-set-type", "UPDATE",
            "--template-body", f"file://{path}",
            "--capabilities", "CAPABILITY_NAMED_IAM",
            "--description", args.description,
            "--parameters", *parameters,
        )
    print(json.dumps({"changeSetId": result["Id"]}, separators=(",", ":")))


if __name__ == "__main__":
    main()
