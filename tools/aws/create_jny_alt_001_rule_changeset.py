#!/usr/bin/env python3
"""Create an exact NotificationRule-only change set for JNY-ALT-001."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


ALTITUDE_CLAUSE = "OR (topic(3) = 'location' AND topic(4) = 'altitude_m')"
ANCHOR = "OR (topic(3) = 'status' AND topic(4) = 'online')"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--stack-name", default="mot-dev-notifications")
    parser.add_argument(
        "--change-set-name", default="jny-alt-001-rule-20260915"
    )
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
    payload = deployed["Resources"]["NotificationRule"]["Properties"]["TopicRulePayload"]
    sql = payload["Sql"]
    if ALTITUDE_CLAUSE in sql:
        print(json.dumps({"ok": True, "changed": False, "reason": "already_deployed"}))
        return
    if sql.count(ANCHOR) != 1:
        raise SystemExit("deployed NotificationRule SQL anchor not found exactly once")
    payload["Sql"] = sql.replace(ANCHOR, f"{ALTITUDE_CLAUSE}\n{ANCHOR}")

    stack = aws(
        "cloudformation", "describe-stacks", "--stack-name", args.stack_name,
    )["Stacks"][0]
    parameter_args = [
        f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
        for item in stack.get("Parameters", [])
    ]
    with tempfile.TemporaryDirectory(prefix="mot-jny-alt-001-") as directory:
        template = Path(directory) / "template.json"
        template.write_text(json.dumps(deployed), encoding="utf-8")
        result = aws(
            "cloudformation", "create-change-set",
            "--stack-name", args.stack_name,
            "--change-set-name", args.change_set_name,
            "--change-set-type", "UPDATE",
            "--template-body", f"file://{template}",
            "--capabilities", "CAPABILITY_NAMED_IAM",
            "--description", "JNY-ALT-001 exact altitude topic filter",
            "--parameters", *parameter_args,
        )
    print(json.dumps({
        "ok": True, "changed": True, "changeSetId": result["Id"],
        "changeSetName": args.change_set_name,
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
