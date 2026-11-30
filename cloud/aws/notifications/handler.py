"""NTF-001 telemetry consumer and SNS dispatcher."""

import base64
import hashlib
import json
import os
import random
import re
import time
from dataclasses import asdict, fields, replace
from datetime import datetime, time as datetime_time, timedelta, timezone
from decimal import Decimal
from zoneinfo import ZoneInfo

import boto3
from boto3.dynamodb.conditions import Key
from botocore.exceptions import ClientError

from notification_state import (
    CHARGING_STOP_DELAY_MS, ChargingSessionState, apply_update,
    charging_stop_due, crossed_threshold,
)
from charging_summary_state import (
    SUMMARY_DELAY_MS, ChargingSummaryState, apply as apply_charging_summary,
    complete as complete_charging_summary,
    delayed_due as charging_summary_due, is_minimal_top_up,
)
from charging_display_state import (
    ChargingDisplayState, apply as apply_charging_display,
    attach_capacity as attach_charging_display_capacity,
    apply_backfilled_charge, apply_backfilled_journey, reconcile_offline_snapshot,
)
from drive_since_charge_state import (
    DriveSinceChargeState, accumulate as accumulate_drive_since_charge,
    measurement_from_journey,
)
from drive_since_trip_reset_state import (
    TripResetState, apply as apply_trip_reset,
    apply_backfill as apply_trip_reset_backfill,
    distance_km as trip_distance_km,
)
from daily_summary import aggregate as aggregate_daily
from daily_summary import has_activity as daily_has_activity
from daily_summary import recent_movement as daily_recent_movement
from daily_summary import report_window
from email_templates import (
    charging_stop as charging_stop_email,
    charging_summary as charging_summary_email,
    daily_correction as daily_correction_email,
    daily_summary as daily_summary_email,
    journey_summary as journey_summary_email,
    sms_supply_undervoltage,
    sms_supply_overvoltage,
    sms_tyre_pressure_alarm,
    sms_charging_stop,
    sms_soc_target,
    soc_target as soc_target_email,
    supply_undervoltage as supply_undervoltage_email,
    supply_overvoltage as supply_overvoltage_email,
    tyre_pressure_alarm as tyre_pressure_alarm_email,
)
from journey_state import (
    MIN_DISTANCE_KM, STOP_DELAY_MS, JourneyState, JourneySummary, apply_inactivity_timeout,
    apply_journey_update, clear_journey, summarize_journey,
)


dynamodb = boto3.resource("dynamodb")
preferences = dynamodb.Table(os.environ["PREFERENCE_TABLE_NAME"])
sessions = dynamodb.Table(os.environ["SESSION_TABLE_NAME"])
events = dynamodb.Table(os.environ["EVENT_TABLE_NAME"])
vehicle_profiles = dynamodb.Table(os.environ.get("VEHICLE_PROFILE_TABLE_NAME", "disabled"))
sms_approvals = dynamodb.Table(os.environ.get("SMS_APPROVAL_TABLE_NAME", "disabled"))
sms_destinations = dynamodb.Table(os.environ.get("SMS_DESTINATION_TABLE_NAME", "disabled"))
sms_rate = dynamodb.Table(os.environ.get("SMS_RATE_TABLE_NAME", "disabled"))
sns = boto3.client("sns")
sqs = boto3.client("sqs")
sms_voice = boto3.client("pinpoint-sms-voice-v2")
cloudwatch = boto3.client("cloudwatch")
iot_data = boto3.client("iot-data")
email_topic_arn = os.environ["EMAIL_TOPIC_ARN"]
charging_stop_queue_url = os.environ.get("CHARGING_STOP_QUEUE_URL", "")
event_retention_days = min(31, max(1, int(os.environ.get("EVENT_RETENTION_DAYS", "31"))))
CHARGING_STOP_DELAY_SECONDS = CHARGING_STOP_DELAY_MS // 1000
CHARGING_SUMMARY_DELAY_SECONDS = SUMMARY_DELAY_MS // 1000
SMS_PHONE = re.compile(r"^\+(41|49)[1-9][0-9]{7,11}$")
sms_delivery_enabled = os.environ.get("SMS_DELIVERY_ENABLED", "false") == "true"
sms_sender_arn = os.environ.get("SMS_SENDER_ARN", "")
sms_sender_arn_de = os.environ.get("SMS_SENDER_ARN_DE", "")
sms_configuration_set = os.environ.get("SMS_CONFIGURATION_SET", "")
sms_spend_alarm_name = os.environ.get("SMS_SPEND_ALARM_NAME", "")
sms_expected_spend_limit = Decimal(os.environ.get("SMS_EXPECTED_SPEND_LIMIT_USD", "1"))
journey_backfill_enabled = os.environ.get("JOURNEY_BACKFILL_ENABLED", "false") == "true"
JOURNEY_BACKFILL_MAX_AGE_MS = 31 * 86400 * 1000
JOURNEY_BACKFILL_MAX_BATCH = 5
CHARGE_BACKFILL_MAX_AGE_MS = 31 * 86400 * 1000


def preference_email_topic(preference):
    return str(preference.get("emailTopicArn") or email_topic_arn)

CHARGING_SUFFIXES = {
    "charging/plugged", "charging/is_charging", "display/soc",
    "display/odometer_km", "display/odo",
}
CHARGING_DISPLAY_SUFFIXES = {
    "charging/plugged", "charging/is_charging", "charging/power_signed",
    "bms/vehicle_power_w", "display/soc", "display/odometer_km",
    "display/odo", "display/speed_kmh",
}
JOURNEY_SUFFIXES = {
    "charging/plugged", "charging/is_charging", "charging/power_signed",
    "bms/vehicle_power_w", "display/odometer_km", "display/soc",
    "display/speed_kmh", "location/altitude_m", "status/online",
    "journey/energy_counter_id",
    "journey/energy_drawn_wh", "journey/energy_regen_wh",
    "journey/energy_net_wh", "journey/regen_peak_w",
}
TRIP_RESET_SUFFIXES = {"display/trip_km"}
SUPPLY_SUFFIXES = {"system/supply_voltage", "system/supply_undervoltage", "system/supply_overvoltage"}
TYRE_SUFFIXES = {
    "vehicle/tyre_pressure_front_left", "vehicle/tyre_pressure_front_right",
    "vehicle/tyre_pressure_rear_left", "vehicle/tyre_pressure_rear_right",
    "vehicle/tyre_pressure_alarm",
}
RELEVANT_SUFFIXES = CHARGING_SUFFIXES | CHARGING_DISPLAY_SUFFIXES | JOURNEY_SUFFIXES | TRIP_RESET_SUFFIXES | SUPPLY_SUFFIXES | TYRE_SUFFIXES
ENVELOPE_SIGNAL_TYPES = {
    "display/soc": "number", "display/speed_kmh": "number",
    "display/odometer_km": "number", "display/estimated_range_km": "number",
    "display/trip_km": "number",
    "access/central_lock_valid": "boolean", "access/central_locked": "boolean",
    "access/door_open": "boolean", "charging/is_charging": "boolean",
    "charging/plugged": "boolean", "charging/power_signed": "number",
    "bms/pack_voltage": "number", "bms/status_byte": "number",
    "bms/soc_internal": "number", "bms/soc_display": "number",
    "bms/standard_soc": "number", "bms/soh_percent": "number",
    "bms/pack_current": "number", "bms/pack_power_w": "number",
    "bms/vehicle_power_w": "number", "bms/is_regenerating": "boolean",
    "bms/is_discharging": "boolean", "bms/cell_min_mv": "number",
    "bms/cell_max_mv": "number", "bms/cell_delta_mv": "number",
    "location/latitude": "number", "location/longitude": "number",
    "location/speed_kmph": "number", "location/altitude_m": "number",
    "location/satellites": "number", "journey/energy_counter_id": "string",
    "journey/energy_drawn_wh": "number", "journey/energy_regen_wh": "number",
    "journey/regen_peak_w": "number",
    "system/supply_voltage": "number", "system/supply_voltage_valid": "boolean",
    "system/supply_voltage_stale": "boolean", "system/supply_undervoltage": "boolean",
    "system/supply_overvoltage": "boolean",
    "system/supply_voltage_source": "string",
    "system/supply_voltage_source_age_s": "number",
    "vehicle/tyre_pressure_front_left": "number",
    "vehicle/tyre_pressure_front_right": "number",
    "vehicle/tyre_pressure_rear_left": "number",
    "vehicle/tyre_pressure_rear_right": "number",
    "vehicle/tyre_pressure_front_left_age_s": "number",
    "vehicle/tyre_pressure_front_right_age_s": "number",
    "vehicle/tyre_pressure_rear_left_age_s": "number",
    "vehicle/tyre_pressure_rear_right_age_s": "number",
    "vehicle/tyre_pressure_front_left_stale": "boolean",
    "vehicle/tyre_pressure_front_right_stale": "boolean",
    "vehicle/tyre_pressure_rear_left_stale": "boolean",
    "vehicle/tyre_pressure_rear_right_stale": "boolean",
    "vehicle/tyre_pressure_front_left_valid": "boolean",
    "vehicle/tyre_pressure_front_right_valid": "boolean",
    "vehicle/tyre_pressure_rear_left_valid": "boolean",
    "vehicle/tyre_pressure_rear_right_valid": "boolean",
    "vehicle/tyre_pressure_alarm": "boolean",
    "vehicle/vcu_software_version": "string",
    "vehicle/ipc_software_version": "string",
    "vehicle/bdu_software_version": "string",
}
JOURNEY_SESSION_PREFIX = "journey#"
JOURNEY_UPDATE_ATTEMPTS = 12
SESSION_UPDATE_ATTEMPTS = 12


def _decode(encoded, allow_plain_counter_id=False):
    raw = base64.b64decode(encoded or "")
    text = raw.decode("utf-8")
    try:
        return json.loads(text, parse_float=Decimal)
    except json.JSONDecodeError:
        if allow_plain_counter_id and re.fullmatch(r"[A-Za-z0-9_-]{1,80}", text):
            return text
        raise


def _number(value):
    if isinstance(value, Decimal):
        return int(value) if value == value.to_integral_value() else float(value)
    return value


