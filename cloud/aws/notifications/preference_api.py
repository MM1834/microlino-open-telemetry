"""Authorized NTF-001 per-user/per-vehicle preference API."""

import hashlib
import json
import os
import re
import time

import boto3


dynamodb = boto3.resource("dynamodb")
preferences = dynamodb.Table(os.environ["PREFERENCE_TABLE_NAME"])
access = dynamodb.Table(os.environ["ACCESS_TABLE_NAME"])
sns = boto3.client("sns")
email_topic_arn = os.environ["EMAIL_TOPIC_ARN"]
user_email_topic_prefix = os.environ.get(
    "USER_EMAIL_TOPIC_PREFIX", "mot-user-notifications"
)
read_only_vehicle_ids = {
    item.strip()
    for item in os.environ.get("READ_ONLY_VEHICLE_IDS", "").split(",")
    if item.strip()
}

EMAIL = re.compile(r"^[^\s@]+@[^\s@]+\.[^\s@]+$")
PHONE = re.compile(r"^\+(41|49)[1-9][0-9]{7,11}$")
NOTIFICATION_LANGUAGES = {"de", "en", "fr", "it"}
UNIT_SYSTEMS = {"metric", "uk"}


def response(status, body):
    return {
        "statusCode": status,
        "headers": {"content-type": "application/json", "cache-control": "no-store"},
        "body": json.dumps(body, separators=(",", ":")),
    }


def caller_sub(event):
    claims = event.get("requestContext", {}).get("authorizer", {}).get("jwt", {}).get("claims", {})
    return str(claims.get("sub", "")).strip()


def authorized(user_sub, vehicle_id):
    item = access.get_item(
        Key={"userSub": user_sub, "vehicleId": vehicle_id}, ConsistentRead=True
    ).get("Item", {})
    return item.get("status") == "ACTIVE"


def recipient_key(user_sub, email):
    return hashlib.sha256(
        f"{user_sub}|{email.lower()}".encode()
    ).hexdigest()


def account_email_preferences(user_sub, email):
    """Return only this account's records for the requested delivery address."""
    return preferences.query(
        IndexName="user-email-index",
        KeyConditionExpression="userSub = :user AND email = :email",
        ExpressionAttributeValues={":user": user_sub, ":email": email},
        ConsistentRead=False,
    ).get("Items", [])


def account_topic_arn(user_sub):
    suffix = hashlib.sha256(user_sub.encode()).hexdigest()[:24]
    return sns.create_topic(
        Name=f"{user_email_topic_prefix}-{suffix}",
        Attributes={"DisplayName": "Microlino Open Telemetry"},
        Tags=[
            {"Key": "project", "Value": "mot"},
            {"Key": "component", "Value": "account-notifications"},
        ],
    )["TopicArn"]


def subscription_confirmed(subscription_arn):
    if not subscription_arn or subscription_arn.lower().startswith("pending"):
        return False
    attributes = sns.get_subscription_attributes(
        SubscriptionArn=subscription_arn
    ).get("Attributes", {})
    return attributes.get("PendingConfirmation") == "false"


