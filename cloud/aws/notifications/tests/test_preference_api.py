import importlib.util
import json
import sys
import types
import unittest
from pathlib import Path


SOURCE = Path(__file__).resolve().parents[1] / "preference_api.py"


class FakeTable:
    def __init__(self, item=None, query_items=None):
        self.item = dict(item or {})
        self.query_items = [dict(value) for value in (query_items or [])]

    def get_item(self, **_kwargs):
        return {"Item": dict(self.item)} if self.item else {}

    def put_item(self, Item):
        self.item = dict(Item)

    def query(self, **kwargs):
        assert kwargs["IndexName"] == "user-email-index"
        values = kwargs["ExpressionAttributeValues"]
        return {"Items": [
            dict(item) for item in self.query_items
            if item.get("userSub") == values[":user"]
            and item.get("email") == values[":email"]
        ]}

    def update_item(self, Key, UpdateExpression, ConditionExpression,
                    ExpressionAttributeValues):
        assert UpdateExpression == "SET emailConfirmed=:confirmed"
        assert ConditionExpression == "emailSubscriptionArn=:subscription"
        assert self.item.get("emailSubscriptionArn") == ExpressionAttributeValues[":subscription"]
        self.item["emailConfirmed"] = ExpressionAttributeValues[":confirmed"]


class FakeSns:
    def __init__(self):
        self.subscriptions = []
        self.subscription_attributes = {}
        self.created_topics = []

    def create_topic(self, **kwargs):
        self.created_topics.append(kwargs)
        return {"TopicArn": f"arn:account:{kwargs['Name']}"}

    def subscribe(self, **kwargs):
        self.subscriptions.append(kwargs)
        return {"SubscriptionArn": "pending"}

    def get_subscription_attributes(self, SubscriptionArn):
        return {"Attributes": dict(self.subscription_attributes.get(
            SubscriptionArn, {"PendingConfirmation": "true"}
        ))}


def load_module(preference_item=None, read_only_vehicle_ids="", query_items=None):
    preference = FakeTable(preference_item, query_items)
    access = FakeTable({"status": "ACTIVE"})
    sns = FakeSns()
    boto3 = types.ModuleType("boto3")
    boto3.resource = lambda _name: types.SimpleNamespace(
        Table=lambda name: preference if name == "preferences" else access
    )
    boto3.client = lambda _name: sns
    previous = sys.modules.get("boto3")
    sys.modules["boto3"] = boto3
    module = importlib.util.module_from_spec(
        importlib.util.spec_from_file_location("journey_preference_api", SOURCE)
    )
    old_environment = __import__("os").environ.copy()
    __import__("os").environ.update({
        "PREFERENCE_TABLE_NAME": "preferences",
        "ACCESS_TABLE_NAME": "access",
        "EMAIL_TOPIC_ARN": "arn:email",
        "USER_EMAIL_TOPIC_PREFIX": "mot-dev-user-notifications",
        "READ_ONLY_VEHICLE_IDS": read_only_vehicle_ids,
    })
    try:
        module.__spec__.loader.exec_module(module)
    finally:
        __import__("os").environ.clear()
        __import__("os").environ.update(old_environment)
        if previous is None:
            sys.modules.pop("boto3", None)
        else:
            sys.modules["boto3"] = previous
    return module, preference, sns


def event(method="GET", body=None, vehicle_id="pioneer"):
    return {
        "requestContext": {
            "http": {"method": method},
            "authorizer": {"jwt": {"claims": {"sub": "user-a"}}},
        },
        "pathParameters": {"vehicleId": vehicle_id},
        "body": json.dumps(body) if body is not None else None,
    }


