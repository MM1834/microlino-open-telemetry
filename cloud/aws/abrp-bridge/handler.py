"""Relay fresh SOC from one MOT VehicleState record set to ABRP telemetry v2."""

from __future__ import annotations

import json
import math
import os
from datetime import datetime, timezone
from decimal import Decimal
from urllib import error, request

import boto3


VEHICLE_ID = os.environ["VEHICLE_ID"]
STATE_TABLE_NAME = os.environ["STATE_TABLE_NAME"]
CHECKPOINT_TABLE_NAME = os.environ["CHECKPOINT_TABLE_NAME"]
SECRET_ARN = os.environ["ABRP_SECRET_ARN"]
MAX_AGE_SECONDS = int(os.environ.get("MAX_SOC_AGE_SECONDS", "300"))
MANUAL_SOC_ENABLED = os.environ.get("MANUAL_SOC_ENABLED", "false").lower() == "true"
MANUAL_SOC_MAX_AGE_SECONDS = int(os.environ.get("MANUAL_SOC_MAX_AGE_SECONDS", "86400"))
ABRP_URL = "https://api.iternio.com/2/app/tlm"
SOC_SUFFIXES = ("display/soc", "bms/soc_display", "bms/standard_soc")
CHARGING_SUFFIX = "charging/is_charging"
PLUGGED_SUFFIX = "charging/plugged"
POWER_SUFFIXES = (
    ("bms/vehicle_power_w", 1.0),
    ("charging/power_signed", 100.0),
)

dynamodb = boto3.resource("dynamodb")
state_table = dynamodb.Table(STATE_TABLE_NAME)
checkpoint_table = dynamodb.Table(CHECKPOINT_TABLE_NAME)
secrets = boto3.client("secretsmanager")


class BridgeError(RuntimeError):
    """A bounded, non-secret bridge failure."""


def _finite_number(value):
    if isinstance(value, bool) or not isinstance(value, (int, float, Decimal)):
        return None
    numeric = float(value)
    if not math.isfinite(numeric):
        return None
    return numeric


def _number(value):
    numeric = _finite_number(value)
    if numeric is None or not 0.0 <= numeric <= 100.0:
        return None
    return numeric


def _read_soc():
    candidates = []
    for priority, suffix in enumerate(SOC_SUFFIXES):
        response = state_table.get_item(
            Key={"vehicleId": VEHICLE_ID, "topicSuffix": suffix},
            ConsistentRead=True,
        )
        item = response.get("Item")
        if not isinstance(item, dict):
            continue
        soc = _number(item.get("value"))
        received_at = item.get("receivedAt")
        if (soc is None or isinstance(received_at, bool)
                or not isinstance(received_at, (int, float, Decimal))):
            continue
        candidates.append((int(received_at), -priority, soc, suffix))
    if not candidates:
        raise BridgeError("no valid SOC source")
    received_at, _, soc, suffix = max(candidates)
    return soc, received_at, suffix


def _read_boolean(suffix):
    response = state_table.get_item(
        Key={"vehicleId": VEHICLE_ID, "topicSuffix": suffix},
        ConsistentRead=True,
    )
    item = response.get("Item")
    if not isinstance(item, dict) or not isinstance(item.get("value"), bool):
        raise BridgeError(f"no valid {suffix} source")
    received_at = item.get("receivedAt")
    if (isinstance(received_at, bool)
            or not isinstance(received_at, (int, float, Decimal))):
        raise BridgeError(f"no valid {suffix} timestamp")
    return item["value"], int(received_at)


def _charging_state():
    charging, charging_at = _read_boolean(CHARGING_SUFFIX)
    plugged, plugged_at = _read_boolean(PLUGGED_SUFFIX)
    if charging:
        state = "CHARGING_UNKNOWN"
    elif plugged:
        state = "PLUGGED_IN"
    else:
        state = "NOT_CHARGING"
    return state, max(charging_at, plugged_at)


def _read_power_w():
    candidates = []
    for priority, (suffix, scale) in enumerate(POWER_SUFFIXES):
        response = state_table.get_item(
            Key={"vehicleId": VEHICLE_ID, "topicSuffix": suffix},
            ConsistentRead=True,
        )
        item = response.get("Item")
        if not isinstance(item, dict):
            continue
        value = _finite_number(item.get("value"))
        received_at = item.get("receivedAt")
        if (value is None or isinstance(received_at, bool)
                or not isinstance(received_at, (int, float, Decimal))):
            continue
        candidates.append((int(received_at), -priority, value * scale, suffix))
    if not candidates:
        raise BridgeError("no valid power source")
    received_at, _, power_w, suffix = max(candidates)
    return power_w, received_at, suffix


def _credentials():
    response = secrets.get_secret_value(SecretId=SECRET_ARN)
    try:
        value = json.loads(response["SecretString"])
    except (KeyError, TypeError, json.JSONDecodeError) as failure:
        raise BridgeError("ABRP secret is not valid JSON") from failure
    api_key = value.get("apiKey")
    token = value.get("tlmToken")
    if not isinstance(api_key, str) or not api_key or not isinstance(token, str) or not token:
        raise BridgeError("ABRP secret requires apiKey and tlmToken")
    return api_key, token