def public(item):
    if not item:
        return {
            "enabled": False, "threshold": 80,
            "rangeKmAt100": 140, "rangeReserveSoc": 0,
            "emailEnabled": False, "smsEnabled": False,
            "journeyEmailEnabled": False,
            "chargingSummaryEmailEnabled": False,
            "dailySummaryEmailEnabled": False,
            "supplyUndervoltageEmailEnabled": False,
            "supplyUndervoltageSmsEnabled": False,
            "tyrePressureEmailEnabled": False,
            "tyrePressureSmsEnabled": False,
            "chargingStopEmailEnabled": False, "chargingStopThreshold": 80,
            "notificationLanguage": "de",
            "unitSystem": "metric",
            "emailConfirmed": False, "smsConfirmed": False,
            "readOnly": False,
        }
    result = {
        key: item.get(key) for key in (
            "vehicleId", "enabled", "threshold", "emailEnabled", "smsEnabled",
            "journeyEmailEnabled", "chargingSummaryEmailEnabled", "dailySummaryEmailEnabled",
            "supplyUndervoltageEmailEnabled", "supplyUndervoltageSmsEnabled",
            "tyrePressureEmailEnabled", "tyrePressureSmsEnabled",
            "email", "phoneE164", "emailConfirmed",
            "chargingStopEmailEnabled", "chargingStopThreshold",
            "smsConfirmed", "rangeKmAt100", "rangeReserveSoc",
            "notificationLanguage", "unitSystem", "updatedAt"
        )
    }
    result["journeyEmailEnabled"] = item.get("journeyEmailEnabled") is True
    result["chargingSummaryEmailEnabled"] = item.get("chargingSummaryEmailEnabled") is True
    result["dailySummaryEmailEnabled"] = item.get("dailySummaryEmailEnabled") is True
    result["supplyUndervoltageEmailEnabled"] = item.get("supplyUndervoltageEmailEnabled") is True
    result["supplyUndervoltageSmsEnabled"] = item.get("supplyUndervoltageSmsEnabled") is True
    result["tyrePressureEmailEnabled"] = item.get("tyrePressureEmailEnabled") is True
    result["tyrePressureSmsEnabled"] = item.get("tyrePressureSmsEnabled") is True
    result["chargingStopEmailEnabled"] = item.get("chargingStopEmailEnabled") is True
    result["readOnly"] = False
    result["threshold"] = int(result.get("threshold") or 80)
    result["chargingStopThreshold"] = int(result.get("chargingStopThreshold") or 80)
    result["rangeKmAt100"] = int(result.get("rangeKmAt100") or 140)
    result["rangeReserveSoc"] = int(result.get("rangeReserveSoc") or 0)
    result["notificationLanguage"] = (
        item.get("notificationLanguage")
        if item.get("notificationLanguage") in NOTIFICATION_LANGUAGES else "de"
    )
    result["unitSystem"] = (
        item.get("unitSystem") if item.get("unitSystem") in UNIT_SYSTEMS else "metric"
    )
    result["updatedAt"] = int(result.get("updatedAt") or 0)
    return result


def reconcile_email_confirmation(key, item):
    """Refresh the portal flag from the authoritative SNS subscription state."""
    if not item or item.get("emailEnabled") is not True:
        return item
    subscription_arn = str(item.get("emailSubscriptionArn", "")).strip()
    if not subscription_arn or subscription_arn.lower().startswith("pending"):
        return item
    try:
        attributes = sns.get_subscription_attributes(
            SubscriptionArn=subscription_arn
        ).get("Attributes", {})
        confirmed = attributes.get("PendingConfirmation") == "false"
    except Exception as error:
        code = getattr(error, "response", {}).get("Error", {}).get("Code", "")
        if code not in ("NotFound", "NotFoundException"):
            raise
        confirmed = False
    if item.get("emailConfirmed") is confirmed:
        return item
    try:
        preferences.update_item(
            Key=key,
            UpdateExpression="SET emailConfirmed=:confirmed",
            ConditionExpression="emailSubscriptionArn=:subscription",
            ExpressionAttributeValues={
                ":confirmed": confirmed,
                ":subscription": subscription_arn,
            },
        )
    except Exception as error:
        code = getattr(error, "response", {}).get("Error", {}).get("Code", "")
        if code != "ConditionalCheckFailedException":
            raise
        return preferences.get_item(Key=key, ConsistentRead=True).get("Item", {})
    return {**item, "emailConfirmed": confirmed}


