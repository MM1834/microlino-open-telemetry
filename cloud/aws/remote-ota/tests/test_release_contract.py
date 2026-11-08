import copy
import base64
import pathlib
import sys
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1] / "function"
sys.path.insert(0, str(ROOT))

from release_contract import canonical_release_bytes, validate_job_document


def valid_document():
    return {
        "schemaVersion": 2,
        "operation": "probe",
        "release": {
            "target": "mot-c6-n16",
            "board": "nanoESP32-C6-N16",
            "chip": "ESP32-C6",
            "flashSize": 16777216,
            "partitionSchema": "mot-c6-n16-ab-5m-v1",
            "predecessor": "C6-001-REMOTE-OTA-001-PRE32-COMPATIBILITY-B025",
            "version": "C6-001-REMOTE-OTA-001-PRE3-B025",
        },
        "artifact": {
            "url": "https://example.invalid/release.bin?temporary=1",
            "size": 123456,
            "sha256": "a" * 64,
            "signingKeyId": "mot-release-test-1",
            "signature": base64.b64encode(b"0" * 70).decode("ascii"),
        },
    }


class ReleaseContractTests(unittest.TestCase):
    def test_accepts_exact_probe_contract(self):
        self.assertEqual(validate_job_document(valid_document())["operation"], "probe")

    def test_accepts_download_probe_contract(self):
        document = valid_document()
        document["operation"] = "download-probe"
        self.assertEqual(
            validate_job_document(document)["operation"], "download-probe")

    def test_accepts_adapter_stage_probe_contract(self):
        document = valid_document()
        document["operation"] = "adapter-stage-probe"
        self.assertEqual(
            validate_job_document(document)["operation"], "adapter-stage-probe")

    def test_accepts_exact_185c_display_release_contract(self):
        document = valid_document()
        document["operation"] = "display-update"
        document["release"].update({
            "target": "waveshare-esp32-s3-touch-lcd-185c-v2",
            "board": "waveshare-esp32-s3-touch-lcd-185c",
            "chip": "ESP32-S3",
            "flashSize": 16777216,
            "partitionSchema": "esp32-s3-default-16mb-v1",
            "predecessor": "MOT-DISPLAY-1.85-0.4.1-PRE42",
            "version": "MOT-DISPLAY-1.85-0.4.1",
        })
        self.assertEqual(
            validate_job_document(document)["operation"], "display-update")

    def test_accepts_exact_s3_long_display_release_contract(self):
        document = valid_document()
        document["operation"] = "display-update"
        document["release"].update({
            "target": "lilygo-t-display-s3-long",
            "board": "lilygo-t-display-s3-long",
            "chip": "ESP32-S3",
            "flashSize": 16777216,
            "partitionSchema": "lilygo-s3-long-default-16mb-v1",
            "predecessor": "MOT-DISPLAY-S3-LONG-REMOTE-OTA-PRE1-WIFI",
            "version": "MOT-DISPLAY-S3-LONG-REMOTE-OTA-PRE2-WIFI",
        })
        self.assertEqual(
            validate_job_document(document)["operation"], "display-update")

    def test_display_release_cannot_use_adapter_hardware_contract(self):
        document = valid_document()
        document["operation"] = "display-update"
        with self.assertRaisesRegex(ValueError, "target_mismatch"):
            validate_job_document(document)

    def test_canonical_release_excludes_url_and_signature(self):
        document = valid_document()
        canonical = canonical_release_bytes(document)
        self.assertIn(b"operation=probe\n", canonical)
        self.assertIn(b"sha256=" + (b"a" * 64) + b"\n", canonical)
        self.assertNotIn(b"https://", canonical)
        self.assertNotIn(b"signature", canonical)

    def test_rejects_mismatched_or_unsafe_release(self):
        cases = [
            (("release", "target"), "mot-lite-wican-c3-4mb", "target_mismatch"),
            (("release", "board"), "Seeed-XIAO-ESP32-C6", "board_mismatch"),
            (("release", "chip"), "ESP32-S3", "chip_mismatch"),
            (("release", "flashSize"), 8388608, "flash_size_mismatch"),
            (("release", "partitionSchema"), "other", "partition_schema_mismatch"),
            (("release", "predecessor"), "", "invalid_predecessor"),
            (("artifact", "size"), 0, "invalid_size"),
            (("artifact", "sha256"), "A" * 64, "invalid_sha256"),
            (("artifact", "url"), "http://example.invalid/a.bin", "invalid_artifact_url"),
        ]
        for path, value, reason in cases:
            with self.subTest(reason=reason):
                document = copy.deepcopy(valid_document())
                document[path[0]][path[1]] = value
                with self.assertRaisesRegex(ValueError, reason):
                    validate_job_document(document)

    def test_portal_boundary_requires_owner_exact_target_and_confirmation(self):
        source = (ROOT / "portal_handler.py").read_text(encoding="utf-8")
        self.assertIn('item.get("status") == "ACTIVE"', source)
        self.assertIn('item.get("role") == "OWNER"', source)
        self.assertIn('body.get("confirmed") is not True', source)
        self.assertIn('"explicit_confirmation_required"', source)
        self.assertIn('os.environ.get("ALLOWLISTED_TARGETS", "")', source)
        self.assertIn('_allowed_targets().get(vehicle_id) != thing_name', source)
        self.assertIn('"remote_ota_target_not_found"', source)
        self.assertLess(source.index("_authorize(event"),
                        source.index("lambda_client.invoke("))

    def test_portal_uses_admin_prepared_release_and_idempotent_request(self):
        portal = (ROOT / "portal_handler.py").read_text(encoding="utf-8")
        creator = (ROOT / "handler.py").read_text(encoding="utf-8")
        self.assertIn('release.get("status") != "READY"', portal)
        self.assertIn(
            'int(release.get("expiresAt", 0)) <= int(time.time())', portal)
        self.assertIn('os.environ.get("JOB_CREATION_ENABLED", "false")', portal)
        self.assertIn('release["jobDocument"]', portal)
        self.assertNotIn('body.get("jobDocument")', portal)
        self.assertIn("REQUEST_ID_RE", creator)
        self.assertIn("hashlib.sha256", creator)
        self.assertIn('"idempotency_conflict"', creator)

    def test_job_creation_reconciles_device_receive_policy_first(self):
        creator = (ROOT / "handler.py").read_text(encoding="utf-8")
        template = (ROOT.parent / "template.yaml").read_text(encoding="utf-8")
        self.assertIn("_ensure_device_receive_policy(vehicle_id, thing_name)", creator)
        self.assertLess(
            creator.index("_ensure_device_receive_policy(vehicle_id, thing_name)"),
            creator.index("iot.create_job("))
        for suffix in (
                "history/backfill/ack/v1", "journey/backfill/ack/v1",
                "charge/backfill/ack/v1", "range/profile/v1"):
            self.assertIn(f'"{suffix}"', creator)
        self.assertIn("iot:CreatePolicyVersion", template)
        self.assertIn("iot:DeletePolicyVersion", template)

    def test_audit_sync_copies_terminal_iot_execution_details(self):
        source = (ROOT / "audit_sync.py").read_text(encoding="utf-8")
        self.assertIn("describe_job_execution", source)
        self.assertIn('get("detailsMap", {})', source)
        self.assertIn('"SUCCEEDED", "FAILED"', source)
        self.assertIn("completedAt=:now", source)
        self.assertIn('response.get("LastEvaluatedKey")', source)
        self.assertIn('request["ExclusiveStartKey"]', source)
        self.assertNotIn("Limit=25", source)

    def test_template_keeps_portal_and_sync_in_isolated_stack(self):
        template = (ROOT.parent / "template.yaml").read_text(encoding="utf-8")
        self.assertIn("RemoteOtaPortalAuthorizer", template)
        self.assertIn("AuthorizerType: JWT", template)
        self.assertIn("UserVehicleAccessTableName", template)
        self.assertIn('RouteKey: "POST /api/remote-ota/jobs"', template)
        self.assertIn('RouteKey: "GET /api/remote-ota/releases"', template)
        self.assertIn('RouteKey: "GET /api/remote-ota/jobs"', template)
        self.assertIn('RouteKey: "GET /api/remote-ota/jobs/{jobId}"', template)
        self.assertIn("RemoteOtaAuditSyncFunction", template)
        self.assertIn("AttributeName: expiresAt", template)
        self.assertIn("ScheduleExpression: rate(1 minute)", template)
        self.assertIn("Action: iot:DescribeJobExecution", template)
        self.assertIn("SecondaryTargetIsConfigured", template)
        self.assertIn("TertiaryTargetIsConfigured", template)
        self.assertIn("RemoteOtaSecondaryDevicePolicyAttachment", template)
        self.assertIn("RemoteOtaTertiaryDevicePolicyAttachment", template)
        self.assertIn("QuaternaryTargetIsConfigured", template)
        self.assertIn("QuinaryTargetIsConfigured", template)
        self.assertIn("SenaryTargetIsConfigured", template)
        self.assertIn("SeptenaryTargetIsConfigured", template)
        self.assertIn("OctonaryTargetIsConfigured", template)
        self.assertNotIn("RemoteOtaQuaternaryDevicePolicyAttachment", template)
        self.assertNotIn("RemoteOtaQuinaryDevicePolicyAttachment", template)
        self.assertNotIn("RemoteOtaSenaryDevicePolicyAttachment", template)
        self.assertIn("ALLOWLISTED_TARGETS", template)


if __name__ == "__main__":
    unittest.main()
