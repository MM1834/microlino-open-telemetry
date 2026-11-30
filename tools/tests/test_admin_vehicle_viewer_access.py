from argparse import Namespace
import importlib.util
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
PATH = ROOT / "tools/aws/admin_vehicle_viewer_access.py"
SPEC = importlib.util.spec_from_file_location("admin_vehicle_viewer_access", PATH)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def ddb_item(subject, status, role):
    return {
        "userSub": {"S": subject}, "vehicleId": {"S": "pioneer"},
        "status": {"S": status}, "role": {"S": role},
    }


class FakeAws:
    def __init__(self, items=None):
        self.items = items or [ddb_item("owner", "ACTIVE", "OWNER")]
        self.calls = []

    def run(self, args):
        self.calls.append(args)
        if args[:2] == ["cloudformation", "describe-stacks"]:
            stack = args[args.index("--stack-name") + 1]
            outputs = ([
                {"OutputKey": "CognitoUserPoolId", "OutputValue": "pool"},
                {"OutputKey": "UserVehicleAccessTableName", "OutputValue": "access"},
                {"OutputKey": "VehicleStateTableName", "OutputValue": "state"},
            ] if stack == "foundation" else [
                {"OutputKey": "AuditTableName", "OutputValue": "audit"},
            ])
            return {"Stacks": [{"Outputs": outputs}]}
        if args[:2] == ["cognito-idp", "admin-get-user"]:
            return {"UserAttributes": [{"Name": "sub", "Value": "viewer"}]}
        if args[:2] == ["dynamodb", "scan"]:
            return {"Items": self.items}
        if args[:2] == ["dynamodb", "transact-write-items"]:
            return {}
        raise AssertionError(args)


def args(action="grant", apply=False):
    return Namespace(
        action=action, username="xruser", vehicle_id="pioneer", source="share-001",
        foundation_stack="foundation", onboarding_stack="onboarding",
        region="eu-north-1", audit_retention_days=90, apply=apply,
    )


class ViewerAccessTests(unittest.TestCase):
    def test_plan_is_read_only(self):
        aws = FakeAws()
        result = MODULE.plan_or_apply(args(), aws)
        self.assertEqual("grant-active-viewer", result["action"])
        self.assertFalse(any(call[:2] == ["dynamodb", "transact-write-items"] for call in aws.calls))

    def test_grant_is_atomic_with_audit(self):
        aws = FakeAws()
        result = MODULE.plan_or_apply(args(apply=True), aws)
        self.assertEqual("granted-active-viewer", result["action"])
        call = next(call for call in aws.calls if call[:2] == ["dynamodb", "transact-write-items"])
        payload = call[call.index("--transact-items") + 1]
        self.assertIn('"role": {"S": "VIEWER"}', payload)
        self.assertIn('"eventType": {"S": "VEHICLE_VIEWER_GRANTED"}', payload)

    def test_second_owner_is_rejected(self):
        aws = FakeAws([
            ddb_item("owner-a", "ACTIVE", "OWNER"),
            ddb_item("owner-b", "ACTIVE", "OWNER"),
        ])
        with self.assertRaisesRegex(MODULE.ViewerAccessError, "exactly one"):
            MODULE.plan_or_apply(args(), aws)

    def test_owner_cannot_be_demoted_to_viewer(self):
        aws = FakeAws([ddb_item("viewer", "ACTIVE", "OWNER")])
        with self.assertRaisesRegex(MODULE.ViewerAccessError, "owner cannot"):
            MODULE.plan_or_apply(args(), aws)

    def test_revoke_requires_active_viewer_and_is_audited(self):
        aws = FakeAws([
            ddb_item("owner", "ACTIVE", "OWNER"),
            ddb_item("viewer", "ACTIVE", "VIEWER"),
        ])
        result = MODULE.plan_or_apply(args("revoke", apply=True), aws)
        self.assertEqual("revoked-viewer", result["action"])
        call = next(call for call in aws.calls if call[:2] == ["dynamodb", "transact-write-items"])
        payload = call[call.index("--transact-items") + 1]
        self.assertIn('"eventType": {"S": "VEHICLE_VIEWER_REVOKED"}', payload)


if __name__ == "__main__":
    unittest.main()
