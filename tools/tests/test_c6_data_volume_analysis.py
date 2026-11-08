import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
PLATFORMIO = (ROOT / "firmware/esp32-c6/platformio.ini").read_text()
VERSION = (ROOT / "firmware/common/system/version.h").read_text()
ANALYSIS = (ROOT / "firmware/esp32-c6/src/c6_data_volume.cpp").read_text()
WEB = (ROOT / "firmware/esp32-c6/src/c6_web.cpp").read_text()
ABRP = (ROOT / "firmware/common/abrp/abrp_client.cpp").read_text()


class C6DataVolumeAnalysisContract(unittest.TestCase):
    def test_analysis_target_is_explicitly_isolated_from_production(self):
        self.assertIn("[env:nanoesp32c6-n16-data-volume-analysis-rev44]", PLATFORMIO)
        self.assertIn("-D MOT_DATA_VOLUME_ANALYSIS_BUILD=1", PLATFORMIO)
        self.assertIn('C6-001-REV46-DATA-VOLUME-ANALYSIS', VERSION)

    def test_snapshot_is_versioned_timestamped_and_rate_limited(self):
        self.assertIn('constexpr uint32_t CHECKPOINT_MS = 10UL * 60UL * 1000UL;', ANALYSIS)
        self.assertIn('uint64_t startedAt = 0;', ANALYSIS)
        self.assertIn('uint64_t lastCheckpointAt = 0;', ANALYSIS)
        self.assertIn('preferences.putBytes(KEY, &snapshot, sizeof(snapshot))', ANALYSIS)
        self.assertIn('stored.magic == MAGIC && stored.schema == SCHEMA', ANALYSIS)

    def test_all_three_outbound_services_are_separately_reported(self):
        for field in ('\\"aws\\"', '\\"localMqtt\\"', '\\"abrp\\"'):
            self.assertIn(field, ANALYSIS)
        self.assertIn('currentStatus.requestBytes += measuredUrl.length();', ABRP)
        self.assertIn('currentStatus.responseBytes += responseBytes;', ABRP)

    def test_authenticated_read_and_explicit_reset_routes_exist(self):
        self.assertIn('server.on("/api/data-volume", HTTP_GET', WEB)
        self.assertIn('server.on("/api/data-volume/reset", HTTP_POST', WEB)
        self.assertIn('LocalWebSecurity::requireSameOrigin(server)', WEB)


if __name__ == "__main__":
    unittest.main()