def _iso_timestamp(received_at):
    return datetime.fromtimestamp(
        received_at / 1000, timezone.utc
    ).isoformat().replace("+00:00", "Z")


def _send(api_key, token, soc, soc_received_at, charging_state=None,
          charging_received_at=None, power_w=None, power_received_at=None):
    point = {
        "provider": "APP_OBD",
        "soc": {
            "time": _iso_timestamp(soc_received_at),
            "frac": round(soc / 100.0, 4),
        },
    }
    if charging_state is not None:
        point["chargingState"] = {
            "time": _iso_timestamp(charging_received_at),
            "state": charging_state,
        }
    if power_w is not None:
        point["power"] = {
            "time": _iso_timestamp(power_received_at),
            "w": round(power_w),
        }
    body = json.dumps([point], separators=(",", ":")).encode("utf-8")
    outgoing = request.Request(
        ABRP_URL,
        data=body,
        headers={
            "Content-Type": "application/json",
            "X-API-KEY": api_key,
            "X-TLM-TOKEN": token,
            "User-Agent": "MOT-AWS-ABRP-Bridge/1",
        },
        method="POST",
    )
    try:
        with request.urlopen(outgoing, timeout=10) as response:
            response.read(4096)
            status = response.status
    except error.HTTPError as failure:
        failure.read(4096)
        raise BridgeError(f"ABRP HTTP {failure.code}") from failure
    except (error.URLError, TimeoutError, OSError) as failure:
        raise BridgeError("ABRP unavailable") from failure
    if not 200 <= status < 300:
        raise BridgeError(f"ABRP HTTP {status}")
    return status


def handler(event, context):
    del event, context
    now_ms = int(datetime.now(timezone.utc).timestamp() * 1000)
    checkpoint = checkpoint_table.get_item(
        Key={"vehicleId": VEHICLE_ID}, ConsistentRead=True
    ).get("Item", {})
    if MANUAL_SOC_ENABLED:
        manual_soc = _number(checkpoint.get("manualSoc"))
        entered_at = checkpoint.get("manualSocEnteredAt")
        if manual_soc is None or not isinstance(entered_at, (int, float, Decimal)):
            return {"status": "skipped", "reason": "manual_soc_missing", "vehicleId": VEHICLE_ID}
        entered_at = int(entered_at)
        age_ms = now_ms - entered_at
        if age_ms < -60_000 or age_ms > MANUAL_SOC_MAX_AGE_SECONDS * 1000:
            return {"status": "skipped", "reason": "stale_manual_soc", "vehicleId": VEHICLE_ID}
        if entered_at <= int(checkpoint.get("lastSourceReceivedAt", 0)):
            return {"status": "skipped", "reason": "unchanged", "vehicleId": VEHICLE_ID}
        api_key, token = _credentials()
        status = _send(api_key, token, manual_soc, entered_at)
        checkpoint_table.update_item(
            Key={"vehicleId": VEHICLE_ID},
            UpdateExpression=(
                "SET lastSourceReceivedAt=:r,lastSuccessAt=:n,lastSoc=:s,"
                "#source=:src,httpStatus=:h"
            ),
            ExpressionAttributeNames={"#source": "source"},
            ExpressionAttributeValues={
                ":r": entered_at, ":n": now_ms, ":s": str(manual_soc),
                ":src": "manual/portal", ":h": status,
            },
        )
        return {
            "status": "sent", "vehicleId": VEHICLE_ID,
            "source": "manual/portal", "sourceReceivedAt": entered_at,
            "httpStatus": status,
        }

    soc, soc_received_at, suffix = _read_soc()
    charging_state, charging_received_at = _charging_state()
    power_w, power_received_at, power_source = _read_power_w()
    for signal, received_at in (
        ("soc", soc_received_at), ("charging_state", charging_received_at),
        ("power", power_received_at),
    ):
        age_ms = now_ms - received_at
        if age_ms < -60_000 or age_ms > MAX_AGE_SECONDS * 1000:
            return {
                "status": "skipped", "reason": f"stale_{signal}",
                "vehicleId": VEHICLE_ID,
            }

    observation_at = max(soc_received_at, charging_received_at, power_received_at)

    if observation_at <= int(checkpoint.get("lastSourceReceivedAt", 0)):
        return {"status": "skipped", "reason": "unchanged", "vehicleId": VEHICLE_ID}

    api_key, token = _credentials()
    status = _send(
        api_key, token, soc, soc_received_at, charging_state,
        charging_received_at, power_w, power_received_at
    )
    checkpoint_table.put_item(Item={
        "vehicleId": VEHICLE_ID,
        "lastSourceReceivedAt": observation_at,
        "lastSuccessAt": now_ms,
        "lastSoc": str(soc),
        "lastChargingState": charging_state,
        "lastPowerW": str(power_w),
        "powerSource": power_source,
        "source": suffix,
        "httpStatus": status,
    })
    return {
        "status": "sent",
        "vehicleId": VEHICLE_ID,
        "source": suffix,
        "sourceReceivedAt": observation_at,
        "chargingState": charging_state,
        "powerW": power_w,
        "httpStatus": status,
    }
