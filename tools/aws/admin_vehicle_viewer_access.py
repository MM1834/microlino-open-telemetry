#!/usr/bin/env python3
"""Plan or apply an audited VIEWER grant/revocation for an existing portal user."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
import re
import secrets
import subprocess
import time
from typing import Any


VEHICLE_RE = re.compile(r"^[a-z0-9][a-z0-9-]{0,63}$")
SOURCE_RE = re.compile(r"^[a-z0-9][a-z0-9._-]{0,63}$")


class ViewerAccessError(RuntimeError):
    pass


class AwsCli:
    def run(self, arguments: list[str]) -> dict[str, Any]:
        completed = subprocess.run(
            ["aws", *arguments, "--output", "json"],
            check=False, capture_output=True, text=True,
        )
        if completed.returncode:
            message = completed.stderr.strip().splitlines()[-1:] or ["AWS CLI failed"]
            raise ViewerAccessError(message[0])
        return json.loads(completed.stdout or "{}")


def stack_outputs(aws: AwsCli, stack: str, region: str) -> dict[str, str]:
    payload = aws.run([
        "cloudformation", "describe-stacks", "--stack-name", stack,
        "--region", region,
    ])
    stacks = payload.get("Stacks", [])
    if len(stacks) != 1:
        raise ViewerAccessError(f"stack {stack} was not resolved uniquely")
    return {
        item["OutputKey"]: item["OutputValue"]
        for item in stacks[0].get("Outputs", [])
    }


def cognito_user(aws: AwsCli, pool: str, username: str, region: str) -> dict:
    payload = aws.run([
        "cognito-idp", "admin-get-user", "--user-pool-id", pool,
        "--username", username, "--region", region,
    ])
    return payload


def user_sub(user: dict) -> str:
    for item in user.get("UserAttributes", user.get("Attributes", [])):
        if item.get("Name") == "sub":
            return str(item.get("Value", "")).strip()
    return ""


def assignments_for_vehicle(aws: AwsCli, table: str, vehicle: str, region: str) -> list[dict]:
    payload = aws.run([
        "dynamodb", "scan", "--table-name", table,
        "--filter-expression", "vehicleId = :vehicle",
        "--expression-attribute-values", json.dumps({":vehicle": {"S": vehicle}}),
        "--consistent-read", "--region", region,
    ])
    if payload.get("LastEvaluatedKey"):
        raise ViewerAccessError("assignment scan incomplete; review required")
    return payload.get("Items", [])


def field(item: dict, name: str) -> str:
    return str(item.get(name, {}).get("S", ""))


def plan_or_apply(args, aws: AwsCli) -> dict[str, Any]:
    if not VEHICLE_RE.fullmatch(args.vehicle_id):
        raise ViewerAccessError("invalid vehicleId")
    if not SOURCE_RE.fullmatch(args.source):
        raise ViewerAccessError("invalid non-personal source reference")
    foundation = stack_outputs(aws, args.foundation_stack, args.region)
    onboarding = stack_outputs(aws, args.onboarding_stack, args.region)
    required = {
        "CognitoUserPoolId", "UserVehicleAccessTableName", "VehicleStateTableName"
    }
    if missing := sorted(required - foundation.keys()):
        raise ViewerAccessError(f"foundation outputs missing: {', '.join(missing)}")
    if "AuditTableName" not in onboarding:
        raise ViewerAccessError("onboarding audit output missing")

    user = cognito_user(
        aws, foundation["CognitoUserPoolId"], args.username, args.region
    )
    subject = user_sub(user)
    if not subject:
        raise ViewerAccessError("target Cognito user has no sub")
    items = assignments_for_vehicle(
        aws, foundation["UserVehicleAccessTableName"], args.vehicle_id, args.region
    )
    owners = [item for item in items if field(item, "status") == "ACTIVE" and field(item, "role") == "OWNER"]
    if len(owners) != 1:
        raise ViewerAccessError("vehicle must have exactly one ACTIVE OWNER")
    if field(owners[0], "userSub") == subject:
        raise ViewerAccessError("owner cannot receive VIEWER access")
    existing = next((item for item in items if field(item, "userSub") == subject), None)

    if args.action == "grant":
        if existing:
            if field(existing, "status") == "ACTIVE" and field(existing, "role") == "VIEWER":
                return {"mode": "apply" if args.apply else "plan", "action": "already-active", "vehicleId": args.vehicle_id}
            raise ViewerAccessError("target assignment exists in a non-VIEWER-active state; review required")
        planned = "grant-active-viewer"
    else:
        if not existing or field(existing, "status") != "ACTIVE" or field(existing, "role") != "VIEWER":
            raise ViewerAccessError("no ACTIVE VIEWER assignment to revoke")
        planned = "revoke-viewer"

    result = {"mode": "apply" if args.apply else "plan", "action": planned, "vehicleId": args.vehicle_id}
    if not args.apply:
        return result

    now = int(time.time())
    iso_now = datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")
    key = {"userSub": {"S": subject}, "vehicleId": {"S": args.vehicle_id}}
    if args.action == "grant":
        write = {"Put": {
            "TableName": foundation["UserVehicleAccessTableName"],
            "Item": {**key, "status": {"S": "ACTIVE"}, "role": {"S": "VIEWER"},
                     "createdAt": {"S": iso_now}, "updatedAt": {"S": iso_now},
                     "source": {"S": args.source}},
            "ConditionExpression": "attribute_not_exists(userSub) AND attribute_not_exists(vehicleId)",
        }}
        event_type = "VEHICLE_VIEWER_GRANTED"
    else:
        write = {"Update": {
            "TableName": foundation["UserVehicleAccessTableName"], "Key": key,
            "UpdateExpression": "SET #status=:revoked, updatedAt=:updated",
            "ConditionExpression": "#status=:active AND #role=:viewer",
            "ExpressionAttributeNames": {"#status": "status", "#role": "role"},
            "ExpressionAttributeValues": {":revoked": {"S": "REVOKED"}, ":active": {"S": "ACTIVE"},
                                          ":viewer": {"S": "VIEWER"}, ":updated": {"S": iso_now}},
        }}
        event_type = "VEHICLE_VIEWER_REVOKED"
    audit = {
        "entityId": {"S": f"vehicle#{args.vehicle_id}"},
        "eventKey": {"S": f"{now}#{secrets.token_urlsafe(18)}"},
        "schemaVersion": {"N": "1"}, "eventType": {"S": event_type},
        "occurredAt": {"N": str(now)}, "actorType": {"S": "ADMIN"},
        "result": {"S": "SUCCEEDED"}, "vehicleId": {"S": args.vehicle_id},
        "targetUserSub": {"S": subject}, "role": {"S": "VIEWER"},
        "source": {"S": args.source}, "ttl": {"N": str(now + args.audit_retention_days * 86400)},
    }
    aws.run([
        "dynamodb", "transact-write-items", "--transact-items", json.dumps([
            write, {"Put": {"TableName": onboarding["AuditTableName"], "Item": audit,
                            "ConditionExpression": "attribute_not_exists(entityId) AND attribute_not_exists(eventKey)"}},
        ]), "--region", args.region,
    ])
    result["action"] = "granted-active-viewer" if args.action == "grant" else "revoked-viewer"
    return result


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description=__doc__)
    result.add_argument("action", choices=("grant", "revoke"))
    result.add_argument("--username", required=True, help="Exact Cognito username; never an inferred email alias.")
    result.add_argument("--vehicle-id", required=True)
    result.add_argument("--source", required=True, help="Non-personal ticket/work-package reference.")
    result.add_argument("--foundation-stack", default="mot-aws-3-1")
    result.add_argument("--onboarding-stack", default="mot-dev-onboarding")
    result.add_argument("--region", default="eu-north-1")
    result.add_argument("--audit-retention-days", type=int, choices=(30, 90, 180, 365), default=90)
    result.add_argument("--apply", action="store_true")
    return result


def main() -> int:
    args = parser().parse_args()
    try:
        result = plan_or_apply(args, AwsCli())
    except ViewerAccessError as error:
        print(json.dumps({"ok": False, "error": str(error)}, separators=(",", ":")))
        return 2
    print(json.dumps({"ok": True, **result}, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
