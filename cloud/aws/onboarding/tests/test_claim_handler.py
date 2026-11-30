from __future__ import annotations

import importlib.util
import json
from pathlib import Path
import sys
import types
import unittest


ROOT = Path(__file__).resolve().parents[4]
HANDLER = ROOT / "cloud/aws/onboarding/src/handler.py"


class ClientError(Exception):
    pass


class Serializer:
    def serialize(self, value):
        if isinstance(value, bool):
            return {"BOOL": value}
        if isinstance(value, (int, float)):
            return {"N": str(value)}
        return {"S": str(value)}


class Key:
    def __init__(self, name):
        self.name = name

    def eq(self, value):
        return (self.name, value)


class Table:
    def __init__(self, name, fixture):
        self.name = name
        self.fixture = fixture

    def query(self, **_kwargs):
        return {"Items": self.fixture.get("state", [])}

    def scan(self, **_kwargs):
        if self.name == "firmware-grants" and "grant_scan" in self.fixture:
            return self.fixture["grant_scan"]
        return self.fixture.get("access_scan", {"Items": []})

    def get_item(self, **kwargs):
        values = kwargs["Key"]
        key = (values.get("userSub"), values.get("target"))
        items = self.fixture.get(self.name, {})
        item = items.get(key, items.get(values.get("userSub", next(iter(values.values())))))
        return {"Item": item} if item else {}


class Resource:
    def __init__(self, fixture):
        self.fixture = fixture

    def Table(self, name):
        return Table(name, self.fixture)


class Client:
    def __init__(self):
        self.transactions = []

    def transact_write_items(self, **kwargs):
        self.transactions.append(kwargs["TransactItems"])


class CognitoClient:
    def __init__(self, users=None):
        self.users = users or {}

    def admin_get_user(self, **kwargs):
        user = self.users.get(kwargs["Username"])
        if not user:
            raise ClientError()
        return {
            "Enabled": True,
            "UserAttributes": [{"Name": "sub", "Value": user}],
        }

    def list_users(self, **_kwargs):
        return {"Users": [
            {"Attributes": [
                {"Name": "sub", "Value": user_sub},
                {"Name": "email", "Value": email},
            ]}
            for email, user_sub in self.users.items()
        ]}


class S3Client:
    def generate_presigned_url(self, operation, **kwargs):
        assert operation == "get_object"
        assert kwargs["ExpiresIn"] <= 300
        return "https://private.example/short-lived"