def _envelope_events(event, vehicle_id, received_at):
    raw = base64.b64decode(event.get("payloadBase64") or "")
    if len(raw) > 4096:
        raise ValueError("invalid_envelope")
    envelope = json.loads(raw.decode("utf-8"), parse_float=Decimal)
    values = envelope.get("values") if isinstance(envelope, dict) else None
    if (
        not isinstance(envelope, dict)
        or envelope.get("version") != 1
        or envelope.get("vehicleId") != vehicle_id
        or not isinstance(envelope.get("deviceId"), str)
        or not 1 <= len(envelope["deviceId"]) <= 128
        or not isinstance(envelope.get("sequence"), int)
        or isinstance(envelope.get("sequence"), bool)
        or not 0 <= envelope["sequence"] <= 0xFFFFFFFF
        or not isinstance(envelope.get("sampledAt"), int)
        or isinstance(envelope.get("sampledAt"), bool)
        or envelope["sampledAt"] < 1700000000000
        or envelope["sampledAt"] > received_at + 300000
        or not isinstance(values, dict)
        or not 1 <= len(values) <= 64
    ):
        raise ValueError("invalid_envelope_metadata")
    children = []
    for suffix, value in values.items():
        expected = ENVELOPE_SIGNAL_TYPES.get(suffix)
        if expected == "boolean":
            valid = isinstance(value, bool)
        elif expected == "string":
            valid = isinstance(value, str) and re.fullmatch(r"[A-Za-z0-9_-]{1,80}", value)
        elif expected == "number":
            valid = isinstance(value, (int, Decimal)) and not isinstance(value, bool)
        else:
            valid = False
        if not valid:
            raise ValueError("invalid_envelope_signal")
        if suffix not in RELEVANT_SUFFIXES:
            continue
        payload = json.dumps(_number(value), separators=(",", ":")).encode("utf-8")
        children.append({
            "mqttTopic": f"mot/{vehicle_id}/{suffix}",
            "receivedAt": received_at,
            "payloadBase64": base64.b64encode(payload).decode("ascii"),
        })
    return children


def _state(item):
    return ChargingSessionState(
        session_id=item.get("sessionId"),
        plugged=bool(item.get("plugged", False)),
        charging_observed=bool(item.get("chargingObserved", False)),
        is_charging=item.get("isCharging"),
        charging_started_at=int(item.get("chargingStartedAt", 0)),
        stop_candidate_at=int(item.get("stopCandidateAt", 0)),
        previous_soc=_number(item.get("previousSoc")),
        last_plugged_at=int(item.get("lastPluggedAt", 0)),
        last_charging_at=int(item.get("lastChargingAt", 0)),
        last_soc_at=int(item.get("lastSocAt", 0)),
    )


def _item(vehicle_id, state, version, current=None):
    item = dict(current or {})
    item.update({
        "vehicleId": vehicle_id, "version": version,
        "plugged": state.plugged,
        "chargingObserved": state.charging_observed,
        "chargingStartedAt": state.charging_started_at,
        "stopCandidateAt": state.stop_candidate_at,
        "lastPluggedAt": state.last_plugged_at,
        "lastChargingAt": state.last_charging_at,
        "lastSocAt": state.last_soc_at,
        "updatedAt": int(time.time() * 1000),
    })
    item.pop("sessionId", None)
    item.pop("previousSoc", None)
    item.pop("isCharging", None)
    if state.session_id is not None:
        item["sessionId"] = state.session_id
    if state.previous_soc is not None:
        item["previousSoc"] = Decimal(str(state.previous_soc))
    if state.is_charging is not None:
        item["isCharging"] = state.is_charging
    return item


def _summary_state(item):
    stored = item.get("chargingSummary") or {}
    names = {field.name for field in fields(ChargingSummaryState)}
    return ChargingSummaryState(**{
        key: _number(value) for key, value in stored.items() if key in names
    })


def _charging_display_state(item):
    stored = item.get("chargingDisplay") or {}
    names = {field.name for field in fields(ChargingDisplayState)}
    return ChargingDisplayState(**{
        key: _number(value) for key, value in stored.items() if key in names
    })


def _session_retry_delay(attempt):
    time.sleep(min(0.1, 0.005 * (2 ** min(attempt, 4))) * (0.5 + random.random()))


def update_charging_states(vehicle_id, suffix, value, received_at):
    """Persist independent email and display charging states in one write."""
    for attempt in range(SESSION_UPDATE_ATTEMPTS):
        current = sessions.get_item(Key={"vehicleId": vehicle_id}, ConsistentRead=True).get("Item", {})
        version = int(current.get("version", 0))
        summary_before = _summary_state(current)
        summary_after = (
            complete_charging_summary(
                summary_before, received_at, plugged=False,
                capacity_kwh=_charging_capacity_kwh(vehicle_id),
            )
            if suffix == "charging/plugged" and value is False and summary_before.active
            else apply_charging_summary(summary_before, suffix, _number(value), received_at)
        )
        display_before = _charging_display_state(current)
        display_after = apply_charging_display(
            display_before, suffix, _number(value), received_at
        )
        if display_after.block_open and not display_before.block_open:
            display_after = attach_charging_display_capacity(
                display_after, _charging_capacity_kwh(vehicle_id)
            )
        if summary_after == summary_before and display_after == display_before:
            return summary_before, summary_after
        item = dict(current)
        item.update({
            "vehicleId": vehicle_id,
            "version": version + 1,
            "chargingSummary": _ddb(asdict(summary_after)),
            "chargingDisplay": _ddb(asdict(display_after)),
            "updatedAt": int(time.time() * 1000),
        })
        kwargs = {"Item": item, "ConditionExpression": "attribute_not_exists(vehicleId)"}
        if version:
            kwargs.update({"ConditionExpression": "#version=:version",
                           "ExpressionAttributeNames": {"#version": "version"},
                           "ExpressionAttributeValues": {":version": version}})
        try:
            sessions.put_item(**kwargs)
            return summary_before, summary_after
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _session_retry_delay(attempt)
    raise RuntimeError("charging state contention")


def reconcile_offline_envelope(vehicle_id, values, received_at):
    """Establish only boundaries that are provable from one reconnect snapshot."""
    soc = _number(values.get("display/soc"))
    odometer = _number(values.get("display/odometer_km", values.get("display/odo")))
    if not isinstance(soc, (int, float)) or isinstance(soc, bool):
        return None
    if not isinstance(odometer, (int, float)) or isinstance(odometer, bool):
        return None
    for attempt in range(SESSION_UPDATE_ATTEMPTS):
        current = sessions.get_item(
            Key={"vehicleId": vehicle_id}, ConsistentRead=True
        ).get("Item", {})
        version = int(current.get("version", 0))
        before = _charging_display_state(current)
        after = reconcile_offline_snapshot(
            before, soc, odometer, received_at,
            capacity_kwh=_charging_capacity_kwh(vehicle_id),
        )
        if after == before:
            return None
        item = dict(current)
        item.update({
            "vehicleId": vehicle_id,
            "version": version + 1,
            "chargingDisplay": _ddb(asdict(after)),
            "updatedAt": int(time.time() * 1000),
        })
        kwargs = {"Item": item, "ConditionExpression": "attribute_not_exists(vehicleId)"}
        if version:
            kwargs.update({
                "ConditionExpression": "#version=:version",
                "ExpressionAttributeNames": {"#version": "version"},
                "ExpressionAttributeValues": {":version": version},
            })
        try:
            sessions.put_item(**kwargs)
            return after.offline_activity_status
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _session_retry_delay(attempt)
    raise RuntimeError("offline reconciliation contention")


def _charge_backfill_ack(vehicle_id, batch_id, accepted, status=None, reason=None):
    payload = {"version": 1, "batchId": batch_id, "accepted": accepted}
    if status is not None:
        payload["status"] = status
    if reason is not None:
        payload["reason"] = reason
    iot_data.publish(
        topic=f"mot/{vehicle_id}/charge/backfill/ack/v1", qos=1, retain=False,
        payload=json.dumps(payload, separators=(",", ":")).encode("utf-8"),
    )
    return payload


def handle_charge_backfill(event, vehicle_id, received_at):
    try:
        raw = base64.b64decode(event.get("payloadBase64") or "")
        if len(raw) > 4096:
            raise ValueError("payload_too_large")
        body = json.loads(raw.decode("utf-8"), parse_float=Decimal)
        batch_id = str(body.get("batchId") or "")[:96]
        record = body.get("charge")
        if body.get("version") != 1 or body.get("vehicleId") != vehicle_id or not batch_id:
            raise ValueError("invalid_metadata")
        if not isinstance(record, dict):
            raise ValueError("invalid_charge")
        charge_id = str(record.get("chargeId") or "")
        started_at = int(record.get("startedAt") or 0)
        ended_at = int(record.get("endedAt") or 0)
        start_soc = float(record.get("startSoc"))
        end_soc = float(record.get("endSoc"))
        start_odo = float(record.get("startOdometerKm"))
        end_odo = float(record.get("endOdometerKm"))
        if (
            not re.fullmatch(r"[A-Za-z0-9_-]{1,80}", charge_id)
            or started_at <= 0 or ended_at <= started_at
            or received_at - ended_at > CHARGE_BACKFILL_MAX_AGE_MS
            or ended_at > received_at + 60000
            or not 0 <= start_soc <= end_soc <= 100
            or start_odo < 0 or abs(end_odo - start_odo) > 0.2
        ):
            raise ValueError("invalid_charge")
        duration = max(1, ended_at - started_at)
        coverage_ms = int(record.get("powerCoverageMs") or 0)
        coverage = min(100.0, max(0.0, coverage_ms * 100.0 / duration))
        energy_wh = record.get("energyChargedWh")
        energy_kwh = float(energy_wh) / 1000.0 if energy_wh is not None else None
        marker_id = hashlib.sha256(
            f"offline-charge|{vehicle_id}|{charge_id}".encode()
        ).hexdigest()
        try:
            events.put_item(Item={
                "eventId": marker_id, "eventType": "OFFLINE_CHARGE_MARKER",
                "vehicleId": vehicle_id, "chargeId": charge_id,
                "receivedAt": received_at, "createdAt": int(time.time() * 1000),
                "expiresAt": int(time.time()) + event_retention_days * 86400,
                "status": "PROCESSED",
            }, ConditionExpression="attribute_not_exists(eventId)")
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
                return _charge_backfill_ack(vehicle_id, batch_id, True, status="duplicate")
            raise
        for attempt in range(SESSION_UPDATE_ATTEMPTS):
            current = sessions.get_item(
                Key={"vehicleId": vehicle_id}, ConsistentRead=True
            ).get("Item", {})
            version = int(current.get("version", 0))
            before = _charging_display_state(current)
            after = apply_backfilled_charge(
                before, started_at=started_at, ended_at=ended_at,
                start_soc=start_soc, end_soc=end_soc, odometer=end_odo,
                energy_kwh=energy_kwh, coverage_percent=coverage,
                capacity_kwh=_charging_capacity_kwh(vehicle_id),
            )
            item = dict(current)
            item.update({"vehicleId": vehicle_id, "version": version + 1,
                         "chargingDisplay": _ddb(asdict(after)),
                         "updatedAt": int(time.time() * 1000)})
            kwargs = {"Item": item, "ConditionExpression": "attribute_not_exists(vehicleId)"}
            if version:
                kwargs.update({"ConditionExpression": "#version=:version",
                               "ExpressionAttributeNames": {"#version": "version"},
                               "ExpressionAttributeValues": {":version": version}})
            try:
                sessions.put_item(**kwargs)
                break
            except ClientError as error:
                if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                    raise
                _session_retry_delay(attempt)
        else:
            raise RuntimeError("charge backfill contention")
        return _charge_backfill_ack(vehicle_id, batch_id, True, status="accepted")
    except (ValueError, TypeError, UnicodeDecodeError, json.JSONDecodeError) as error:
        return _charge_backfill_ack(
            vehicle_id, str(locals().get("batch_id") or "invalid"), False,
            reason=str(error) or "invalid_payload",
        )


