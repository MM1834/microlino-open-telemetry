#!/usr/bin/env python3
"""Create narrow OFFLINE-ACT-001 changesets from deployed stack templates."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
ACK_SUFFIX = "topic/mot/*/charge/backfill/ack/v1"
RULE_CLAUSE = "OR (topic(3) = 'charge' AND topic(4) = 'backfill' AND topic(5) = 'v1')"
STATE_CLAUSE = "OR (topic(3) = 'telemetry' AND topic(4) = 'state' AND topic(5) = 'v1')"


def aws(region, *args):
    result = subprocess.run(
        ["aws", *args, "--region", region, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def deployed_template(region, stack_name):
    body = aws(
        region, "cloudformation", "get-template", "--stack-name", stack_name,
        "--template-stage", "Processed",
    )["TemplateBody"]
    if not isinstance(body, str):
        return body
    try:
        return json.loads(body)
    except json.JSONDecodeError:
        return body


def previous_parameters(region, stack_name):
    stack = aws(region, "cloudformation", "describe-stacks", "--stack-name", stack_name)["Stacks"][0]
    return [
        f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
        for item in stack.get("Parameters", [])
    ]


def local_vehicle_api_code():
    lines = (ROOT / "cloud/aws/foundation/template.yaml").read_text(encoding="utf-8").splitlines(True)
    resource = lines.index("  VehicleApiFunction:\n")
    start = next(
        index + 1 for index in range(resource, len(lines))
        if lines[index] == "        ZipFile: |\n"
    )
    end = next(
        index for index in range(start, len(lines))
        if lines[index].strip() and len(lines[index]) - len(lines[index].lstrip(" ")) <= 6
    )
    code_lines = lines[start:end]
    if not code_lines or any(line.strip() and not line.startswith("          ") for line in code_lines):
        raise SystemExit("could not isolate VehicleApiFunction ZipFile")
    return "".join(line[10:] if line.strip() else "\n" for line in code_lines)


def replace_vehicle_api_code(template, code):
    lines = template.splitlines(True)
    resource = lines.index("  VehicleApiFunction:\n")
    marker = next(
        index for index in range(resource, len(lines))
        if lines[index] == "        ZipFile: |\n"
    )
    end = next(
        index for index in range(marker + 1, len(lines))
        if lines[index].strip() and len(lines[index]) - len(lines[index].lstrip(" ")) <= 6
    )
    indented = [f"          {line}" if line.strip() else "\n" for line in code.splitlines(True)]
    return "".join(lines[: marker + 1] + indented + lines[end:])


def create(region, stack_name, name, description, template, template_bucket=None):
    with tempfile.TemporaryDirectory(prefix="mot-offline-act-001-") as directory:
        path = Path(directory) / "template.json"
        path.write_text(template if isinstance(template, str) else json.dumps(template), encoding="utf-8")
        template_args = ["--template-body", f"file://{path}"]
        if path.stat().st_size > 50000:
            if not template_bucket:
                raise SystemExit("large template requires template bucket")
            key = f"deployments/offline-act-001/{name}.yaml"
            subprocess.run(
                ["aws", "s3", "cp", str(path), f"s3://{template_bucket}/{key}", "--region", region],
                check=True,
            )
            template_args = ["--template-url", f"https://{template_bucket}.s3.{region}.amazonaws.com/{key}"]
        return aws(
            region, "cloudformation", "create-change-set",
            "--stack-name", stack_name, "--change-set-name", name,
            "--change-set-type", "UPDATE", *template_args,
            "--capabilities", "CAPABILITY_NAMED_IAM", "--description", description,
            "--parameters", *previous_parameters(region, stack_name),
        )["Id"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--code-bucket", required=True)
    parser.add_argument("--code-key", required=True)
    parser.add_argument("--suffix", required=True)
    parser.add_argument("--only", choices=("notifications", "foundation"))
    args = parser.parse_args()

    notifications = deployed_template(args.region, "mot-dev-notifications")
    resources = notifications["Resources"]
    resources["NotificationFunction"]["Properties"]["Code"] = {
        "S3Bucket": args.code_bucket, "S3Key": args.code_key,
    }
    statements = resources["NotificationRole"]["Properties"]["Policies"][0]["PolicyDocument"]["Statement"]
    session_statement = next(item for item in statements if item.get("Resource") == {"Fn::GetAtt": ["SessionTable", "Arn"]})
    for action in ("dynamodb:GetItem", "dynamodb:PutItem", "dynamodb:UpdateItem", "dynamodb:Scan"):
        if action not in session_statement["Action"]:
            session_statement["Action"].append(action)
    event_statement = next(item for item in statements if item.get("Resource") == {"Fn::GetAtt": ["EventTable", "Arn"]})
    if "dynamodb:GetItem" not in event_statement["Action"]:
        event_statement["Action"].append("dynamodb:GetItem")
    profile_resource = {"Fn::GetAtt": ["VehicleProfileTable", "Arn"]}
    if not any(item.get("Resource") == profile_resource for item in statements):
        statements.append({"Effect": "Allow", "Action": ["dynamodb:GetItem"], "Resource": profile_resource})
    ack = {"Fn::Sub": f"arn:${{AWS::Partition}}:iot:${{AWS::Region}}:${{AWS::AccountId}}:{ACK_SUFFIX}"}
    publish = next((item for item in statements if item.get("Action") == ["iot:Publish"]), None)
    if publish is None:
        statements.append({"Effect": "Allow", "Action": ["iot:Publish"], "Resource": [ack]})
    else:
        publish_resources = publish.setdefault("Resource", [])
        if not isinstance(publish_resources, list):
            publish_resources = publish["Resource"] = [publish_resources]
        if ack not in publish_resources:
            publish_resources.append(ack)
    payload = resources["NotificationRule"]["Properties"]["TopicRulePayload"]
    if "FROM 'mot/+/+/+'" in payload["Sql"]:
        payload["Sql"] = payload["Sql"].replace("FROM 'mot/+/+/+'", "FROM 'mot/+/#'", 1)
    elif "FROM 'mot/+/#'" not in payload["Sql"]:
        raise SystemExit("unexpected deployed NotificationRule source filter")
    if RULE_CLAUSE not in payload["Sql"]:
        payload["Sql"] = f"{payload['Sql']} {RULE_CLAUSE}"
    if STATE_CLAUSE not in payload["Sql"]:
        payload["Sql"] = f"{payload['Sql']} {STATE_CLAUSE}"

    foundation = deployed_template(args.region, "mot-aws-3-1")
    if not isinstance(foundation, str):
        foundation["Resources"]["VehicleApiFunction"]["Properties"]["Code"] = {
            "ZipFile": local_vehicle_api_code()
        }
    else:
        foundation = replace_vehicle_api_code(foundation, local_vehicle_api_code())

    result = {}
    if args.only != "foundation":
        result["notifications"] = create(
            args.region, "mot-dev-notifications", f"offline-act-001-notifications-{args.suffix}",
            "OFFLINE-ACT-001 reconnect reconciliation and charge backfill", notifications,
        )
    if args.only != "notifications":
        result["foundation"] = create(
            args.region, "mot-aws-3-1", f"offline-act-001-vehicle-api-{args.suffix}",
            "OFFLINE-ACT-001 inferred charge API presentation", foundation, args.code_bucket,
        )
    print(json.dumps(result, separators=(",", ":")))


if __name__ == "__main__":
    main()