def handler(event, context):
    method = event.get("requestContext", {}).get("http", {}).get("method", "GET")
    user_sub = caller_sub(event)
    vehicle_id = str((event.get("pathParameters") or {}).get("vehicleId", "")).strip()
    if not user_sub:
        return response(401, {"error": "unauthorized"})
    if not vehicle_id or not authorized(user_sub, vehicle_id):
        return response(404, {"error": "vehicle_not_found"})
    if vehicle_id in read_only_vehicle_ids:
        if method == "GET":
            result = public(None)
            result["readOnly"] = True
            return response(200, result)
        if method == "PUT":
            return response(403, {"error": "notifications_read_only"})
    key = {"vehicleId": vehicle_id, "userSub": user_sub}
    if method == "GET":
        item = preferences.get_item(Key=key, ConsistentRead=True).get("Item")
        return response(200, public(reconcile_email_confirmation(key, item)))
    if method != "PUT":
        return response(405, {"error": "method_not_allowed"})
    previous = preferences.get_item(Key=key, ConsistentRead=True).get("Item", {})
    try:
        body = json.loads(event.get("body") or "{}")
        threshold = int(body.get("threshold", 80))
        charging_stop_threshold = int(body.get(
            "chargingStopThreshold", previous.get("chargingStopThreshold", 80)
        ))
        range_km_at_100 = int(body.get(
            "rangeKmAt100", previous.get("rangeKmAt100", 140)
        ))
        range_reserve_soc = int(body.get(
            "rangeReserveSoc", previous.get("rangeReserveSoc", 0)
        ))
    except (TypeError, ValueError, json.JSONDecodeError):
        return response(400, {"error": "invalid_request"})
    if threshold < 50 or threshold > 100:
        return response(400, {"error": "invalid_threshold"})
    if charging_stop_threshold < 50 or charging_stop_threshold > 100:
        return response(400, {"error": "invalid_charging_stop_threshold"})
    if range_km_at_100 < 20 or range_km_at_100 > 500:
        return response(400, {"error": "invalid_range_km_at_100"})
    if range_reserve_soc < 0 or range_reserve_soc > 50:
        return response(400, {"error": "invalid_range_reserve_soc"})
    email = str(body.get("email", previous.get("email", ""))).strip().lower()
    phone = re.sub(
        r"[\s()-]", "",
        str(body.get("phoneE164", previous.get("phoneE164", ""))).strip()
    )
    email_enabled = body.get("emailEnabled") is True
    journey_email_requested = body.get(
        "journeyEmailEnabled", previous.get("journeyEmailEnabled", False)
    ) is True
    journey_email_enabled = journey_email_requested and email_enabled
    charging_summary_requested = body.get(
        "chargingSummaryEmailEnabled", previous.get("chargingSummaryEmailEnabled", False)
    ) is True
    charging_summary_email_enabled = charging_summary_requested and email_enabled
    daily_summary_requested = body.get(
        "dailySummaryEmailEnabled", previous.get("dailySummaryEmailEnabled", False)
    ) is True
    daily_summary_email_enabled = daily_summary_requested and email_enabled
    supply_email_requested = body.get(
        "supplyUndervoltageEmailEnabled",
        previous.get("supplyUndervoltageEmailEnabled", False),
    ) is True
    supply_email_enabled = supply_email_requested and email_enabled
    tyre_email_requested = body.get(
        "tyrePressureEmailEnabled", previous.get("tyrePressureEmailEnabled", False)
    ) is True
    tyre_email_enabled = tyre_email_requested and email_enabled
    charging_stop_requested = body.get(
        "chargingStopEmailEnabled", previous.get("chargingStopEmailEnabled", False)
    ) is True
    charging_stop_email_enabled = charging_stop_requested and email_enabled
    sms_enabled = body.get("smsEnabled") is True
    supply_sms_requested = body.get(
        "supplyUndervoltageSmsEnabled",
        previous.get("supplyUndervoltageSmsEnabled", False),
    ) is True
    supply_sms_enabled = supply_sms_requested and sms_enabled
    tyre_sms_requested = body.get(
        "tyrePressureSmsEnabled", previous.get("tyrePressureSmsEnabled", False)
    ) is True
    tyre_sms_enabled = tyre_sms_requested and sms_enabled
    notification_language = str(body.get(
        "notificationLanguage", previous.get("notificationLanguage", "de")
    )).lower()
    if notification_language not in NOTIFICATION_LANGUAGES:
        return response(400, {"error": "invalid_notification_language"})
    unit_system = str(body.get(
        "unitSystem", previous.get("unitSystem", "metric")
    )).lower()
    if unit_system not in UNIT_SYSTEMS:
        return response(400, {"error": "invalid_unit_system"})
    if email_enabled and not EMAIL.fullmatch(email):
        return response(400, {"error": "invalid_email"})
    if sms_enabled and not PHONE.fullmatch(phone):
        return response(400, {"error": "invalid_phone"})
    if sms_enabled and previous.get("phoneE164") != phone:
        return response(409, {"error": "sms_verification_required"})
    if sms_enabled and previous.get("smsConfirmed") is not True:
        return response(409, {"error": "sms_verification_required"})
    if "journeyEmailEnabled" in body and journey_email_requested and not email_enabled:
        return response(400, {"error": "journey_email_requires_email"})
    if charging_summary_requested and not email_enabled:
        return response(400, {"error": "charging_summary_email_requires_email"})
    if "dailySummaryEmailEnabled" in body and daily_summary_requested and not email_enabled:
        return response(400, {"error": "daily_summary_email_requires_email"})
    if charging_stop_requested and not email_enabled:
        return response(400, {"error": "charging_stop_email_requires_email"})
    if supply_email_requested and not email_enabled:
        return response(400, {"error": "supply_undervoltage_email_requires_email"})
    if supply_sms_requested and not sms_enabled:
        return response(400, {"error": "supply_undervoltage_sms_requires_sms"})
    if tyre_email_requested and not email_enabled:
        return response(400, {"error": "tyre_pressure_email_requires_email"})
    if tyre_sms_requested and not sms_enabled:
        return response(400, {"error": "tyre_pressure_sms_requires_sms"})

    item = {
        **key,
        "enabled": body.get("enabled") is True,
        "threshold": threshold,
        "emailEnabled": email_enabled,
        "journeyEmailEnabled": journey_email_enabled,
        "chargingSummaryEmailEnabled": charging_summary_email_enabled,
        "dailySummaryEmailEnabled": daily_summary_email_enabled,
        "supplyUndervoltageEmailEnabled": supply_email_enabled,
        "supplyUndervoltageSmsEnabled": supply_sms_enabled,
        "tyrePressureEmailEnabled": tyre_email_enabled,
        "tyrePressureSmsEnabled": tyre_sms_enabled,
        "chargingStopEmailEnabled": charging_stop_email_enabled,
        "chargingStopThreshold": charging_stop_threshold,
        "rangeKmAt100": range_km_at_100,
        "rangeReserveSoc": range_reserve_soc,
        "notificationLanguage": notification_language,
        "unitSystem": unit_system,
        "smsEnabled": sms_enabled,
        "email": email,
        "phoneE164": phone,
        "emailConfirmed": previous.get("email") == email and previous.get("emailConfirmed") is True,
        "smsConfirmed": previous.get("phoneE164") == phone and previous.get("smsConfirmed") is True,
        "recipientKey": (
            previous.get("recipientKey")
            if email and previous.get("email") == email and previous.get("recipientKey")
            else recipient_key(user_sub, email) if email else "disabled"
        ),
        "updatedAt": int(time.time() * 1000),
    }
    needs_subscription = email_enabled and (
        previous.get("email") != email or not previous.get("emailSubscriptionArn")
    )
    if needs_subscription:
        matches = [
            candidate for candidate in account_email_preferences(user_sub, email)
            if candidate.get("vehicleId") != vehicle_id
            and candidate.get("emailSubscriptionArn")
        ]
        reusable = next(
            (candidate for candidate in matches if candidate.get("emailConfirmed") is True),
            matches[0] if matches else None,
        )
        if reusable:
            item["recipientKey"] = reusable.get("recipientKey") or item["recipientKey"]
            item["emailSubscriptionArn"] = reusable["emailSubscriptionArn"]
            item["emailTopicArn"] = reusable.get("emailTopicArn", email_topic_arn)
            item["emailConfirmed"] = subscription_confirmed(item["emailSubscriptionArn"])
        else:
            item["emailTopicArn"] = account_topic_arn(user_sub)
            subscription = sns.subscribe(
                TopicArn=item["emailTopicArn"],
                Protocol="email",
                Endpoint=email,
                Attributes={"FilterPolicy": json.dumps({"recipientKey": [item["recipientKey"]]})},
                ReturnSubscriptionArn=True,
            )
            item["emailSubscriptionArn"] = subscription.get(
                "SubscriptionArn", "PendingConfirmation"
            )
    elif previous.get("emailSubscriptionArn"):
        item["emailSubscriptionArn"] = previous["emailSubscriptionArn"]
        item["emailTopicArn"] = previous.get("emailTopicArn", email_topic_arn)
    preferences.put_item(Item=item)
    return response(200, public(item))
