"""Authenticated manual-SOC input for the vehicle-scoped ABRP bridge."""

import json
import math
import os
import time
from decimal import Decimal

import boto3


VEHICLE_ID = os.environ["VEHICLE_ID"]
ENABLED = os.environ.get("MANUAL_SOC_ENABLED", "false").lower() == "true"
PROMPT_SECONDS = int(os.environ.get("MANUAL_SOC_PROMPT_SECONDS", "43200"))
MAX_AGE_SECONDS = int(os.environ.get("MANUAL_SOC_MAX_AGE_SECONDS", "86400"))
state = boto3.resource("dynamodb").Table(os.environ["CHECKPOINT_TABLE_NAME"])
access = boto3.resource("dynamodb").Table(os.environ["ACCESS_TABLE_NAME"])


def response(status, body):
    return {
        "statusCode": status,
        "headers": {"content-type": "application/json", "cache-control": "no-store"},
        "body": json.dumps(body, separators=(",", ":")),
    }


def caller_sub(event):
    claims = (event.get("requestContext", {}).get("authorizer", {})
              .get("jwt", {}).get("claims", {}))
    return str(claims.get("sub", "")).strip()


def is_owner(user_sub):
    item = access.get_item(
        Key={"userSub": user_sub, "vehicleId": VEHICLE_ID}, ConsistentRead=True,
        ProjectionExpression="#status,#role",
        ExpressionAttributeNames={"#status": "status", "#role": "role"},
    ).get("Item", {})
    return item.get("status") == "ACTIVE" and item.get("role") == "OWNER"


def public_status(now_ms):
    item = state.get_item(
        Key={"vehicleId": VEHICLE_ID}, ConsistentRead=True
    ).get("Item", {})
    raw_entered_at = item.get("manualSocEnteredAt", 0)
    entered_at = (int(raw_entered_at)
                  if isinstance(raw_entered_at, (int, float, Decimal))
                  and not isinstance(raw_entered_at, bool) else 0)
    soc = item.get("manualSoc")
    if isinstance(soc, Decimal):
        soc = float(soc)
    return {
        "vehicleId": VEHICLE_ID,
        "enabled": ENABLED,
        "soc": soc if isinstance(soc, (int, float)) else None,
        "enteredAt": entered_at or None,
        "promptDue": ENABLED and (
            not entered_at or now_ms - entered_at >= PROMPT_SECONDS * 1000
        ),
        "validUntil": entered_at + MAX_AGE_SECONDS * 1000 if entered_at else None,
    }


def handler(event, context):
    del context
    user_sub = caller_sub(event)
    vehicle_id = (event.get("pathParameters") or {}).get("vehicleId")
    if not user_sub:
        return response(401, {"error": "unauthorized"})
    if vehicle_id != VEHICLE_ID or not is_owner(user_sub):
        return response(404, {"error": "vehicle_not_found"})
    method = event.get("requestContext", {}).get("http", {}).get("method", "GET")
    now_ms = int(time.time() * 1000)
    if method == "GET":
        return response(200, public_status(now_ms))
    if method != "PUT":
        return response(405, {"error": "method_not_allowed"})
    if not ENABLED:
        return response(403, {"error": "manual_soc_disabled"})
    try:
        body = json.loads(event.get("body") or "{}")
        raw_soc = body.get("soc")
        if isinstance(raw_soc, bool):
            raise ValueError("boolean is not a SOC")
        soc = float(raw_soc)
    except (TypeError, ValueError, json.JSONDecodeError):
        return response(400, {"error": "invalid_soc"})
    if not math.isfinite(soc) or not 0 <= soc <= 100:
        return response(400, {"error": "invalid_soc"})
    soc = round(soc, 1)
    state.update_item(
        Key={"vehicleId": VEHICLE_ID},
        UpdateExpression="SET manualSoc=:s,manualSocEnteredAt=:t,manualSocEnteredBy=:u",
        ExpressionAttributeValues={":s": Decimal(str(soc)), ":t": now_ms, ":u": user_sub},
    )
    return response(200, public_status(now_ms))