def update_session(vehicle_id, suffix, value, received_at):
    """Optimistically serialize updates for one vehicle."""
    for attempt in range(SESSION_UPDATE_ATTEMPTS):
        current = sessions.get_item(
            Key={"vehicleId": vehicle_id}, ConsistentRead=True
        ).get("Item", {})
        version = int(current.get("version", 0))
        before = _state(current)
        after, _ = apply_update(
            before, suffix, _number(value), received_at, threshold=101
        )
        if after == before:
            return before, after
        try:
            kwargs = {
                "Item": _item(vehicle_id, after, version + 1, current),
                "ConditionExpression": "attribute_not_exists(vehicleId)",
            }
            if version:
                kwargs.update({
                    "ConditionExpression": "#version = :version",
                    "ExpressionAttributeNames": {"#version": "version"},
                    "ExpressionAttributeValues": {":version": version},
                })
            sessions.put_item(**kwargs)
            return before, after
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _session_retry_delay(attempt)
    raise RuntimeError("notification session contention")


def list_preferences(vehicle_id, preference_field="enabled"):
    result = preferences.query(
        KeyConditionExpression=Key("vehicleId").eq(vehicle_id),
        ConsistentRead=True,
    )
    return [
        item for item in result.get("Items", [])
        if preference_field is None or item.get(preference_field) is True
    ]


def update_supply_state(vehicle_id, suffix, value, received_at):
    """Atomically retain local-supply context and return the prior low state."""
    if suffix == "system/supply_voltage":
        voltage = _number(value)
        if isinstance(voltage, bool) or not isinstance(voltage, (int, float)):
            return None
        voltage = float(voltage)
        if not 6.0 <= voltage <= 18.0:
            return None
        sessions.update_item(
            Key={"vehicleId": vehicle_id},
            UpdateExpression="SET supplyVoltage=:voltage, supplyVoltageAt=:at",
            ExpressionAttributeValues={":voltage": Decimal(str(voltage)), ":at": received_at},
        )
        return None
    if suffix not in {"system/supply_undervoltage", "system/supply_overvoltage"} or not isinstance(value, bool):
        return None
    field = "supplyUndervoltage" if suffix.endswith("undervoltage") else "supplyOvervoltage"
    at_field = field + "At"
    result = sessions.update_item(
        Key={"vehicleId": vehicle_id},
        UpdateExpression=f"SET {field}=:low, {at_field}=:at",
        ExpressionAttributeValues={":low": value, ":at": received_at},
        ReturnValues="ALL_OLD",
    )
    return (result.get("Attributes") or {}).get(field) is True


def reserve_supply_event(preference, vehicle_id, received_at, voltage, event_type="SUPPLY_UNDERVOLTAGE"):
    identifier = hashlib.sha256(
        f"{preference['userSub']}|{vehicle_id}|{event_type}|{received_at}".encode()
    ).hexdigest()
    item = {
        "eventId": identifier, "eventType": event_type,
        "userSub": preference["userSub"], "vehicleId": vehicle_id,
        "receivedAt": received_at, "createdAt": int(time.time() * 1000),
        "expiresAt": int(time.time()) + event_retention_days * 86400,
        "status": "RESERVED",
    }
    if voltage is not None:
        item["supplyVoltage"] = Decimal(str(voltage))
    try:
        events.put_item(Item=item, ConditionExpression="attribute_not_exists(eventId)")
        return identifier
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return None
        raise


def dispatch_supply_undervoltage(preference, identifier, vehicle_id, voltage, received_at):
    deliveries = []
    name = str(preference.get("vehicleName") or vehicle_id)[:40]
    if preference.get("supplyUndervoltageEmailEnabled") is True:
        subject, text = supply_undervoltage_email(
            preference, vehicle_id, name, voltage, received_at
        )
        result = sns.publish(
            TopicArn=preference_email_topic(preference), Subject=subject[:100], Message=text,
            MessageAttributes={"recipientKey": {
                "DataType": "String", "StringValue": str(preference["recipientKey"]),
            }},
        )
        deliveries.append({"channel": "EMAIL", "messageId": result["MessageId"]})
    if preference.get("supplyUndervoltageSmsEnabled") is True:
        result = sms_delivery(
            preference, vehicle_id,
            sms_supply_undervoltage(preference, vehicle_id, voltage),
        )
        if result:
            deliveries.append(result)
    record_deliveries(identifier, deliveries)
    return deliveries


def dispatch_supply_overvoltage(preference, identifier, vehicle_id, voltage, received_at):
    deliveries = []
    name = str(preference.get("vehicleName") or vehicle_id)[:40]
    if preference.get("supplyUndervoltageEmailEnabled") is True:
        subject, text = supply_overvoltage_email(
            preference, vehicle_id, name, voltage, received_at
        )
        result = sns.publish(
            TopicArn=preference_email_topic(preference), Subject=subject[:100], Message=text,
            MessageAttributes={"recipientKey": {
                "DataType": "String", "StringValue": str(preference["recipientKey"]),
            }},
        )
        deliveries.append({"channel": "EMAIL", "messageId": result["MessageId"]})
    if preference.get("supplyUndervoltageSmsEnabled") is True:
        result = sms_delivery(
            preference, vehicle_id,
            sms_supply_overvoltage(preference, vehicle_id, voltage),
        )
        if result:
            deliveries.append(result)
    record_deliveries(identifier, deliveries)
    return deliveries


TYRE_STATE_FIELDS = {
    "vehicle/tyre_pressure_front_left": "tyrePressureFrontLeft",
    "vehicle/tyre_pressure_front_right": "tyrePressureFrontRight",
    "vehicle/tyre_pressure_rear_left": "tyrePressureRearLeft",
    "vehicle/tyre_pressure_rear_right": "tyrePressureRearRight",
}


def update_tyre_state(vehicle_id, suffix, value, received_at):
    if suffix in TYRE_STATE_FIELDS:
        pressure = _number(value)
        if isinstance(pressure, bool) or not isinstance(pressure, (int, float)):
            return None
        pressure = float(pressure)
        if not 0.5 <= pressure <= 5.0:
            return None
        field = TYRE_STATE_FIELDS[suffix]
        sessions.update_item(
            Key={"vehicleId": vehicle_id},
            UpdateExpression=f"SET {field}=:pressure, {field}At=:at",
            ExpressionAttributeValues={":pressure": Decimal(str(pressure)), ":at": received_at},
        )
        return None
    if suffix != "vehicle/tyre_pressure_alarm" or not isinstance(value, bool):
        return None
    result = sessions.update_item(
        Key={"vehicleId": vehicle_id},
        UpdateExpression="SET tyrePressureAlarm=:alarm, tyrePressureAlarmAt=:at",
        ExpressionAttributeValues={":alarm": value, ":at": received_at},
        ReturnValues="ALL_OLD",
    )
    return (result.get("Attributes") or {}).get("tyrePressureAlarm") is True


def current_tyre_pressures(vehicle_id, received_at):
    item = sessions.get_item(Key={"vehicleId": vehicle_id}, ConsistentRead=True).get("Item", {})
    result = {}
    for name, field in (("frontLeft", "tyrePressureFrontLeft"),
                        ("frontRight", "tyrePressureFrontRight"),
                        ("rearLeft", "tyrePressureRearLeft"),
                        ("rearRight", "tyrePressureRearRight")):
        value = _number(item.get(field))
        value_at = int(item.get(field + "At", 0) or 0)
        result[name] = float(value) if (
            isinstance(value, (int, float)) and not isinstance(value, bool)
            and 0.5 <= float(value) <= 5.0 and 0 <= received_at - value_at <= 5 * 60 * 1000
        ) else None
    return result


def dispatch_tyre_pressure_alarm(preference, identifier, vehicle_id, pressures, received_at):
    deliveries = []
    if preference.get("tyrePressureSmsEnabled") is True:
        result = sms_delivery(
            preference, vehicle_id, sms_tyre_pressure_alarm(preference, vehicle_id, pressures)
        )
        if result:
            deliveries.append(result)
    record_deliveries(identifier, deliveries)
    return deliveries


def _daily_tyre_event_id(user_sub, vehicle_id, report_date):
    material = f"{user_sub}|{vehicle_id}|daily-tyre-alarm|{report_date}".encode("utf-8")
    return hashlib.sha256(material).hexdigest()


def reserve_daily_tyre_alarm(preference, vehicle_id, pressures, received_at):
    """Record at most one fresh red-pressure observation per Zurich calendar day."""
    if not any(
        isinstance(value, (int, float)) and not isinstance(value, bool)
        and 0.5 <= float(value) <= 1.70
        for value in pressures.values()
    ):
        return None
    report_date = datetime.fromtimestamp(
        received_at / 1000, timezone.utc
    ).astimezone(ZoneInfo("Europe/Zurich")).date().isoformat()
    identifier = _daily_tyre_event_id(
        preference["userSub"], vehicle_id, report_date
    )
    item = {
        "eventId": identifier,
        "eventType": "TYRE_PRESSURE_DAILY",
        "userSub": preference["userSub"],
        "vehicleId": vehicle_id,
        "reportDate": report_date,
        "receivedAt": received_at,
        "createdAt": int(time.time() * 1000),
        "expiresAt": int(time.time()) + event_retention_days * 86400,
        "status": "RESERVED",
        "pressures": {
            key: Decimal(str(value))
            for key, value in pressures.items() if value is not None
        },
    }
    try:
        events.put_item(Item=item, ConditionExpression="attribute_not_exists(eventId)")
        return identifier
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return None
        raise