def load_handler():
    boto3 = types.ModuleType("boto3")
    boto3.resource = lambda _name: Resource({})
    boto3.client = lambda _name, **_kwargs: Client()
    dynamodb = types.ModuleType("boto3.dynamodb")
    types_module = types.ModuleType("boto3.dynamodb.types")
    types_module.TypeSerializer = Serializer
    conditions = types.ModuleType("boto3.dynamodb.conditions")
    conditions.Key = Key
    botocore = types.ModuleType("botocore")
    exceptions = types.ModuleType("botocore.exceptions")
    exceptions.ClientError = ClientError
    modules = {
        "boto3": boto3, "boto3.dynamodb": dynamodb,
        "boto3.dynamodb.types": types_module,
        "boto3.dynamodb.conditions": conditions,
        "botocore": botocore, "botocore.exceptions": exceptions,
    }
    previous = {name: sys.modules.get(name) for name in modules}
    sys.modules.update(modules)
    try:
        spec = importlib.util.spec_from_file_location("onboarding_handler", HANDLER)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
    finally:
        for name, value in previous.items():
            if value is None:
                sys.modules.pop(name, None)
            else:
                sys.modules[name] = value
    module.CLAIMS_TABLE = "claims"
    module.OWNERSHIP_TABLE = "owners"
    module.ACCESS_TABLE = "access"
    module.AUDIT_TABLE = "audit"
    module.STATE_TABLE = "state-table"
    module.FIRMWARE_GRANTS_TABLE = "firmware-grants"
    module.FIRMWARE_BUCKET = "private-firmware"
    module.FIRMWARE_ARTIFACT_KEY = "releases/n16.bin"
    module.FIRMWARE_TARGET = "nanoesp32c6-n16"
    module.FIRMWARE_FLASH_SIZE_BYTES = 16 * 1024 * 1024
    module.FIRMWARE_VERSION = "C6-001-REV14-AWS"
    module.FIRMWARE_SHA256 = "a" * 64
    module.FIRMWARE_SIZE = 123456
    module.FIRMWARE_SECONDARY_ARTIFACT_KEY = ""
    module.FIRMWARE_SECONDARY_TARGET = ""
    module.FIRMWARE_SECONDARY_FLASH_SIZE_BYTES = 0
    module.FIRMWARE_SECONDARY_VERSION = ""
    module.FIRMWARE_SECONDARY_SHA256 = ""
    module.FIRMWARE_SECONDARY_SIZE = 0
    module.FIRMWARE_TERTIARY_ARTIFACT_KEY = ""
    module.FIRMWARE_TERTIARY_TARGET = ""
    module.FIRMWARE_TERTIARY_FLASH_SIZE_BYTES = 0
    module.FIRMWARE_TERTIARY_VERSION = ""
    module.FIRMWARE_TERTIARY_SHA256 = ""
    module.FIRMWARE_TERTIARY_SIZE = 0
    module.FIRMWARE_QUATERNARY_ARTIFACT_KEY = ""
    module.FIRMWARE_QUATERNARY_TARGET = ""
    module.FIRMWARE_QUATERNARY_FLASH_SIZE_BYTES = 0
    module.FIRMWARE_QUATERNARY_VERSION = ""
    module.FIRMWARE_QUATERNARY_SHA256 = ""
    module.FIRMWARE_QUATERNARY_SIZE = 0
    module.FIRMWARE_QUINARY_ARTIFACT_KEY = ""
    module.FIRMWARE_QUINARY_TARGET = ""
    module.FIRMWARE_QUINARY_FLASH_SIZE_BYTES = 0
    module.FIRMWARE_QUINARY_VERSION = ""
    module.FIRMWARE_QUINARY_SHA256 = ""
    module.FIRMWARE_QUINARY_SIZE = 0
    module.FIRMWARE_URL_TTL_SECONDS = 300
    module.COGNITO_USER_POOL_ID = "pool"
    module.cognito_client = CognitoClient({"pilot@example.com": "pilot-sub"})
    module.s3_client = S3Client()
    return module


def event(route, body, *, subject="user-a", groups=None):
    claims = {"sub": subject}
    if groups is not None:
        claims["cognito:groups"] = groups
    return {
        "routeKey": route,
        "body": json.dumps(body),
        "requestContext": {"authorizer": {"jwt": {"claims": claims}}},
    }


