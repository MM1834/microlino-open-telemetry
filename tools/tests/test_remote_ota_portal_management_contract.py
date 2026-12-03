import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
STACK = ROOT / "cloud" / "aws" / "remote-ota"
DASHBOARD = ROOT / "build" / "dashboard" / "current"


class RemoteOtaPortalManagementContractTests(unittest.TestCase):
    def test_template_supports_ninth_exact_vehicle_target(self):
        template = (STACK / "template.yaml").read_text(encoding="utf-8")
        for token in (
            "NonaryVehicleId:",
            "NonaryThingName:",
            "NonaryTargetIsConfigured:",
            "${NonaryVehicleId}=${NonaryThingName}",
        ):
            self.assertIn(token, template)
        self.assertGreaterEqual(template.count("NonaryTargetIsConfigured"), 4)

    def test_catalog_and_history_routes_remain_cognito_protected(self):
        template = (STACK / "template.yaml").read_text(encoding="utf-8")
        for route in (
            'RouteKey: "GET /api/remote-ota/releases"',
            'RouteKey: "GET /api/remote-ota/jobs"',
        ):
            start = template.index(route)
            block = template[start:start + 260]
            self.assertIn("AuthorizationType: JWT", block)
            self.assertIn("AuthorizerId: !Ref RemoteOtaPortalAuthorizer", block)

    def test_catalog_exposes_summary_but_not_job_document_or_url(self):
        source = (STACK / "function" / "portal_handler.py").read_text(encoding="utf-8")
        start = source.index("def _release_summary")
        end = source.index("\n\ndef _releases", start)
        summary = source[start:end]
        for public in ("releaseId", "operation", "target", "predecessor", "version", "size", "sha256", "expiresAt"):
            self.assertIn(f'"{public}"', summary)
        self.assertNotIn('"url"', summary)
        self.assertNotIn('"signature"', summary)
        self.assertNotIn('"jobDocument"', summary.split("return {", 1)[1])

    def test_read_paths_authorize_exact_owner_target_before_scan(self):
        source = (STACK / "function" / "portal_handler.py").read_text(encoding="utf-8")
        for name, next_name in (("_releases", "_jobs"), ("_jobs", "_create")):
            block = source[source.index(f"def {name}"):source.index(f"\n\ndef {next_name}")]
            self.assertLess(block.index("_target(event)"), block.index(".scan("))
        self.assertIn('item.get("status") == "ACTIVE"', source)
        self.assertIn('item.get("role") == "OWNER"', source)

    def test_portal_is_default_disabled_and_requires_exact_mapping(self):
        for name in ("config.example.js", "config.beta.example.js"):
            source = (DASHBOARD / name).read_text(encoding="utf-8")
            block = source[source.index("remoteOta:"):source.index("vehicle:", source.index("remoteOta:"))]
            self.assertIn("enabled: false", block)
            self.assertIn("targets:", block)
        production = (DASHBOARD / "config.production.example.js").read_text(
            encoding="utf-8")
        production_block = production[
            production.index("remoteOta:"):
            production.index("vehicle:", production.index("remoteOta:"))]
        self.assertIn("enabled: true", production_block)
        self.assertIn('"ml-pilot-025": "mot-esp32c6-4085d9"', production_block)
        effective = (DASHBOARD / "config.js").read_text(encoding="utf-8")
        effective_block = effective[effective.index("remoteOta:"):effective.index("vehicle:", effective.index("remoteOta:"))]
        self.assertIn("enabled: true", effective_block)
        self.assertIn('"ml-pilot-025": "mot-esp32c6-4085d9"', effective_block)
        app = (DASHBOARD / "js" / "remote-ota.js").read_text(encoding="utf-8")
        self.assertIn("if (!otaCfg.enabled)", app)
        self.assertIn("otaCfg.targets?.[vehicleId]", app)

    def test_start_requires_server_gate_and_explicit_checkbox(self):
        source = (DASHBOARD / "js" / "remote-ota.js").read_text(encoding="utf-8")
        self.assertIn("result.jobCreationEnabled === true", source)
        self.assertIn("!$('ota-confirm').checked", source)
        self.assertIn("confirmed: true", source)
        self.assertIn("crypto.getRandomValues", source)
        self.assertIn("value.reason || value.failureReason || value.result", source)

    def test_page_contains_warning_release_identity_and_audit(self):
        html = (DASHBOARD / "remote-ota" / "index.html").read_text(encoding="utf-8")
        for text in (
            "Während des Updates nicht ausschalten.",
            "Telemetrie und Datenfunk zum Display werden vorübergehend pausiert.",
            "SHA-256", "Ausgangsversion", "Update-Verlauf",
        ):
            self.assertIn(text, html)
        self.assertIn(
            '../config.js?v=20261201-rev75-ml040',
            html,
        )

    def test_display_update_explains_adapter_stage_and_local_start(self):
        source = (DASHBOARD / "js" / "remote-ota.js").read_text(encoding="utf-8")
        self.assertIn("state.release.operation === 'display-update'", source)
        self.assertIn("Schritt 1: Download auf MOT Adapter starten", source)
        self.assertIn("Schritt 1 von 2: Firmware nur auf den MOT Adapter laden", source)
        self.assertIn("Das MOT Display wird dadurch noch nicht aktualisiert", source)
        self.assertIn("Touch oder Taste 10 Sekunden halten", source)
        self.assertIn("nur Schritt 1 ausführen", source)
        self.assertIn("Schritt 2 lokal am MOT Display starten", source)
        self.assertIn("Adapter-Update starten", source)

    def test_page_polls_and_preserves_selected_vehicle(self):
        source = (DASHBOARD / "js" / "remote-ota.js").read_text(encoding="utf-8")
        self.assertIn("mot.remoteOta.vehicleId", source)
        self.assertIn("localStorage.getItem(vehicleStorageKey)", source)
        self.assertIn("localStorage.setItem(vehicleStorageKey", source)
        self.assertIn("cfg.mqtt?.vehicleId", source)
        self.assertIn("window.setInterval", source)
        self.assertIn("load({ silent: true })", source)
        self.assertIn("10000", source)

    def test_display_job_exposes_two_step_in_progress_state(self):
        source = (DASHBOARD / "js" / "remote-ota.js").read_text(encoding="utf-8")
        self.assertIn("display_artifact_staged_verified", source)
        self.assertIn("Schritt 1 abgeschlossen · Schritt 2 am Display starten", source)
        self.assertIn(
            "Schritt 1 von 2 läuft · Firmware wird auf den MOT Adapter geladen",
            source,
        )


if __name__ == "__main__":
    unittest.main()