def sms_delivery(preference, vehicle_id, text):
    """Return privacy-safe SMS delivery evidence; every missing gate rejects."""
    if not (preference.get("smsEnabled") is True and preference.get("smsConfirmed") is True):
        return None
    try:
        if not sms_delivery_enabled:
            return {"channel": "SMS", "status": "REJECTED", "reason": "KILL_SWITCH"}
        phone = str(preference.get("phoneE164", ""))
        if not SMS_PHONE.fullmatch(phone):
            return {"channel": "SMS", "status": "REJECTED", "reason": "DESTINATION"}
        if len(text) > 160 or any(ord(character) > 127 for character in text):
            return {"channel": "SMS", "status": "REJECTED", "reason": "MESSAGE_FORMAT"}
        now = int(time.time())
        destination_fingerprint = hashlib.sha256(phone.encode()).hexdigest()
        key = {"vehicleId": vehicle_id, "userSub": preference["userSub"]}
        approval = sms_approvals.get_item(Key=key, ConsistentRead=True).get("Item", {})
        if not (
            approval.get("status") == "ACTIVE"
            and approval.get("destinationFingerprint") == destination_fingerprint
            and approval.get("isoCountryCode") == ("CH" if phone.startswith("+41") else "DE")
            and approval.get("originator") == "MOT"
            and int(approval.get("expiresAt", 0)) > now
        ):
            return {"channel": "SMS", "status": "REJECTED", "reason": "APPROVAL"}
        destination = sms_destinations.get_item(
            Key={"destinationFingerprint": destination_fingerprint}, ConsistentRead=True
        ).get("Item", {})
        if destination.get("status") != "VERIFIED":
            return {"channel": "SMS", "status": "REJECTED", "reason": "VERIFICATION"}
        alarms = cloudwatch.describe_alarms(AlarmNames=[sms_spend_alarm_name]).get("MetricAlarms", [])
        if len(alarms) != 1 or alarms[0].get("StateValue") != "OK":
            return {"channel": "SMS", "status": "REJECTED", "reason": "SPEND_ALARM"}
        limits = sms_voice.describe_spend_limits().get("SpendLimits", [])
        text_limits = [item for item in limits if item.get("Name") == "TEXT_MESSAGE_MONTHLY_SPEND_LIMIT"]
        if len(text_limits) != 1 or Decimal(str(text_limits[0].get("EnforcedLimit", "-1"))) != sms_expected_spend_limit:
            return {"channel": "SMS", "status": "REJECTED", "reason": "SPEND_LIMIT"}
        day = time.strftime("%Y%m%d", time.gmtime(now))
        sms_rate.update_item(
            Key={"rateKey": f"{destination_fingerprint}|{day}"},
            UpdateExpression="SET expiresAt=:expiry ADD #count :one",
            ConditionExpression="attribute_not_exists(#count) OR #count < :maximum",
            ExpressionAttributeNames={"#count": "count"},
            ExpressionAttributeValues={":expiry": now + 172800, ":one": 1, ":maximum": 10},
        )
        result = sms_voice.send_text_message(
            DestinationPhoneNumber=phone,
            OriginationIdentity=sms_sender_arn if phone.startswith("+41") else sms_sender_arn_de,
            MessageBody=text, MessageType="TRANSACTIONAL",
            ConfigurationSetName=sms_configuration_set,
        )
        return {"channel": "SMS", "status": "SENT", "messageId": result["MessageId"]}
    except ClientError as error:
        code = error.response.get("Error", {}).get("Code", "PROVIDER")
        reason = "RATE_LIMIT" if code == "ConditionalCheckFailedException" else "PROVIDER"
        return {"channel": "SMS", "status": "REJECTED", "reason": reason}


def record_deliveries(identifier, deliveries):
    sent = any(item.get("status", "SENT") == "SENT" for item in deliveries)
    events.update_item(
        Key={"eventId": identifier},
        UpdateExpression="SET #status=:status, deliveries=:deliveries",
        ExpressionAttributeNames={"#status": "status"},
        ExpressionAttributeValues={
            ":status": "DISPATCHED" if sent else "NO_DELIVERY",
            ":deliveries": deliveries,
        },
    )


def _journey_state(item):
    stored = item.get("journey") or {}
    names = {field.name for field in fields(JourneyState)}
    return JourneyState(**{
        key: _number(value) for key, value in stored.items() if key in names
    })


def _drive_since_charge_state(item):
    stored = item.get("driveSinceCharge") or {}
    names = {field.name for field in fields(DriveSinceChargeState)}
    return DriveSinceChargeState(**{
        key: _number(value) for key, value in stored.items() if key in names
    })


def _charge_reference_at(vehicle_id):
    item = sessions.get_item(
        Key={"vehicleId": vehicle_id}, ConsistentRead=True
    ).get("Item", {})
    charging = item.get("chargingSummary") or {}
    display = item.get("chargingDisplay") or {}
    candidates = []
    if (
        display.get("last_reference_soc") is not None
        and display.get("last_reference_odometer") is not None
    ):
        candidates.append(int(
            _number(display.get("last_charge_at"))
            or _number(display.get("last_finalized_at")) or 0
        ))
    if (
        charging.get("last_charge_soc") is not None
        and charging.get("last_charge_odometer") is not None
    ):
        candidates.append(int(_number(charging.get("last_charge_at")) or 0))
    return max(candidates or [0])


def _ddb(value):
    if isinstance(value, float):
        return Decimal(str(value))
    if isinstance(value, dict):
        return {key: _ddb(child) for key, child in value.items()}
    return value


def _journey_session_id(vehicle_id):
    return f"{JOURNEY_SESSION_PREFIX}{vehicle_id}"


def _journey_retry_delay(attempt):
    time.sleep(min(0.1, 0.005 * (2 ** min(attempt, 4))) * (0.5 + random.random()))


def _read_journey_session(vehicle_id):
    """Read the isolated Journey item, seeding it once from the legacy item."""
    session_id = _journey_session_id(vehicle_id)
    current = sessions.get_item(
        Key={"vehicleId": session_id}, ConsistentRead=True
    ).get("Item", {})
    if current:
        return current

    legacy = sessions.get_item(
        Key={"vehicleId": vehicle_id}, ConsistentRead=True
    ).get("Item", {})
    seed = {
        "vehicleId": session_id,
        "journeyVehicleId": vehicle_id,
        "version": 1,
        "journey": _ddb(asdict(_journey_state(legacy))),
        "updatedAt": int(time.time() * 1000),
    }
    try:
        sessions.put_item(
            Item=seed,
            ConditionExpression="attribute_not_exists(vehicleId)",
        )
        return seed
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
            raise
    return sessions.get_item(
        Key={"vehicleId": session_id}, ConsistentRead=True
    ).get("Item", {})


def _trip_reset_state(item):
    stored = item.get("tripReset") or {}
    names = {field.name for field in fields(TripResetState)}
    return TripResetState(**{
        name: _number(value) for name, value in stored.items() if name in names
    })


def _drive_since_trip_reset_state(item):
    stored = item.get("driveSinceTripReset") or {}
    names = {field.name for field in fields(DriveSinceChargeState)}
    return DriveSinceChargeState(**{
        name: _number(value) for name, value in stored.items() if name in names
    })


def _put_journey(vehicle_id, current, state, drive_since_charge=None,
                 trip_reset=None, drive_since_trip_reset=None):
    version = int(current.get("version", 0))
    item = {
        "vehicleId": _journey_session_id(vehicle_id),
        "journeyVehicleId": vehicle_id,
        "version": version + 1,
        "journey": _ddb(asdict(state)), "updatedAt": int(time.time() * 1000),
    }
    aggregate = (
        drive_since_charge
        if drive_since_charge is not None
        else _drive_since_charge_state(current)
    )
    if aggregate != DriveSinceChargeState():
        item["driveSinceCharge"] = _ddb(asdict(aggregate))
    trip_state = trip_reset if trip_reset is not None else _trip_reset_state(current)
    if trip_state != TripResetState():
        item["tripReset"] = _ddb(asdict(trip_state))
    trip_aggregate = (drive_since_trip_reset if drive_since_trip_reset is not None
                      else _drive_since_trip_reset_state(current))
    if trip_aggregate != DriveSinceChargeState():
        item["driveSinceTripReset"] = _ddb(asdict(trip_aggregate))
    kwargs = {
        "Item": item, "ConditionExpression": "attribute_not_exists(vehicleId)"
    }
    if version:
        kwargs.update({
            "ConditionExpression": "#version = :version",
            "ExpressionAttributeNames": {"#version": "version"},
            "ExpressionAttributeValues": {":version": version},
        })
    sessions.put_item(**kwargs)


def update_journey(vehicle_id, suffix, value, received_at):
    for attempt in range(JOURNEY_UPDATE_ATTEMPTS):
        current = _read_journey_session(vehicle_id)
        before = _journey_state(current)
        normalized = _number(value)
        if (
            suffix == "display/speed_kmh"
            and not isinstance(normalized, bool)
            and isinstance(normalized, (int, float))
            and normalized > 1
            and before.active_id
            and before.stopped_at
            and not before.charging_after_stop
            and received_at - before.stopped_at >= STOP_DELAY_MS
        ):
            return before, True
        after = apply_journey_update(before, suffix, normalized, received_at)
        if after == before:
            return after, False
        try:
            _put_journey(vehicle_id, current, after)
            return after, False
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _journey_retry_delay(attempt)
    raise RuntimeError("journey session contention")


def update_trip_reset(vehicle_id, value, received_at):
    for attempt in range(JOURNEY_UPDATE_ATTEMPTS):
        current = _read_journey_session(vehicle_id)
        before = _trip_reset_state(current)
        after = apply_trip_reset(before, _number(value), received_at)
        if after == before:
            return after
        aggregate = None
        if after.reference_at != before.reference_at:
            aggregate = DriveSinceChargeState(reference_at=after.reference_at)
        try:
            _put_journey(
                vehicle_id, current, _journey_state(current),
                trip_reset=after, drive_since_trip_reset=aggregate,
            )
            return after
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _journey_retry_delay(attempt)
    raise RuntimeError("trip reset session contention")


def update_trip_reset_backfill(vehicle_id, samples):
    for attempt in range(JOURNEY_UPDATE_ATTEMPTS):
        current = _read_journey_session(vehicle_id)
        before = _trip_reset_state(current)
        after = apply_trip_reset_backfill(before, samples)
        if after == before:
            return after
        aggregate = None
        if after.reference_at != before.reference_at:
            aggregate = DriveSinceChargeState(reference_at=after.reference_at)
        try:
            _put_journey(
                vehicle_id, current, _journey_state(current),
                trip_reset=after, drive_since_trip_reset=aggregate,
            )
            return after
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _journey_retry_delay(attempt)
    raise RuntimeError("trip reset backfill session contention")


def handle_history_backfill(event, vehicle_id):
    try:
        envelope = _decode(event.get("payloadBase64"))
        if (
            not isinstance(envelope, dict)
            or envelope.get("version") != 1
            or envelope.get("vehicleId") != vehicle_id
        ):
            raise ValueError("invalid_envelope")
        records = envelope.get("samples")
        if not isinstance(records, list) or not 1 <= len(records) <= 128:
            raise ValueError("invalid_sample_count")
        samples = []
        for record in records:
            if not isinstance(record, dict) or set(record) != {"signal", "sampledAt", "value"}:
                raise ValueError("invalid_sample")
            if record.get("signal") != "trip":
                continue
            sampled_at = record.get("sampledAt")
            value = _number(record.get("value"))
            if (
                isinstance(sampled_at, bool) or not isinstance(sampled_at, int)
                or sampled_at <= 0 or isinstance(value, bool)
                or not isinstance(value, (int, float)) or not 0 <= value <= 2000
            ):
                raise ValueError("invalid_trip_sample")
            samples.append((sampled_at, value))
        if samples:
            update_trip_reset_backfill(vehicle_id, samples)
        return {"accepted": True, "relevant": bool(samples), "tripSamples": len(samples)}
    except (ValueError, TypeError, json.JSONDecodeError):
        return {"accepted": False, "reason": "invalid_history_backfill"}