class JourneyPreferenceApiTests(unittest.TestCase):
    def test_notification_language_defaults_to_german_and_is_validated(self):
        module, preference, _ = load_module()
        self.assertEqual("de", json.loads(module.handler(event(), None)["body"])["notificationLanguage"])
        rejected = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "notificationLanguage": "es",
        }), None)
        self.assertEqual(400, rejected["statusCode"])
        accepted = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "notificationLanguage": "fr",
        }), None)
        self.assertEqual(200, accepted["statusCode"])
        self.assertEqual("fr", preference.item["notificationLanguage"])

    def test_unit_system_defaults_to_metric_and_is_validated(self):
        module, preference, _ = load_module()
        self.assertEqual("metric", json.loads(module.handler(event(), None)["body"])["unitSystem"])
        rejected = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "unitSystem": "us",
        }), None)
        self.assertEqual(400, rejected["statusCode"])
        accepted = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "unitSystem": "uk",
        }), None)
        self.assertEqual(200, accepted["statusCode"])
        self.assertEqual("uk", preference.item["unitSystem"])

    def test_old_client_preserves_existing_unit_system(self):
        module, preference, _ = load_module({
            "vehicleId": "pioneer", "userSub": "user-a", "unitSystem": "uk",
        })
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
        }), None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual("uk", preference.item["unitSystem"])

    def test_read_only_vehicle_get_is_disabled_without_preference_lookup(self):
        module, preference, sns = load_module(
            {"emailEnabled": True, "email": "old@example.com"},
            read_only_vehicle_ids="demo-pioneer",
        )
        result = module.handler(event(vehicle_id="demo-pioneer"), None)
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertTrue(body["readOnly"])
        self.assertFalse(body["emailEnabled"])
        self.assertEqual([], sns.subscriptions)

    def test_read_only_vehicle_put_cannot_subscribe_or_write(self):
        module, preference, sns = load_module(read_only_vehicle_ids="demo-pioneer")
        result = module.handler(event("PUT", {
            "enabled": True, "threshold": 80, "emailEnabled": True,
            "email": "victim@example.com",
        }, vehicle_id="demo-pioneer"), None)
        self.assertEqual(403, result["statusCode"])
        self.assertEqual("notifications_read_only", json.loads(result["body"])["error"])
        self.assertEqual({}, preference.item)
        self.assertEqual([], sns.subscriptions)

    def test_default_is_off(self):
        module, _, _ = load_module()
        result = module.handler(event(), None)
        self.assertEqual(200, result["statusCode"])
        body = json.loads(result["body"])
        self.assertFalse(body["journeyEmailEnabled"])
        self.assertFalse(body["chargingSummaryEmailEnabled"])
        self.assertFalse(body["dailySummaryEmailEnabled"])
        self.assertFalse(body["supplyUndervoltageEmailEnabled"])
        self.assertFalse(body["supplyUndervoltageSmsEnabled"])
        self.assertFalse(body["chargingStopEmailEnabled"])
        self.assertEqual(80, body["chargingStopThreshold"])
        self.assertEqual(140, body["rangeKmAt100"])
        self.assertEqual(0, body["rangeReserveSoc"])

    def test_range_settings_are_persisted(self):
        module, preference, _ = load_module()
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "rangeKmAt100": 220, "rangeReserveSoc": 15,
        }), None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(220, preference.item["rangeKmAt100"])
        self.assertEqual(15, preference.item["rangeReserveSoc"])

    def test_old_client_preserves_range_settings(self):
        module, preference, _ = load_module({
            "vehicleId": "pioneer", "userSub": "user-a",
            "rangeKmAt100": 180, "rangeReserveSoc": 12,
        })
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
        }), None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(180, preference.item["rangeKmAt100"])
        self.assertEqual(12, preference.item["rangeReserveSoc"])

    def test_range_settings_are_bounded(self):
        module, _, _ = load_module()
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "rangeKmAt100": 140, "rangeReserveSoc": 51,
        }), None)
        self.assertEqual(400, result["statusCode"])
        self.assertEqual("invalid_range_reserve_soc", json.loads(result["body"])["error"])

    def test_get_reconciles_confirmed_sns_subscription(self):
        previous = {
            "vehicleId": "pioneer", "userSub": "user-a", "enabled": True,
            "threshold": 80, "emailEnabled": True,
            "email": "driver@example.com", "emailConfirmed": False,
            "emailSubscriptionArn": "arn:confirmed",
        }
        module, preference, sns = load_module(previous)
        sns.subscription_attributes["arn:confirmed"] = {"PendingConfirmation": "false"}
        result = module.handler(event(), None)
        self.assertTrue(json.loads(result["body"])["emailConfirmed"])
        self.assertTrue(preference.item["emailConfirmed"])

    def test_get_keeps_pending_sns_subscription_unconfirmed(self):
        previous = {
            "vehicleId": "pioneer", "userSub": "user-a", "enabled": True,
            "threshold": 80, "emailEnabled": True,
            "email": "driver@example.com", "emailConfirmed": False,
            "emailSubscriptionArn": "arn:pending",
        }
        module, preference, _ = load_module(previous)
        result = module.handler(event(), None)
        self.assertFalse(json.loads(result["body"])["emailConfirmed"])
        self.assertFalse(preference.item["emailConfirmed"])

    def test_journey_email_requires_email_channel(self):
        module, _, _ = load_module()
        result = module.handler(event("PUT", {
            "enabled": False,
            "threshold": 80,
            "emailEnabled": False,
            "journeyEmailEnabled": True,
        }), None)
        self.assertEqual(400, result["statusCode"])
        self.assertEqual("journey_email_requires_email", json.loads(result["body"])["error"])

    def test_charging_stop_email_requires_email_channel(self):
        module, _, _ = load_module()
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "chargingStopEmailEnabled": True, "chargingStopThreshold": 75,
        }), None)
        self.assertEqual(400, result["statusCode"])
        self.assertEqual(
            "charging_stop_email_requires_email",
            json.loads(result["body"])["error"],
        )

    def test_charging_summary_requires_email_and_persists(self):
        module, _, _ = load_module()
        denied = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "chargingSummaryEmailEnabled": True,
        }), None)
        self.assertEqual("charging_summary_email_requires_email", json.loads(denied["body"])["error"])
        module, preference, _ = load_module()
        accepted = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": True,
            "chargingSummaryEmailEnabled": True, "email": "driver@example.com",
        }), None)
        self.assertEqual(200, accepted["statusCode"])
        self.assertTrue(preference.item["chargingSummaryEmailEnabled"])

    def test_daily_summary_requires_email_and_persists(self):
        module, _, _ = load_module()
        denied = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "dailySummaryEmailEnabled": True,
        }), None)
        self.assertEqual(
            "daily_summary_email_requires_email", json.loads(denied["body"])["error"]
        )
        module, preference, _ = load_module()
        accepted = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": True,
            "dailySummaryEmailEnabled": True, "email": "driver@example.com",
        }), None)
        self.assertEqual(200, accepted["statusCode"])
        self.assertTrue(preference.item["dailySummaryEmailEnabled"])

    def test_charging_stop_has_independent_threshold(self):
        module, preference, _ = load_module()
        result = module.handler(event("PUT", {
            "enabled": True, "threshold": 90, "emailEnabled": True,
            "chargingStopEmailEnabled": True, "chargingStopThreshold": 70,
            "email": "driver@example.com",
        }), None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(90, preference.item["threshold"])
        self.assertEqual(70, preference.item["chargingStopThreshold"])
        self.assertTrue(preference.item["chargingStopEmailEnabled"])

    def test_opt_in_is_persisted_and_subscribes_new_email(self):
        module, preference, sns = load_module()
        result = module.handler(event("PUT", {
            "enabled": False,
            "threshold": 80,
            "emailEnabled": True,
            "journeyEmailEnabled": True,
            "email": "driver@example.com",
        }), None)
        self.assertEqual(200, result["statusCode"])
        self.assertTrue(preference.item["journeyEmailEnabled"])
        self.assertTrue(json.loads(result["body"])["journeyEmailEnabled"])
        self.assertEqual(1, len(sns.subscriptions))
        self.assertEqual(1, len(sns.created_topics))
        self.assertEqual(preference.item["emailTopicArn"], sns.subscriptions[0]["TopicArn"])

    def test_same_account_email_reuses_confirmed_subscription_without_new_confirmation(self):
        existing = {
            "vehicleId": "first-car", "userSub": "user-a",
            "email": "shared@example.com", "emailEnabled": True,
            "emailConfirmed": True, "recipientKey": "legacy-key",
            "emailSubscriptionArn": "arn:confirmed",
        }
        module, preference, sns = load_module(query_items=[existing])
        sns.subscription_attributes["arn:confirmed"] = {
            "PendingConfirmation": "false",
            "FilterPolicy": json.dumps({"recipientKey": ["legacy-key"]}),
        }
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": True,
            "email": "shared@example.com",
        }, vehicle_id="second-car"), None)
        self.assertEqual(200, result["statusCode"])
        self.assertTrue(preference.item["emailConfirmed"])
        self.assertEqual("arn:confirmed", preference.item["emailSubscriptionArn"])
        self.assertEqual([], sns.subscriptions)
        self.assertEqual([], sns.created_topics)
        self.assertEqual("legacy-key", preference.item["recipientKey"])

    def test_other_account_records_are_not_reused(self):
        other = {
            "vehicleId": "other-car", "userSub": "user-b",
            "email": "shared@example.com", "emailConfirmed": True,
            "emailSubscriptionArn": "arn:other",
        }
        module, preference, sns = load_module(query_items=[other])
        result = module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": True,
            "email": "shared@example.com",
        }), None)
        self.assertEqual(200, result["statusCode"])
        self.assertFalse(preference.item["emailConfirmed"])
        self.assertEqual(1, len(sns.created_topics))
        self.assertEqual(1, len(sns.subscriptions))
        self.assertNotEqual("arn:other", preference.item["emailSubscriptionArn"])

    def test_old_client_preserves_opt_in_until_email_channel_is_disabled(self):
        previous = {
            "vehicleId": "pioneer", "userSub": "user-a", "enabled": False,
            "threshold": 80, "emailEnabled": True, "journeyEmailEnabled": True,
            "dailySummaryEmailEnabled": True,
            "email": "driver@example.com", "emailConfirmed": True,
        }
        module, preference, _ = load_module(previous)
        module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": True,
            "email": "driver@example.com",
        }), None)
        self.assertTrue(preference.item["journeyEmailEnabled"])
        self.assertTrue(preference.item["dailySummaryEmailEnabled"])

        module.handler(event("PUT", {
            "enabled": False, "threshold": 80, "emailEnabled": False,
            "email": "driver@example.com",
        }), None)
        self.assertFalse(preference.item["journeyEmailEnabled"])
        self.assertFalse(preference.item["dailySummaryEmailEnabled"])


if __name__ == "__main__":
    unittest.main()