class ClaimHandlerTests(unittest.TestCase):
    def setUp(self):
        self.module = load_handler()
        self.client = Client()
        self.module.ddb_client = self.client

    def test_issue_requires_admin_group(self):
        self.module.dynamodb = Resource({"state": [{"vehicleId": "alpha"}]})
        result = self.module.handler(
            event("POST /api/onboarding/claims", {"vehicleId": "alpha"}), None
        )
        self.assertEqual(403, result["statusCode"])
        self.assertFalse(self.client.transactions)

    def test_issue_returns_plaintext_once_but_stores_only_hash(self):
        self.module.dynamodb = Resource({"state": [{"vehicleId": "alpha"}]})
        result = self.module.handler(event(
            "POST /api/onboarding/claims", {"vehicleId": "alpha"},
            subject="admin-a", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(201, result["statusCode"])
        response = json.loads(result["body"])
        self.assertIn(".", response["claim"])
        stored = self.client.transactions[0][0]["Put"]["Item"]
        self.assertIn("proofHash", stored)
        self.assertNotIn("proof", stored)

    def test_issue_fails_closed_for_existing_b1_assignment(self):
        self.module.dynamodb = Resource({
            "state": [{"vehicleId": "alpha"}],
            "access_scan": {"Items": [{"userSub": "existing-owner"}]},
        })
        result = self.module.handler(event(
            "POST /api/onboarding/claims", {"vehicleId": "alpha"},
            subject="admin-a", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(409, result["statusCode"])
        self.assertFalse(self.client.transactions)

    def test_issue_fails_closed_for_incomplete_legacy_scan(self):
        self.module.dynamodb = Resource({
            "state": [{"vehicleId": "alpha"}],
            "access_scan": {"Items": [], "LastEvaluatedKey": {"userSub": "cursor"}},
        })
        result = self.module.handler(event(
            "POST /api/onboarding/claims", {"vehicleId": "alpha"},
            subject="admin-a", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(409, result["statusCode"])
        self.assertFalse(self.client.transactions)

    def test_valid_claim_uses_one_four_item_transaction(self):
        now = 2_000_000_000
        claim_id = "A" * 24
        proof = "B" * 32
        salt = "C" * 24
        record = {
            "claimId": claim_id, "vehicleId": "alpha", "proofSalt": salt,
            "proofHash": self.module._hash(claim_id, salt, proof),
            "status": "ISSUED", "expiresAt": now + 100,
            "failedAttempts": 0, "maxAttempts": 5,
        }
        self.module.time.time = lambda: now
        self.module.dynamodb = Resource({"claims": {claim_id: record}})
        result = self.module.handler(event(
            "POST /api/onboarding/claim", {"claim": f"{claim_id}.{proof}"}
        ), None)
        self.assertEqual(200, result["statusCode"])
        self.assertEqual(4, len(self.client.transactions[0]))
        self.assertIn("Update", self.client.transactions[0][0])
        self.assertEqual("owners", self.client.transactions[0][1]["Put"]["TableName"])
        self.assertEqual("access", self.client.transactions[0][2]["Put"]["TableName"])

    def test_demo_owner_cannot_consume_claim(self):
        self.module.CLAIM_READ_ONLY_VEHICLE_IDS = {"demo-pioneer"}
        self.module.dynamodb = Resource({
            "access": {
                "user-a": {"vehicleId": "demo-pioneer", "status": "ACTIVE"},
            }
        })
        result = self.module.handler(event(
            "POST /api/onboarding/claim", {"claim": f"{'A' * 24}.{'B' * 32}"}
        ), None)
        self.assertEqual(403, result["statusCode"])
        self.assertEqual("onboarding_read_only", json.loads(result["body"])["error"])
        self.assertFalse(self.client.transactions)

    def test_inactive_demo_assignment_does_not_lock_claims(self):
        self.module.CLAIM_READ_ONLY_VEHICLE_IDS = {"demo-pioneer"}
        self.module.dynamodb = Resource({
            "access": {
                "user-a": {"vehicleId": "demo-pioneer", "status": "REVOKED"},
            }
        })
        result = self.module.handler(event(
            "POST /api/onboarding/claim", {"claim": "invalid"}
        ), None)
        self.assertEqual(409, result["statusCode"])

    def test_bad_proof_is_generic_and_audited_with_attempt(self):
        now = 2_000_000_000
        claim_id = "A" * 24
        record = {
            "claimId": claim_id, "vehicleId": "alpha", "proofSalt": "C" * 24,
            "proofHash": "sha256:" + "D" * 43, "status": "ISSUED",
            "expiresAt": now + 100, "failedAttempts": 0, "maxAttempts": 5,
        }
        self.module.time.time = lambda: now
        self.module.dynamodb = Resource({"claims": {claim_id: record}})
        result = self.module.handler(event(
            "POST /api/onboarding/claim", {"claim": f"{claim_id}.{'B' * 32}"}
        ), None)
        self.assertEqual(409, result["statusCode"])
        self.assertEqual(
            {"error": "claim_invalid_or_unavailable"}, json.loads(result["body"])
        )
        self.assertEqual(2, len(self.client.transactions[0]))

    def test_firmware_grant_requires_admin_and_is_exact_and_expiring(self):
        denied = self.module.handler(event(
            "POST /api/firmware/grants",
            {"username": "pilot@example.com", "expiresInHours": 48},
        ), None)
        self.assertEqual(403, denied["statusCode"])
        granted = self.module.handler(event(
            "POST /api/firmware/grants",
            {"username": "pilot@example.com", "target": "nanoesp32c6-n16", "expiresInHours": 48},
            subject="admin-sub", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(200, granted["statusCode"])
        stored = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "pilot-sub"}, stored["userSub"])
        self.assertEqual({"S": "nanoesp32c6-n16"}, stored["target"])
        self.assertEqual({"S": "a" * 64}, stored["sha256"])

        default_grant = self.module.handler(event(
            "POST /api/firmware/grants",
            {"username": "pilot@example.com", "target": "nanoesp32c6-n16"},
            subject="admin-sub", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(200, default_grant["statusCode"])
        stored_default = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual(
            240 * 3600,
            int(stored_default["expiresAt"]["N"]) - int(stored_default["grantedAt"]["N"]),
        )

        too_long = self.module.handler(event(
            "POST /api/firmware/grants",
            {"username": "pilot@example.com", "expiresInHours": 241},
            subject="admin-sub", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(400, too_long["statusCode"])

    def test_active_grant_list_is_admin_only_and_filters_expired_or_stale_records(self):
        now = 2_000_000_000
        self.module.time.time = lambda: now
        self.module.dynamodb = Resource({"grant_scan": {"Items": [
            {"userSub": "pilot-sub", "target": "nanoesp32c6-n16", "status": "ACTIVE",
             "version": self.module.FIRMWARE_VERSION, "sha256": self.module.FIRMWARE_SHA256,
             "grantedAt": now - 10, "expiresAt": now + 100},
            {"userSub": "expired", "target": "local-admin-password", "status": "ACTIVE",
             "action": "local-admin-password", "grantedAt": now - 200, "expiresAt": now - 1},
            {"userSub": "old-release", "target": "nanoesp32c6-n16", "status": "ACTIVE",
             "version": "C6-001-OLD", "sha256": "b" * 64,
             "grantedAt": now - 10, "expiresAt": now + 100},
            {"userSub": "pilot-sub", "target": "local-admin-password", "status": "ACTIVE",
             "action": "local-admin-password", "grantedAt": now - 5, "expiresAt": now + 200},
        ]}})
        denied = self.module.handler(event("GET /api/admin/grants", {}), None)
        self.assertEqual(403, denied["statusCode"])
        result = self.module.handler(event(
            "GET /api/admin/grants", {}, subject="admin-sub", groups=["mot-beta-admins"]
        ), None)
        self.assertEqual(200, result["statusCode"])
        body = json.loads(result["body"])
        self.assertEqual("pilot@example.com", body["firmware"][0]["email"])
        self.assertEqual("nanoesp32c6-n16", body["firmware"][0]["target"])
        self.assertEqual(1, len(body["firmware"]))
        self.assertEqual(1, len(body["passwordRecovery"]))
        self.assertEqual(now, body["generatedAt"])
        self.assertNotIn("userSub", result["body"])

    def test_active_grant_list_fails_closed_when_scan_is_truncated(self):
        self.module.dynamodb = Resource({"grant_scan": {
            "Items": [], "LastEvaluatedKey": {"userSub": "cursor", "target": "cursor"},
        }})
        result = self.module.handler(event(
            "GET /api/admin/grants", {}, subject="admin-sub", groups=["mot-beta-admins"]
        ), None)
        self.assertEqual(503, result["statusCode"])

    def test_firmware_access_is_hidden_without_active_exact_grant(self):
        self.module.dynamodb = Resource({})
        result = self.module.handler(event("GET /api/firmware/access", {}), None)
        self.assertEqual({"authorized": False}, json.loads(result["body"]))
        self.module.dynamodb = Resource({
            "firmware-grants": {"user-a": {
                "status": "ACTIVE", "expiresAt": int(self.module.time.time()) + 100,
                "version": self.module.FIRMWARE_VERSION,
                "sha256": self.module.FIRMWARE_SHA256,
            }}
        })
        result = self.module.handler(event("GET /api/firmware/access", {}), None)
        self.assertTrue(json.loads(result["body"])["authorized"])

    def test_parallel_users_receive_only_their_exact_target_release(self):
        self.module.FIRMWARE_SECONDARY_ARTIFACT_KEY = "releases/xiao.bin"
        self.module.FIRMWARE_SECONDARY_TARGET = "xiao-esp32c6"
        self.module.FIRMWARE_SECONDARY_FLASH_SIZE_BYTES = 4 * 1024 * 1024
        self.module.FIRMWARE_SECONDARY_VERSION = "C6-001-REV14-AWS"
        self.module.FIRMWARE_SECONDARY_SHA256 = "b" * 64
        self.module.FIRMWARE_SECONDARY_SIZE = 120000
        expires = int(self.module.time.time()) + 100
        self.module.dynamodb = Resource({"firmware-grants": {
            ("n16-user", "nanoesp32c6-n16"): {
                "status": "ACTIVE", "expiresAt": expires,
                "version": self.module.FIRMWARE_VERSION,
                "sha256": self.module.FIRMWARE_SHA256,
            },
            ("xiao-user", "xiao-esp32c6"): {
                "status": "ACTIVE", "expiresAt": expires,
                "version": self.module.FIRMWARE_SECONDARY_VERSION,
                "sha256": self.module.FIRMWARE_SECONDARY_SHA256,
            },
        }})
        n16 = self.module.handler(event(
            "GET /api/firmware/access", {}, subject="n16-user"
        ), None)
        xiao = self.module.handler(event(
            "GET /api/firmware/access", {}, subject="xiao-user"
        ), None)
        self.assertEqual("nanoesp32c6-n16", json.loads(n16["body"])["release"]["target"])
        self.assertEqual("xiao-esp32c6", json.loads(xiao["body"])["release"]["target"])
        self.assertNotIn("artifactKey", json.loads(xiao["body"])["release"])

    def test_display_factory_release_is_independent_and_can_be_selected_explicitly(self):
        self.module.FIRMWARE_TERTIARY_ARTIFACT_KEY = "releases/display/factory.bin"
        self.module.FIRMWARE_TERTIARY_TARGET = "waveshare-esp32-c6-lcd-128-b"
        self.module.FIRMWARE_TERTIARY_FLASH_SIZE_BYTES = 16 * 1024 * 1024
        self.module.FIRMWARE_TERTIARY_VERSION = "MOT-DISPLAY-0.2"
        self.module.FIRMWARE_TERTIARY_SHA256 = "c" * 64
        self.module.FIRMWARE_TERTIARY_SIZE = 900000
        expires = int(self.module.time.time()) + 100
        self.module.dynamodb = Resource({"firmware-grants": {
            ("user-a", "nanoesp32c6-n16"): {
                "status": "ACTIVE", "expiresAt": expires,
                "version": self.module.FIRMWARE_VERSION,
                "sha256": self.module.FIRMWARE_SHA256,
            },
            ("user-a", "waveshare-esp32-c6-lcd-128-b"): {
                "status": "ACTIVE", "expiresAt": expires,
                "version": self.module.FIRMWARE_TERTIARY_VERSION,
                "sha256": self.module.FIRMWARE_TERTIARY_SHA256,
            },
        }})
        request = event("GET /api/firmware/access", {})
        request["queryStringParameters"] = {"target": "waveshare-esp32-c6-lcd-128-b"}
        result = self.module.handler(request, None)
        release = json.loads(result["body"])["release"]
        self.assertEqual("factory-install", release["installMode"])
        self.assertEqual(0, release["offset"])
        self.assertIn("Waveshare", release["boardModel"])

        download = self.module.handler(event(
            "POST /api/firmware/download",
            {"target": "waveshare-esp32-c6-lcd-128-b"},
        ), None)
        self.assertEqual(200, download["statusCode"])
        self.assertEqual(
            "waveshare-esp32-c6-lcd-128-b",
            json.loads(download["body"])["release"]["target"],
        )

    def test_display_update_release_is_separate_and_marker_gated(self):
        self.module.FIRMWARE_QUATERNARY_ARTIFACT_KEY = "releases/display-update/pre3.bin"
        self.module.FIRMWARE_QUATERNARY_TARGET = "waveshare-esp32-c6-lcd-128-b-update"
        self.module.FIRMWARE_QUATERNARY_FLASH_SIZE_BYTES = 16 * 1024 * 1024
        self.module.FIRMWARE_QUATERNARY_VERSION = "MOT-DISPLAY-0.2-PRE3"
        self.module.FIRMWARE_QUATERNARY_SHA256 = "d" * 64
        self.module.FIRMWARE_QUATERNARY_SIZE = 500000
        expires = int(self.module.time.time()) + 100
        target = self.module.FIRMWARE_QUATERNARY_TARGET
        self.module.dynamodb = Resource({"firmware-grants": {
            ("user-a", target): {
                "status": "ACTIVE", "expiresAt": expires,
                "version": self.module.FIRMWARE_QUATERNARY_VERSION,
                "sha256": self.module.FIRMWARE_QUATERNARY_SHA256,
            },
        }})
        request = event("GET /api/firmware/access", {})
        request["queryStringParameters"] = {"target": target}
        release = json.loads(self.module.handler(request, None)["body"])["release"]
        self.assertEqual("application-update", release["installMode"])
        self.assertEqual(0x10000, release["offset"])
        self.assertEqual(0x8C00, release["requiredLayoutMarker"]["offset"])
        self.assertEqual(
            self.module.DISPLAY_PARTITION_TABLE_SHA256,
            release["requiredLayoutMarker"]["partitionTableSha256"],
        )

    def test_touch_185_factory_release_is_exact_s3_target(self):
        self.module.FIRMWARE_QUINARY_ARTIFACT_KEY = "releases/display-185/pre18.bin"
        self.module.FIRMWARE_QUINARY_TARGET = "waveshare-esp32-s3-touch-lcd-185c-v2"
        self.module.FIRMWARE_QUINARY_FLASH_SIZE_BYTES = 16 * 1024 * 1024
        self.module.FIRMWARE_QUINARY_VERSION = "MOT-DISPLAY-1.85-0.4.1-PRE18"
        self.module.FIRMWARE_QUINARY_SHA256 = "e" * 64
        self.module.FIRMWARE_QUINARY_SIZE = 1600000
        expires = int(self.module.time.time()) + 100
        target = self.module.FIRMWARE_QUINARY_TARGET
        self.module.dynamodb = Resource({"firmware-grants": {
            ("user-a", target): {
                "status": "ACTIVE", "expiresAt": expires,
                "version": self.module.FIRMWARE_QUINARY_VERSION,
                "sha256": self.module.FIRMWARE_QUINARY_SHA256,
            },
        }})
        request = event("GET /api/firmware/access", {})
        request["queryStringParameters"] = {"target": target}
        release = json.loads(self.module.handler(request, None)["body"])["release"]
        self.assertEqual("ESP32-S3", release["chipFamily"])
        self.assertEqual("factory-install", release["installMode"])
        self.assertEqual(0, release["offset"])
        self.assertIn("1.85C V2", release["boardModel"])

    def test_firmware_download_requires_grant_and_returns_only_short_lived_url(self):
        self.module.dynamodb = Resource({})
        denied = self.module.handler(event("POST /api/firmware/download", {}), None)
        self.assertEqual(403, denied["statusCode"])
        self.module.dynamodb = Resource({
            "firmware-grants": {"user-a": {
                "status": "ACTIVE", "expiresAt": int(self.module.time.time()) + 100,
                "version": self.module.FIRMWARE_VERSION,
                "sha256": self.module.FIRMWARE_SHA256,
            }}
        })
        result = self.module.handler(event("POST /api/firmware/download", {}), None)
        body = json.loads(result["body"])
        self.assertEqual(200, result["statusCode"])
        self.assertEqual("https://private.example/short-lived", body["url"])
        self.assertLessEqual(body["urlExpiresAt"] - int(self.module.time.time()), 300)
        self.assertEqual(1, len(self.client.transactions[-1]))

    def test_firmware_result_accepts_only_bounded_outcomes(self):
        bad = self.module.handler(event(
            "POST /api/firmware/result", {"operationId": "short", "result": "ERASED"}
        ), None)
        self.assertEqual(400, bad["statusCode"])
        good = self.module.handler(event(
            "POST /api/firmware/result",
            {"operationId": "A" * 24, "result": "SUCCEEDED", "target": "nanoesp32c6-n16"},
        ), None)
        self.assertEqual(200, good["statusCode"])
        audit = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "FIRMWARE_FLASH_SUCCEEDED"}, audit["eventType"])

    def test_password_recovery_grant_is_separate_admin_approved_action(self):
        denied = self.module.handler(event(
            "POST /api/password-recovery/grants",
            {"username": "pilot@example.com", "expiresInHours": 24},
        ), None)
        self.assertEqual(403, denied["statusCode"])
        granted = self.module.handler(event(
            "POST /api/password-recovery/grants",
            {"username": "pilot@example.com", "expiresInHours": 24},
            subject="admin-sub", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(200, granted["statusCode"])
        stored = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "pilot-sub"}, stored["userSub"])
        self.assertEqual({"S": "local-admin-password"}, stored["target"])
        self.assertEqual({"S": "local-admin-password"}, stored["action"])
        self.assertNotIn("sha256", stored)

    def test_password_recovery_start_requires_its_own_active_grant(self):
        self.module.dynamodb = Resource({"firmware-grants": {
            ("user-a", "nanoesp32c6-n16"): {
                "status": "ACTIVE", "expiresAt": int(self.module.time.time()) + 100,
                "version": self.module.FIRMWARE_VERSION,
                "sha256": self.module.FIRMWARE_SHA256,
            },
        }})
        firmware_only = self.module.handler(event("GET /api/password-recovery/access", {}), None)
        self.assertEqual({"authorized": False}, json.loads(firmware_only["body"]))
        denied = self.module.handler(event("POST /api/password-recovery/start", {}), None)
        self.assertEqual(403, denied["statusCode"])

        self.module.dynamodb = Resource({"firmware-grants": {
            ("user-a", "local-admin-password"): {
                "status": "ACTIVE", "action": "local-admin-password",
                "expiresAt": int(self.module.time.time()) + 100,
            },
        }})
        access = self.module.handler(event("GET /api/password-recovery/access", {}), None)
        self.assertTrue(json.loads(access["body"])["authorized"])
        started = self.module.handler(event("POST /api/password-recovery/start", {}), None)
        self.assertEqual(200, started["statusCode"])
        self.assertRegex(json.loads(started["body"])["operationId"], r"^[A-Za-z0-9_-]{22,64}$")
        audit = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "PASSWORD_RECOVERY_AUTHORIZED"}, audit["eventType"])

    def test_password_recovery_result_never_contains_the_password(self):
        result = self.module.handler(event(
            "POST /api/password-recovery/result",
            {"operationId": "A" * 24, "result": "SUCCEEDED", "password": "must-not-be-stored"},
        ), None)
        self.assertEqual(200, result["statusCode"])
        audit = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "PASSWORD_RECOVERY_SUCCEEDED"}, audit["eventType"])
        self.assertNotIn("password", audit)

    def test_usb_diagnostics_requires_its_own_grant_and_never_audits_output(self):
        granted = self.module.handler(event(
            "POST /api/usb-diagnostics/grants",
            {"username": "pilot@example.com", "expiresInHours": 24},
            subject="admin-sub", groups=["mot-beta-admins"],
        ), None)
        self.assertEqual(200, granted["statusCode"])
        stored = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "usb-diagnostics"}, stored["target"])
        self.assertEqual({"S": "usb-diagnostics"}, stored["action"])
        self.assertNotIn("sha256", stored)

        self.module.dynamodb = Resource({"firmware-grants": {
            ("user-a", "usb-diagnostics"): {
                "status": "ACTIVE", "action": "usb-diagnostics",
                "expiresAt": int(self.module.time.time()) + 100,
            },
        }})
        access = self.module.handler(event("GET /api/usb-diagnostics/access", {}), None)
        self.assertTrue(json.loads(access["body"])["authorized"])
        started = self.module.handler(event("POST /api/usb-diagnostics/start", {}), None)
        operation_id = json.loads(started["body"])["operationId"]
        result = self.module.handler(event(
            "POST /api/usb-diagnostics/result",
            {"operationId": operation_id, "result": "SUCCEEDED", "output": "SECRET"},
        ), None)
        self.assertEqual(200, result["statusCode"])
        audit = self.client.transactions[-1][0]["Put"]["Item"]
        self.assertEqual({"S": "USB_DIAGNOSTICS_SUCCEEDED"}, audit["eventType"])
        self.assertNotIn("output", audit)


if __name__ == "__main__":
    unittest.main()