def event_id(user_sub, vehicle_id, session_id, threshold):
    material = f"{user_sub}|{vehicle_id}|{session_id}|{threshold}".encode("utf-8")
    return hashlib.sha256(material).hexdigest()


def reserve_event(preference, vehicle_id, crossing, threshold, received_at):
    identifier = event_id(
        preference["userSub"], vehicle_id, crossing.session_id, threshold
    )
    now = int(time.time())
    try:
        events.put_item(
            Item={
                "eventId": identifier,
                "userSub": preference["userSub"],
                "vehicleId": vehicle_id,
                "sessionId": crossing.session_id,
                "threshold": Decimal(str(threshold)),
                "reachedSoc": Decimal(str(crossing.current_soc)),
                "receivedAt": received_at,
                "createdAt": now * 1000,
                "expiresAt": now + event_retention_days * 86400,
                "status": "RESERVED",
            },
            ConditionExpression="attribute_not_exists(eventId)",
        )
        return identifier
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return None
        raise


def dispatch(preference, identifier, vehicle_id, threshold, reached_soc):
    vehicle_name = str(preference.get("vehicleName") or vehicle_id)[:40]
    sms_text = sms_soc_target(preference, vehicle_id, reached_soc, threshold)
    deliveries = []
    # SNS itself suppresses delivery while the email subscription is pending.
    if preference.get("emailEnabled"):
        subject, email_text = soc_target_email(
            preference, vehicle_id, vehicle_name, threshold, reached_soc
        )
        result = sns.publish(
            TopicArn=preference_email_topic(preference),
            Subject=subject[:100], Message=email_text,
            MessageAttributes={
                "recipientKey": {
                    "DataType": "String",
                    "StringValue": str(preference["recipientKey"]),
                }
            },
        )
        deliveries.append({"channel": "EMAIL", "messageId": result["MessageId"]})
    sms_result = sms_delivery(preference, vehicle_id, sms_text)
    if sms_result:
        deliveries.append(sms_result)
    record_deliveries(identifier, deliveries)
    return deliveries


def enqueue_charging_stop(vehicle_id, state):
    if not charging_stop_queue_url or not state.session_id or not state.stop_candidate_at:
        return False
    sqs.send_message(
        QueueUrl=charging_stop_queue_url,
        DelaySeconds=CHARGING_STOP_DELAY_SECONDS,
        MessageBody=json.dumps({
            "vehicleId": vehicle_id,
            "sessionId": state.session_id,
            "candidateAt": state.stop_candidate_at,
        }, separators=(",", ":")),
    )
    return True


def enqueue_charging_summary(vehicle_id, state):
    if not charging_stop_queue_url or not state.session_id or not state.stop_candidate_at:
        return False
    sqs.send_message(QueueUrl=charging_stop_queue_url,
        DelaySeconds=CHARGING_SUMMARY_DELAY_SECONDS,
        MessageBody=json.dumps({"type": "charging_summary", "vehicleId": vehicle_id,
            "sessionId": state.session_id, "candidateAt": state.stop_candidate_at}, separators=(",", ":")))
    return True


def _charging_capacity_kwh(vehicle_id):
    if os.environ.get("VEHICLE_PROFILE_TABLE_NAME") is None:
        return None
    item = vehicle_profiles.get_item(
        Key={"vehicleId": vehicle_id}, ConsistentRead=True
    ).get("Item", {})
    value = _number(item.get("batteryCapacityKwh"))
    return float(value) if isinstance(value, (int, float)) and value > 0 else None


def _charging_quality(state, ended_at, capacity_kwh):
    duration_ms = max(1, ended_at - state.started_at)
    coverage = min(100.0, max(0.0, state.covered_power_ms * 100.0 / duration_ms))
    soc_delta = (None if state.start_soc is None or state.last_soc is None
                 else state.last_soc - state.start_soc)
    estimate = (None if capacity_kwh is None or soc_delta is None or soc_delta < 0
                else capacity_kwh * soc_delta / 100.0)
    return coverage, estimate


def dispatch_charging_summary(preference, vehicle_id, state, ended_at, reason,
                              capacity_kwh=None):
    material = f'{preference["userSub"]}|{vehicle_id}|charging-summary|{state.session_id}'.encode()
    identifier = hashlib.sha256(material).hexdigest()
    now = int(time.time())
    try:
        duration = max(1, round((ended_at - state.started_at) / 60000))
        soc_delta = (None if state.start_soc is None or state.last_soc is None
                     else state.last_soc - state.start_soc)
        suppress_minimal_top_up = is_minimal_top_up(state)
        coverage, soc_estimate = _charging_quality(state, ended_at, capacity_kwh)
        item = {"eventId": identifier, "eventType": "CHARGING_SUMMARY",
            "userSub": preference["userSub"], "vehicleId": vehicle_id,
            "sessionId": state.session_id, "receivedAt": ended_at, "createdAt": now * 1000,
            "durationMinutes": duration,
            "energyChargedKwh": Decimal(str(state.energy_kwh)),
            "energyCoveragePercent": Decimal(str(coverage)),
            "largestPowerGapSeconds": Decimal(str(state.largest_power_gap_ms / 1000.0)),
            "powerSampleCount": state.power_sample_count,
            "expiresAt": now + event_retention_days * 86400, "status": "RECORDED"}
        if capacity_kwh is not None:
            item["batteryCapacityKwh"] = Decimal(str(capacity_kwh))
        if soc_estimate is not None:
            item["socEstimatedEnergyKwh"] = Decimal(str(soc_estimate))
        if state.start_soc is not None:
            item["startSoc"] = Decimal(str(state.start_soc))
        if state.last_soc is not None:
            item["endSoc"] = Decimal(str(state.last_soc))
        if soc_delta is not None:
            item["socDelta"] = Decimal(str(soc_delta))
        if suppress_minimal_top_up:
            item["notificationSuppressedReason"] = "MINIMAL_TOP_UP"
        events.put_item(Item=item,
            ConditionExpression="attribute_not_exists(eventId)")
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return 0
        raise
    if suppress_minimal_top_up or preference.get("chargingSummaryEmailEnabled") is not True:
        return 0
    name = str(preference.get("vehicleName") or vehicle_id)[:40]
    subject, text = charging_summary_email(
        preference, vehicle_id, name, state, duration, reason,
        capacity_kwh=capacity_kwh, coverage_percent=coverage,
        soc_estimate_kwh=soc_estimate,
    )
    result = sns.publish(TopicArn=preference_email_topic(preference),
        Subject=subject[:100], Message=text,
        MessageAttributes={"recipientKey": {"DataType": "String", "StringValue": str(preference["recipientKey"])}})
    record_deliveries(identifier, [{"channel": "EMAIL", "messageId": result["MessageId"]}])
    return 1


def send_charging_summaries(vehicle_id, state, ended_at, reason):
    capacity_kwh = _charging_capacity_kwh(vehicle_id)
    return sum(dispatch_charging_summary(
               pref, vehicle_id, state, ended_at, reason, capacity_kwh)
               for pref in list_preferences(vehicle_id, None)
               if pref.get("emailEnabled") is True and (
                   pref.get("chargingSummaryEmailEnabled") is True
                   or pref.get("dailySummaryEmailEnabled") is True
               ))


def validate_charging_summary(message, now_ms):
    vehicle_id, session_id = str(message.get("vehicleId", "")), str(message.get("sessionId", ""))
    candidate_at = int(message.get("candidateAt", 0))
    for _ in range(4):
        item = sessions.get_item(Key={"vehicleId": vehicle_id}, ConsistentRead=True).get("Item", {})
        version = int(item.get("version", 0))
        state = _summary_state(item)
        if not charging_summary_due(state, session_id, candidate_at, now_ms):
            return 0
        completed = complete_charging_summary(
            state, candidate_at,
            capacity_kwh=_charging_capacity_kwh(vehicle_id),
        )
        updated = dict(item)
        updated.update({"vehicleId": vehicle_id, "version": version + 1,
                        "chargingSummary": _ddb(asdict(completed)),
                        "updatedAt": int(time.time() * 1000)})
        try:
            sessions.put_item(
                Item=updated,
                ConditionExpression="#version=:version",
                ExpressionAttributeNames={"#version": "version"},
                ExpressionAttributeValues={":version": version},
            )
            return send_charging_summaries(vehicle_id, state, candidate_at, "timeout")
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
    raise RuntimeError("charging summary completion contention")


def charging_stop_event_id(preference, vehicle_id, state, threshold):
    material = (
        f'{preference["userSub"]}|{vehicle_id}|charging-stop|'
        f'{state.session_id}'
    ).encode("utf-8")
    return hashlib.sha256(material).hexdigest()


def reserve_charging_stop_event(preference, vehicle_id, state, threshold, now_ms):
    identifier = charging_stop_event_id(preference, vehicle_id, state, threshold)
    now = int(time.time())
    try:
        events.put_item(
            Item={
                "eventId": identifier, "eventType": "CHARGING_STOP",
                "userSub": preference["userSub"], "vehicleId": vehicle_id,
                "sessionId": state.session_id,
                "candidateAt": state.stop_candidate_at,
                "threshold": Decimal(str(threshold)),
                "stoppedSoc": Decimal(str(state.previous_soc)),
                "receivedAt": now_ms, "createdAt": now * 1000,
                "expiresAt": now + event_retention_days * 86400,
                "status": "RESERVED",
            },
            ConditionExpression="attribute_not_exists(eventId)",
        )
        return identifier
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return None
        raise


def dispatch_charging_stop(preference, identifier, vehicle_id, state, threshold):
    vehicle_name = str(preference.get("vehicleName") or vehicle_id)[:40]
    deliveries = []
    if preference.get("emailEnabled"):
        subject, email_text = charging_stop_email(
            preference, vehicle_id, vehicle_name, state.previous_soc, threshold
        )
        result = sns.publish(
            TopicArn=preference_email_topic(preference),
            Subject=subject[:100], Message=email_text,
            MessageAttributes={
                "recipientKey": {
                    "DataType": "String",
                    "StringValue": str(preference["recipientKey"]),
                }
            },
        )
        deliveries.append({"channel": "EMAIL", "messageId": result["MessageId"]})
    sms_text = sms_charging_stop(
        preference, vehicle_id, state.previous_soc, threshold
    )
    sms_result = sms_delivery(preference, vehicle_id, sms_text)
    if sms_result:
        deliveries.append(sms_result)
    record_deliveries(identifier, deliveries)
    return deliveries


def validate_charging_stop(message, now_ms):
    vehicle_id = str(message.get("vehicleId", ""))
    session_id = str(message.get("sessionId", ""))
    candidate_at = int(message.get("candidateAt", 0))
    if not vehicle_id or not session_id or candidate_at <= 0:
        return 0
    item = sessions.get_item(
        Key={"vehicleId": vehicle_id}, ConsistentRead=True
    ).get("Item", {})
    state = _state(item)
    dispatched = 0
    for preference in list_preferences(vehicle_id, None):
        if not (preference.get("chargingStopEmailEnabled") is True or preference.get("smsEnabled") is True):
            continue
        threshold = float(preference.get("chargingStopThreshold", 80))
        if not charging_stop_due(
            state, session_id, candidate_at, now_ms, threshold
        ):
            continue
        identifier = reserve_charging_stop_event(
            preference, vehicle_id, state, threshold, now_ms
        )
        if identifier:
            dispatched += len(dispatch_charging_stop(
                preference, identifier, vehicle_id, state, threshold
            ))
    return dispatched


def journey_event_id(user_sub, vehicle_id, journey_id):
    material = f"{user_sub}|{vehicle_id}|journey|{journey_id}".encode("utf-8")
    return hashlib.sha256(material).hexdigest()


def reserve_journey_event(preference, vehicle_id, summary):
    identifier = journey_event_id(
        preference["userSub"], vehicle_id, summary.journey_id
    )
    now = int(time.time())
    item = {
        "eventId": identifier, "eventType": "JOURNEY_SUMMARY",
        "userSub": preference["userSub"], "vehicleId": vehicle_id,
        "journeyId": summary.journey_id,
        "distanceKm": Decimal(str(summary.distance_km)),
        "socUsed": Decimal(str(summary.soc_used)),
        "durationMinutes": summary.duration_minutes,
        "energyDrawnKwh": Decimal(str(summary.energy_drawn_kwh)),
        "energyRegenKwh": Decimal(str(summary.energy_regen_kwh)),
        "energyNetKwh": Decimal(str(summary.energy_net_kwh)),
        "energySource": summary.energy_source,
        "completionTrigger": summary.completion_trigger,
        "odometerAnomalyCount": summary.odometer_anomaly_count,
        "receivedAt": summary.ended_at, "createdAt": now * 1000,
        "expiresAt": now + event_retention_days * 86400,
        "status": "RECORDED",
    }
    if summary.altitude_delta_m is not None:
        item.update({
            "altitudeDeltaM": Decimal(str(summary.altitude_delta_m)),
            "altitudeAscentM": Decimal(str(summary.altitude_ascent_m)),
            "altitudeDescentM": Decimal(str(summary.altitude_descent_m)),
        })
    if summary.regen_peak_w is not None:
        item["regenPeakW"] = Decimal(str(summary.regen_peak_w))
        item["regenPeakSource"] = summary.regen_peak_source
    try:
        events.put_item(
            Item=item,
            ConditionExpression="attribute_not_exists(eventId)",
        )
        return identifier
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return None
        raise


def _de(value, digits=1):
    return f"{value:.{digits}f}".replace(".", ",")


def _scan_all(table):
    result = []
    scan = {}
    while True:
        page = table.scan(**scan)
        result.extend(page.get("Items", []))
        key = page.get("LastEvaluatedKey")
        if not key:
            return result
        scan["ExclusiveStartKey"] = key


def _daily_event_id(user_sub, vehicle_id, report_date):
    material = f"{user_sub}|{vehicle_id}|daily-summary|{report_date}".encode("utf-8")
    return hashlib.sha256(material).hexdigest()


def _daily_activity_in_progress(vehicle_id, now_ms):
    session_item = sessions.get_item(
        Key={"vehicleId": vehicle_id}, ConsistentRead=True
    ).get("Item", {})
    charging = _summary_state(session_item)
    charging_active = charging.active and (
        charging.is_charging is True or charging.stop_candidate_at == 0
    )
    journey_item = sessions.get_item(
        Key={"vehicleId": _journey_session_id(vehicle_id)}, ConsistentRead=True
    ).get("Item", {})
    if not journey_item:
        journey_item = session_item
    journey = _journey_state(journey_item)
    journey_active = bool(journey.active_id)
    return (
        charging_active or journey_active
        or daily_recent_movement(journey.last_observed_moving_at, now_ms)
    )


def _reserve_daily_event(preference, report_date, now, status, summary):
    identifier = _daily_event_id(
        preference["userSub"], preference["vehicleId"], report_date
    )
    try:
        events.put_item(
            Item={
                "eventId": identifier,
                "eventType": "DAILY_SUMMARY",
                "userSub": preference["userSub"],
                "vehicleId": preference["vehicleId"],
                "reportDate": report_date,
                "createdAt": now * 1000,
                "expiresAt": now + event_retention_days * 86400,
                "status": status,
                "journeyCount": summary["journeyCount"],
                "chargingCount": summary["chargingCount"],
                "distanceKm": Decimal(str(summary["distanceKm"])),
                "journeyDurationMinutes": summary["journeyDurationMinutes"],
                "energyNetKwh": Decimal(str(summary["energyNetKwh"])),
                "altitudeJourneyCount": summary["altitudeJourneyCount"],
                "altitudeAscentM": Decimal(str(summary["altitudeAscentM"])),
                "altitudeDescentM": Decimal(str(summary["altitudeDescentM"])),
                "odometerAnomalyJourneyCount": summary["odometerAnomalyJourneyCount"],
                "chargingDurationMinutes": summary["chargingDurationMinutes"],
                "energyChargedKwh": Decimal(str(summary["energyChargedKwh"])),
            },
            ConditionExpression="attribute_not_exists(eventId)",
        )
        return identifier
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            return None
        raise


def _daily_text(preference, report_date, summary, ongoing):
    return daily_summary_email(preference, report_date, summary, ongoing)[1]


def send_daily_summaries(now_ms):
    report_date, start_ms, end_ms, force_send = report_window(now_ms)
    all_events = _scan_all(events)
    now = int(time.time())
    result = {"accepted": True, "daily": True, "date": report_date,
              "evaluated": 0, "deferred": 0, "deliveries": 0,
              "tyreDeliveries": 0}
    for preference in _scan_all(preferences):
        email_enabled = preference.get("emailEnabled") is True
        daily_enabled = email_enabled and preference.get("dailySummaryEmailEnabled") is True
        tyre_enabled = email_enabled and preference.get("tyrePressureEmailEnabled") is True
        if not (daily_enabled or tyre_enabled):
            continue
        result["evaluated"] += 1
        matching = [item for item in all_events if (
            item.get("userSub") == preference.get("userSub")
            and item.get("vehicleId") == preference.get("vehicleId")
        )]
        tyre_events = [item for item in matching if (
            item.get("eventType") == "TYRE_PRESSURE_DAILY"
            and item.get("reportDate") == report_date
            and item.get("status") == "RESERVED"
        )]
        if tyre_enabled and tyre_events:
            tyre_event = min(tyre_events, key=lambda item: int(item.get("receivedAt", 0)))
            pressures = {
                key: float(value) for key, value in (tyre_event.get("pressures") or {}).items()
            }
            name = str(preference.get("vehicleName") or preference["vehicleId"])[:40]
            subject, text = tyre_pressure_alarm_email(
                preference, preference["vehicleId"], name, pressures,
                int(tyre_event.get("receivedAt", 0)),
            )
            message = sns.publish(
                TopicArn=preference_email_topic(preference),
                Subject=subject[:100], Message=text,
                MessageAttributes={"recipientKey": {
                    "DataType": "String",
                    "StringValue": str(preference["recipientKey"]),
                }},
            )
            record_deliveries(tyre_event["eventId"], [{
                "channel": "EMAIL", "messageId": message["MessageId"],
            }])
            result["deliveries"] += 1
            result["tyreDeliveries"] += 1
        if not daily_enabled:
            continue
        summary = aggregate_daily(matching, start_ms, end_ms)
        supply = sessions.get_item(
            Key={"vehicleId": preference["vehicleId"]}, ConsistentRead=True
        ).get("Item", {})
        supply_at = int(supply.get("supplyVoltageAt", 0) or 0)
        supply_voltage = _number(supply.get("supplyVoltage"))
        if (
            isinstance(supply_voltage, (int, float))
            and not isinstance(supply_voltage, bool)
            and 6 <= float(supply_voltage) <= 18
            and 0 <= now_ms - supply_at <= 24 * 60 * 60 * 1000
        ):
            summary["supplyVoltage"] = float(supply_voltage)
            summary["supplyReceivedAt"] = supply_at
        ongoing = _daily_activity_in_progress(preference["vehicleId"], now_ms)
        if ongoing and not force_send:
            result["deferred"] += 1
            continue
        if not daily_has_activity(summary):
            continue
        identifier = _reserve_daily_event(
            preference, report_date, now, "RECORDED", summary
        )
        if not identifier:
            continue
        subject, text = daily_summary_email(
            preference, report_date, summary, ongoing
        )
        message = sns.publish(
            TopicArn=preference_email_topic(preference),
            Subject=subject[:100], Message=text,
            MessageAttributes={"recipientKey": {
                "DataType": "String",
                "StringValue": str(preference["recipientKey"]),
            }},
        )
        record_deliveries(identifier, [{"channel": "EMAIL", "messageId": message["MessageId"]}])
        result["deliveries"] += 1
    return result


def dispatch_journey(preference, identifier, vehicle_id, summary):
    vehicle_name = str(preference.get("vehicleName") or vehicle_id)[:40]
    subject, text = journey_summary_email(
        preference, vehicle_id, vehicle_name, summary
    )
    deliveries = []
    if preference.get("emailEnabled"):
        result = sns.publish(
            TopicArn=preference_email_topic(preference),
            Subject=subject[:100],
            Message=text,
            MessageAttributes={
                "recipientKey": {
                    "DataType": "String",
                    "StringValue": str(preference["recipientKey"]),
                }
            },
        )
        deliveries.append({"channel": "EMAIL", "messageId": result["MessageId"]})
    events.update_item(
        Key={"eventId": identifier},
        UpdateExpression="SET #status=:status, deliveries=:deliveries",
        ExpressionAttributeNames={"#status": "status"},
        ExpressionAttributeValues={
            ":status": "DISPATCHED" if deliveries else "NO_CONFIRMED_CHANNEL",
            ":deliveries": deliveries,
        },
    )
    return deliveries


def _journey_backfill_ack(vehicle_id, batch_id, accepted, statuses=None, reason=None):
    payload = {"version": 1, "batchId": batch_id, "accepted": bool(accepted)}
    if statuses is not None:
        payload["journeys"] = statuses
    if reason:
        payload["reason"] = reason
    iot_data.publish(
        topic=f"mot/{vehicle_id}/journey/backfill/ack/v1", qos=1,
        retain=False, payload=json.dumps(payload, separators=(",", ":")).encode(),
    )
    return payload


def _backfill_number(record, name, minimum, maximum):
    value = record.get(name)
    if isinstance(value, bool) or not isinstance(value, (int, float, Decimal)):
        raise ValueError(f"invalid_{name}")
    result = float(value)
    if not minimum <= result <= maximum:
        raise ValueError(f"invalid_{name}")
    return result


def _backfill_summary(record, now_ms):
    required = {
        "journeyId", "startedAt", "endedAt", "startOdometerKm",
        "endOdometerKm", "startSoc", "endSoc", "durationSeconds",
        "energyDrawnWh", "energyRegenWh", "completionReason",
    }
    if not required.issubset(record) or not isinstance(record.get("journeyId"), str):
        raise ValueError("invalid_journey")
    journey_id = record["journeyId"]
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]{0,79}", journey_id):
        raise ValueError("invalid_journey_id")
    started_at = int(_backfill_number(record, "startedAt", 1, now_ms + 60000))
    ended_at = int(_backfill_number(record, "endedAt", started_at, now_ms + 60000))
    if ended_at < now_ms - JOURNEY_BACKFILL_MAX_AGE_MS:
        raise ValueError("journey_too_old")
    duration_seconds = int(_backfill_number(record, "durationSeconds", 1, 48 * 3600))
    if abs(duration_seconds * 1000 - (ended_at - started_at)) > 15 * 60 * 1000:
        raise ValueError("invalid_duration")
    start_odo = _backfill_number(record, "startOdometerKm", 0, 2_000_000)
    end_odo = _backfill_number(record, "endOdometerKm", start_odo, 2_000_000)
    start_soc = _backfill_number(record, "startSoc", 0, 100)
    end_soc = _backfill_number(record, "endSoc", 0, start_soc)
    drawn_wh = _backfill_number(record, "energyDrawnWh", 0, 200_000)
    regen_wh = _backfill_number(record, "energyRegenWh", 0, 200_000)
    regen_peak_w = (
        _backfill_number(record, "regenPeakW", 0, 20_000)
        if "regenPeakW" in record else None
    )
    distance = end_odo - start_odo
    soc_used = start_soc - end_soc
    net_kwh = (drawn_wh - regen_wh) / 1000.0
    if distance < MIN_DISTANCE_KM:
        raise ValueError("distance_too_short")
    if soc_used < 1:
        raise ValueError("soc_drop_too_small")
    consumption = net_kwh / distance * 100.0
    if net_kwh <= 0 or not 1 <= consumption <= 50:
        raise ValueError("implausible_energy")
    return JourneySummary(
        journey_id=journey_id, started_at=started_at, ended_at=ended_at,
        duration_minutes=max(1, round(duration_seconds / 60)),
        distance_km=distance, soc_used=soc_used,
        energy_drawn_kwh=drawn_wh / 1000.0,
        energy_regen_kwh=regen_wh / 1000.0,
        energy_net_kwh=net_kwh, net_kwh_per_100_km=consumption,
        energy_source="firmware_counter", source_flag="Firmware-Zähler",
        completion_trigger="offline_backfill",
        odometer_anomaly_count=int(record.get("odometerAnomalyCount", 0)),
        regen_peak_w=regen_peak_w,
        regen_peak_source=("firmware_counter" if regen_peak_w is not None else None),
    )


def _record_backfilled_journey(vehicle_id, summary, received_at):
    marker_id = hashlib.sha256(
        f"offline-journey|{vehicle_id}|{summary.journey_id}".encode()
    ).hexdigest()
    # A live journey with the same firmware counter may already have created a
    # per-user event before its local journal was acknowledged. Treat that as
    # the same logical journey before touching any aggregate.
    if any(
        item.get("eventType") == "JOURNEY_SUMMARY"
        and item.get("vehicleId") == vehicle_id
        and item.get("journeyId") == summary.journey_id
        for item in _scan_all(events)
    ):
        return "duplicate", 0
    now = int(time.time())
    try:
        events.put_item(Item={
            "eventId": marker_id, "eventType": "OFFLINE_JOURNEY_MARKER",
            "vehicleId": vehicle_id, "journeyId": summary.journey_id,
            "receivedAt": received_at, "createdAt": now * 1000,
            "expiresAt": now + event_retention_days * 86400,
            "status": "PROCESSING",
        }, ConditionExpression="attribute_not_exists(eventId)")
    except ClientError as error:
        if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
            marker = events.get_item(
                Key={"eventId": marker_id}, ConsistentRead=True
            ).get("Item", {})
            if marker.get("status") == "PROCESSED":
                return "duplicate", 0
            if marker.get("status") != "PROCESSING":
                raise RuntimeError("invalid offline journey marker state")
        else:
            raise

    # Update the dashboard's since-charge totals without changing live journey state.
    for attempt in range(JOURNEY_UPDATE_ATTEMPTS):
        current = _read_journey_session(vehicle_id)
        journey_state = _journey_state(current)
        aggregate = accumulate_drive_since_charge(
            _drive_since_charge_state(current), summary,
            _charge_reference_at(vehicle_id),
        )
        if summary.ended_at > journey_state.last_completion_at:
            vehicle_peak = journey_state.max_regen_peak_w
            vehicle_peak_journey_id = journey_state.max_regen_peak_journey_id
            vehicle_peak_source = journey_state.max_regen_peak_source
            if summary.regen_peak_w is not None and (
                vehicle_peak is None or summary.regen_peak_w > vehicle_peak
            ):
                vehicle_peak = summary.regen_peak_w
                vehicle_peak_journey_id = summary.journey_id
                vehicle_peak_source = summary.regen_peak_source
            journey_state = replace(
                journey_state,
                last_completed_journey_id=summary.journey_id,
                last_completed_started_at=summary.started_at,
                last_completion_at=summary.ended_at,
                last_completion_reason="eligible",
                last_exclusion_reason=None,
                last_completion_trigger="offline_backfill",
                last_completed_regen_peak_w=summary.regen_peak_w,
                last_completed_regen_peak_source=summary.regen_peak_source,
                max_regen_peak_w=vehicle_peak,
                max_regen_peak_journey_id=vehicle_peak_journey_id,
                max_regen_peak_source=vehicle_peak_source,
            )
        try:
            _put_journey(vehicle_id, current, journey_state, aggregate)
            break
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _journey_retry_delay(attempt)
    else:
        raise RuntimeError("offline journey aggregation contention")

    dispatched = 0
    for preference in list_preferences(vehicle_id, None):
        if not (
            preference.get("emailEnabled") is True
            and (preference.get("journeyEmailEnabled") is True
                 or preference.get("dailySummaryEmailEnabled") is True)
        ):
            continue
        identifier = reserve_journey_event(preference, vehicle_id, summary)
        if identifier and preference.get("journeyEmailEnabled") is True:
            dispatched += len(dispatch_journey(preference, identifier, vehicle_id, summary))
    events.update_item(
        Key={"eventId": marker_id},
        UpdateExpression="SET #status=:status, appliedAt=:applied",
        ExpressionAttributeNames={"#status": "status"},
        ExpressionAttributeValues={
            ":status": "PROCESSED", ":applied": int(time.time() * 1000),
        },
    )
    return "accepted", dispatched


def _reconcile_backfilled_journey_marker(vehicle_id, summaries):
    """Clear an offline-drive marker once REV38 supplied the matching trip."""
    if not summaries:
        return False
    started_at = min(summary.started_at for summary in summaries)
    ended_at = max(summary.ended_at for summary in summaries)
    distance_km = sum(summary.distance_km for summary in summaries)
    for attempt in range(SESSION_UPDATE_ATTEMPTS):
        current = sessions.get_item(
            Key={"vehicleId": vehicle_id}, ConsistentRead=True
        ).get("Item", {})
        version = int(current.get("version", 0))
        before = _charging_display_state(current)
        after = apply_backfilled_journey(
            before,
            started_at=started_at,
            ended_at=ended_at,
            distance_km=distance_km,
        )
        if after == before:
            return False
        item = dict(current)
        item.update({
            "vehicleId": vehicle_id,
            "version": version + 1,
            "chargingDisplay": _ddb(asdict(after)),
            "updatedAt": int(time.time() * 1000),
        })
        kwargs = {
            "Item": item,
            "ConditionExpression": "attribute_not_exists(vehicleId)",
        }
        if version:
            kwargs.update({
                "ConditionExpression": "#version=:version",
                "ExpressionAttributeNames": {"#version": "version"},
                "ExpressionAttributeValues": {":version": version},
            })
        try:
            sessions.put_item(**kwargs)
            return True
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _session_retry_delay(attempt)
    raise RuntimeError("offline journey reconciliation contention")


def _send_backfill_daily_corrections(vehicle_id, batch_id, summaries):
    if not summaries:
        return 0
    zurich = ZoneInfo("Europe/Zurich")
    all_events = _scan_all(events)
    delivered = 0
    dates = {
        datetime.fromtimestamp(summary.ended_at / 1000, timezone.utc)
        .astimezone(zurich).date()
        for summary in summaries
    }
    for report_day in dates:
        start = datetime.combine(report_day, datetime_time.min, zurich)
        end = start + timedelta(days=1)
        start_ms, end_ms = int(start.timestamp() * 1000), int(end.timestamp() * 1000)
        report_date = report_day.isoformat()
        for preference in list_preferences(vehicle_id, None):
            if not (
                preference.get("emailEnabled") is True
                and preference.get("dailySummaryEmailEnabled") is True
            ):
                continue
            prior_id = _daily_event_id(preference["userSub"], vehicle_id, report_date)
            if not any(item.get("eventId") == prior_id for item in all_events):
                continue
            correction_id = hashlib.sha256(
                f"{preference['userSub']}|{vehicle_id}|daily-correction|{report_date}|{batch_id}".encode()
            ).hexdigest()
            summary = aggregate_daily([
                item for item in all_events
                if item.get("userSub") == preference.get("userSub")
                and item.get("vehicleId") == vehicle_id
            ], start_ms, end_ms)
            now = int(time.time())
            try:
                events.put_item(Item={
                    "eventId": correction_id,
                    "eventType": "DAILY_SUMMARY_CORRECTION",
                    "userSub": preference["userSub"], "vehicleId": vehicle_id,
                    "reportDate": report_date, "batchId": batch_id,
                    "createdAt": now * 1000,
                    "expiresAt": now + event_retention_days * 86400,
                    "status": "RECORDED",
                }, ConditionExpression="attribute_not_exists(eventId)")
            except ClientError as error:
                if error.response.get("Error", {}).get("Code") == "ConditionalCheckFailedException":
                    continue
                raise
            subject, text = daily_correction_email(preference, report_date, summary)
            message = sns.publish(
                TopicArn=preference_email_topic(preference), Subject=subject[:100], Message=text,
                MessageAttributes={"recipientKey": {
                    "DataType": "String", "StringValue": str(preference["recipientKey"]),
                }},
            )
            record_deliveries(correction_id, [{"channel": "EMAIL", "messageId": message["MessageId"]}])
            delivered += 1
    return delivered


def handle_journey_backfill(event, vehicle_id, received_at):
    batch_id = ""
    if not journey_backfill_enabled:
        return _journey_backfill_ack(vehicle_id, batch_id, False, reason="disabled")
    try:
        envelope = _decode(event.get("payloadBase64"))
        if not isinstance(envelope, dict) or envelope.get("version") != 1:
            raise ValueError("invalid_envelope")
        if envelope.get("vehicleId") != vehicle_id:
            raise ValueError("vehicle_mismatch")
        batch_id = str(envelope.get("batchId", ""))
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._:-]{0,63}", batch_id):
            raise ValueError("invalid_batch_id")
        records = envelope.get("journeys")
        if not isinstance(records, list) or not 1 <= len(records) <= JOURNEY_BACKFILL_MAX_BATCH:
            raise ValueError("invalid_journey_count")
        statuses = []
        accepted_summaries = []
        for record in records:
            try:
                summary = _backfill_summary(record, received_at)
                status, _ = _record_backfilled_journey(vehicle_id, summary, received_at)
                statuses.append({"journeyId": summary.journey_id, "status": status})
                if status == "accepted":
                    accepted_summaries.append(summary)
            except ValueError as error:
                statuses.append({
                    "journeyId": str(record.get("journeyId", ""))[:80],
                    "status": "rejected", "reason": str(error),
                })
        _send_backfill_daily_corrections(
            vehicle_id, batch_id, accepted_summaries
        )
        _reconcile_backfilled_journey_marker(vehicle_id, accepted_summaries)
        return _journey_backfill_ack(vehicle_id, batch_id, True, statuses=statuses)
    except (ValueError, TypeError, json.JSONDecodeError) as error:
        return _journey_backfill_ack(
            vehicle_id, batch_id, False, reason=str(error) or "invalid_payload"
        )


def finalize_journey(vehicle_id, now_ms, finalize_stable_stop=False):
    """Atomically close one due journey and emit each user's email once."""
    for attempt in range(JOURNEY_UPDATE_ATTEMPTS):
        current = _read_journey_session(vehicle_id)
        state = apply_inactivity_timeout(_journey_state(current), now_ms)
        summary, reason = summarize_journey(
            state, now_ms, finalize_stable_stop=finalize_stable_stop
        )
        if reason == "not_due":
            return 0, reason
        try:
            aggregate = _drive_since_charge_state(current)
            trip_state = _trip_reset_state(current)
            trip_aggregate = _drive_since_trip_reset_state(current)
            measurement = measurement_from_journey(state)
            if measurement:
                aggregate = accumulate_drive_since_charge(
                    aggregate, measurement, _charge_reference_at(vehicle_id)
                )
                trip_aggregate = accumulate_drive_since_charge(
                    trip_aggregate, measurement, trip_state.reference_at
                )
            _put_journey(
                vehicle_id, current,
                clear_journey(state, reason=reason, completed_at=now_ms),
                aggregate, trip_reset=trip_state,
                drive_since_trip_reset=trip_aggregate,
            )
            break
        except ClientError as error:
            if error.response.get("Error", {}).get("Code") != "ConditionalCheckFailedException":
                raise
            _journey_retry_delay(attempt)
    else:
        raise RuntimeError("journey finalization contention")
    if not summary:
        return 0, reason
    dispatched = 0
    for preference in list_preferences(vehicle_id, None):
        if not (
            preference.get("emailEnabled") is True
            and (preference.get("journeyEmailEnabled") is True
                 or preference.get("dailySummaryEmailEnabled") is True)
        ):
            continue
        identifier = reserve_journey_event(preference, vehicle_id, summary)
        if identifier and preference.get("journeyEmailEnabled") is True:
            dispatched += len(dispatch_journey(
                preference, identifier, vehicle_id, summary
            ))
    return dispatched, reason


def finalize_due_journeys(now_ms):
    dispatched = 0
    evaluated = 0
    scan = {}
    while True:
        result = sessions.scan(**scan)
        for item in result.get("Items", []):
            state = _journey_state(item)
            journey_vehicle_id = item.get("journeyVehicleId")
            if journey_vehicle_id and state.active_id:
                count, _ = finalize_journey(journey_vehicle_id, now_ms)
                dispatched += count
                evaluated += 1
            elif state.active_id and not str(item.get("vehicleId", "")).startswith(
                JOURNEY_SESSION_PREFIX
            ):
                isolated = sessions.get_item(
                    Key={"vehicleId": _journey_session_id(item["vehicleId"])},
                    ConsistentRead=True,
                ).get("Item")
                if not isolated:
                    count, _ = finalize_journey(item["vehicleId"], now_ms)
                    dispatched += count
                    evaluated += 1
        key = result.get("LastEvaluatedKey")
        if not key:
            break
        scan["ExclusiveStartKey"] = key
    return {"accepted": True, "scheduled": True, "evaluated": evaluated,
            "deliveries": dispatched}


def handler(event, context):
    if event.get("type") == "daily_summary":
        return send_daily_summaries(int(time.time() * 1000))
    if event.get("Records") and all(
        record.get("eventSource") == "aws:sqs" for record in event["Records"]
    ):
        dispatched = 0
        for record in event["Records"]:
            message = json.loads(record.get("body") or "{}")
            dispatched += (validate_charging_summary(message, int(time.time() * 1000))
                           if message.get("type") == "charging_summary" else
                           validate_charging_stop(message, int(time.time() * 1000)))
        return {"accepted": True, "delayed": True, "deliveries": dispatched}
    if event.get("source") == "aws.events":
        return finalize_due_journeys(int(time.time() * 1000))
    topic = str(event.get("mqttTopic", ""))
    parts = topic.split("/")
    if len(parts) < 3 or parts[0] != "mot":
        return {"accepted": False, "reason": "invalid_topic"}
    vehicle_id = parts[1]
    suffix = "/".join(parts[2:])
    received_at = int(event.get("receivedAt") or time.time() * 1000)
    if suffix == "history/backfill/v1":
        return handle_history_backfill(event, vehicle_id)
    if suffix == "journey/backfill/v1":
        return handle_journey_backfill(event, vehicle_id, received_at)
    if suffix == "charge/backfill/v1":
        return handle_charge_backfill(event, vehicle_id, received_at)
    if suffix == "telemetry/state/v1":
        try:
            children = _envelope_events(event, vehicle_id, received_at)
            raw = base64.b64decode(event.get("payloadBase64") or "")
            envelope = json.loads(raw.decode("utf-8"), parse_float=Decimal)
            offline_status = reconcile_offline_envelope(
                vehicle_id, envelope.get("values") or {}, received_at
            )
            results = [handler(child, context) for child in children]
        except (ValueError, UnicodeDecodeError, json.JSONDecodeError):
            return {"accepted": False, "reason": "invalid_envelope"}
        return {
            "accepted": True,
            "relevant": bool(results),
            "format": "telemetry-state-v1",
            "signals": len(results),
            "deliveries": sum(result.get("deliveries", 0) for result in results),
            "offlineActivity": offline_status,
        }
    if suffix not in RELEVANT_SUFFIXES:
        return {"accepted": True, "relevant": False}
    value = _decode(
        event.get("payloadBase64"),
        allow_plain_counter_id=(suffix == "journey/energy_counter_id"),
    )
    dispatched = 0
    if suffix in SUPPLY_SUFFIXES:
        was_low = update_supply_state(vehicle_id, suffix, value, received_at)
        if suffix in {"system/supply_undervoltage", "system/supply_overvoltage"} and value is True and not was_low:
            supply = sessions.get_item(
                Key={"vehicleId": vehicle_id}, ConsistentRead=True
            ).get("Item", {})
            voltage = _number(supply.get("supplyVoltage"))
            voltage_at = int(supply.get("supplyVoltageAt", 0) or 0)
            if not (
                isinstance(voltage, (int, float)) and not isinstance(voltage, bool)
                and 6 <= float(voltage) <= 18
                and 0 <= received_at - voltage_at <= 5 * 60 * 1000
            ):
                voltage = None
            for preference in list_preferences(vehicle_id, None):
                if not (
                    preference.get("supplyUndervoltageEmailEnabled") is True
                    or preference.get("supplyUndervoltageSmsEnabled") is True
                ):
                    continue
                identifier = reserve_supply_event(
                    preference, vehicle_id, received_at, voltage,
                    "SUPPLY_OVERVOLTAGE" if suffix.endswith("overvoltage") else "SUPPLY_UNDERVOLTAGE",
                )
                if identifier:
                    dispatch = dispatch_supply_overvoltage if suffix.endswith("overvoltage") else dispatch_supply_undervoltage
                    dispatched += len(dispatch(
                        preference, identifier, vehicle_id, voltage, received_at
                    ))
    if suffix in TYRE_SUFFIXES:
        was_alarm = update_tyre_state(vehicle_id, suffix, value, received_at)
        if suffix == "vehicle/tyre_pressure_alarm" and value is True:
            pressures = current_tyre_pressures(vehicle_id, received_at)
            for preference in list_preferences(vehicle_id, None):
                if preference.get("tyrePressureEmailEnabled") is True:
                    reserve_daily_tyre_alarm(
                        preference, vehicle_id, pressures, received_at
                    )
                if preference.get("tyrePressureSmsEnabled") is True and not was_alarm:
                    identifier = reserve_supply_event(
                        preference, vehicle_id, received_at, None, "TYRE_PRESSURE_ALARM"
                    )
                    if identifier:
                        dispatched += len(dispatch_tyre_pressure_alarm(
                            preference, identifier, vehicle_id, pressures, received_at
                        ))
    if suffix in CHARGING_SUFFIXES:
        before, after = update_session(vehicle_id, suffix, value, received_at)
        if (
            suffix == "charging/is_charging"
            and value is False
            and after.stop_candidate_at == received_at
        ):
            enqueue_charging_stop(vehicle_id, after)
    if suffix in CHARGING_DISPLAY_SUFFIXES:
        summary_before, summary_after = update_charging_states(
            vehicle_id, suffix, value, received_at
        )
        if suffix == "charging/is_charging" and value is False and summary_after.stop_candidate_at == received_at:
            enqueue_charging_summary(vehicle_id, summary_after)
        if suffix == "charging/plugged" and value is False and summary_before.active:
            dispatched += send_charging_summaries(vehicle_id, summary_before, received_at, "unplugged")
    if suffix == "display/soc":
        for preference in list_preferences(vehicle_id):
            threshold = float(preference.get("threshold", 80))
            crossing = crossed_threshold(before, after, threshold)
            if not crossing:
                continue
            identifier = reserve_event(
                preference, vehicle_id, crossing, threshold, received_at
            )
            if identifier:
                dispatched += len(dispatch(
                    preference, identifier, vehicle_id, threshold, crossing.current_soc
                ))
    if suffix in JOURNEY_SUFFIXES:
        state, resumed_after_stable_stop = update_journey(
            vehicle_id, suffix, value, received_at
        )
        if resumed_after_stable_stop:
            completed, _ = finalize_journey(
                vehicle_id, received_at, finalize_stable_stop=True
            )
            dispatched += completed
            state, _ = update_journey(vehicle_id, suffix, value, received_at)
        if (
            state.active_id and state.stopped_at
            and (
                state.charging_after_stop
                or received_at - state.stopped_at >= STOP_DELAY_MS
            )
        ):
            completed, _ = finalize_journey(vehicle_id, received_at)
            dispatched += completed
    if suffix in TRIP_RESET_SUFFIXES:
        update_trip_reset(vehicle_id, value, received_at)
    return {"accepted": True, "relevant": True, "deliveries": dispatched}
