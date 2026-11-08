from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
PIO = (ROOT / "firmware/esp32-c6/platformio.ini").read_text()
VERSION = (ROOT / "firmware/common/system/version.h").read_text()
SOURCE = (ROOT / "firmware/esp32-c6/src/c6_bm2_diag.cpp").read_text()
CONFIG_SOURCE = (ROOT / "firmware/esp32-c6/src/c6_config.cpp").read_text()
WEB = (ROOT / "firmware/esp32-c6/src/c6_web.cpp").read_text()
AWS = (ROOT / "firmware/esp32-c6/src/c6_aws.cpp").read_text()
LOCAL_MQTT = (ROOT / "firmware/esp32-c6/src/c6_local_mqtt.cpp").read_text()
PROTOCOL = (ROOT / "firmware/common/display/mot_display_ble_protocol.h").read_text()


class C6Bm2DiagnosticContractTest(unittest.TestCase):
    def test_bm6_decoder_and_history_are_in_canonical_n16_production(self):
        canonical = PIO.split("[env:nanoesp32c6-n16]", 1)[1].split(
            "[env:nanoesp32c6-n16-display-ble]", 1
        )[0]
        self.assertIn("-D MOT_BOARD_NETWORK_BM2=1", canonical)
        self.assertNotIn("MOT_BM2_DIAGNOSTIC", canonical)
        self.assertIn("c6Bm6DiagConnect", SOURCE)
        self.assertIn("c6Bm6DiagRequestHistory", SOURCE)
        self.assertIn("kMaximumBm6HistorySamples = 1438", SOURCE)
        self.assertIn("kBm6HistoryCadenceMinutes = 30", SOURCE)
        self.assertIn(r'\"protocol\":\"', SOURCE)
        self.assertIn(r'\"cadenceMinutes\"', SOURCE)

    def test_bm2_is_a_separate_n16_diagnostic_build(self):
        self.assertIn("[env:nanoesp32c6-n16-bm2-diagnostic]", PIO)
        self.assertIn("-D MOT_BM2_DIAGNOSTIC=1", PIO)
        xiao = PIO.split("[env:xiao-esp32c6]", 1)[1]
        self.assertNotIn("MOT_BM2_DIAGNOSTIC", xiao)
        self.assertIn('MOT_VERSION "C6-001-REV38-BM2-BM6-AUTO-DIAG"', VERSION)

    def test_combined_ble_sensor_discovery_is_passive_and_b025_scoped(self):
        self.assertIn("[env:nanoesp32c6-n16-ble-sensor-discovery-b025]", PIO)
        discovery = PIO.split(
            "[env:nanoesp32c6-n16-ble-sensor-discovery-b025]", 1
        )[1].split("[env:nanoesp32c6-n16-maxus-diagnostic]", 1)[0]
        self.assertIn("-D MOT_BM2_DIAGNOSTIC=1", discovery)
        self.assertIn("-D MOT_BLE_SENSOR_DISCOVERY=1", discovery)
        self.assertIn("-D MOT_BOARD_NETWORK_BM2=1", discovery)
        self.assertIn("-D MOT_TPMS=1", discovery)
        self.assertIn("MOT_BATTERY_MONITOR_MIGRATION_ADDRESS", discovery)
        self.assertNotIn("MOT_AWS_IOT", discovery)
        self.assertNotIn("MOT_DISPLAY_BLE", discovery)
        self.assertIn("BLE_SENSOR_RAW", SOURCE)
        self.assertIn("lastDiscoveryAddress", SOURCE)
        self.assertIn("MOT_BLE_SENSOR_DISCOVERY", CONFIG_SOURCE)
        self.assertIn("stable known-device comparison", CONFIG_SOURCE)
        self.assertIn("never changes the persisted assignment registry", SOURCE)
        self.assertIn(
            'MOT_VERSION "C6-001-REV65-BLE-SENSOR-DISCOVERY-B025"', VERSION
        )

    def test_bm2_diagnostic_is_bounded_and_query_only(self):
        self.assertIn("setActiveScan(true)", SOURCE)
        self.assertIn("kScanDurationSeconds = 15", SOURCE)
        self.assertIn("kScanIntervalMs = 60000", SOURCE)
        self.assertIn("mbedtls_aes_crypt_cbc", SOURCE)
        self.assertIn("BLEDevice::createClient()", SOURCE)
        self.assertIn("kBm2NotifyUuid", SOURCE)
        self.assertIn("decoded[0] != 0xF5", SOURCE)
        self.assertIn("notify->subscribe", SOURCE)
        self.assertIn("c6Bm2DiagRequestHistory", SOURCE)
        self.assertIn("const uint8_t request[] = {0xE7, 0x01}", SOURCE)
        self.assertIn("0xE3, 0x00, 0x00", SOURCE)
        self.assertIn("kMaximumHistorySamples = 2048", SOURCE)
        self.assertIn("kMaximumBm6HistorySamples = 1438", SOURCE)
        self.assertIn("kHistoryBufferSize = kMaximumHistorySamples * 4 + 16", SOURCE)
        self.assertIn("terminatorOffset", SOURCE)
        self.assertIn("historyRequestedSamples = expected < kMaximumHistorySamples", SOURCE)
        self.assertIn("static_cast<uint8_t>(historyRequestedSamples >> 24)", SOURCE)
        self.assertIn("normalizeHistoryOrder();", SOURCE)
        self.assertIn("newest first", SOURCE)
        self.assertIn(r'\"sampleOrder\":\"oldest_to_newest\"', SOURCE)
        self.assertIn("stale GATT disconnect retried", SOURCE)
        self.assertIn("connectedProtocol == MonitorProtocol::None", SOURCE)
        self.assertIn("++staleDisconnectFailures;", SOURCE)
        self.assertNotIn(
            "staleDisconnectFailures = result == 0 ? 0", SOURCE
        )
        self.assertIn(r'\"disconnectAttempts\"', SOURCE)
        self.assertIn("disconnect failed; live session retained", SOURCE)
        self.assertIn("scheduled refresh reusing live BM2/BM6 session", SOURCE)
        self.assertIn("BLEDevice::deinit(false)", SOURCE)
        self.assertIn("c6DisplayBleSetup();", SOURCE)
        self.assertIn(r'\"bleStackRecoveries\"', SOURCE)
        self.assertIn("bm2GattCandidate && selectedMonitor", SOURCE)
        self.assertIn("effectiveBm6 && selectedMonitor", SOURCE)
        self.assertIn("scheduled retry after failed BM2/BM6 cycle", SOURCE)
        self.assertIn(r'\"requestedSamples\"', SOURCE)
        self.assertIn(r'\"windowTruncated\"', SOURCE)
        self.assertIn("no configuration write", SOURCE)
        self.assertIn("c6Bm6DiagConnect", SOURCE)
        self.assertIn("0xD1, 0x55, 0x07", SOURCE)
        self.assertIn("kBm6Key", SOURCE)
        self.assertIn("lastTemperatureC", SOURCE)

    def test_ble_scan_cannot_exhaust_heap_during_ota_or_busy_discovery(self):
        self.assertIn("kScanSliceSeconds = 5", SOURCE)
        self.assertIn("kScanStartMinimumLargestBlock", SOURCE)
        self.assertIn("kScanStopMinimumLargestBlock", SOURCE)
        self.assertIn("heap_caps_get_largest_free_block", SOURCE)
        self.assertIn("c6DisplayWifiOtaExclusiveMode()", SOURCE)
        self.assertIn("c6RemoteOtaPriorityPending()", SOURCE)
        self.assertIn("scanner->start(sliceSeconds, nullptr, false)", SOURCE)
        self.assertNotIn("void scanComplete(BLEScanResults)", SOURCE)
        self.assertIn(r'\"scanMemoryDeferrals\"', SOURCE)
        self.assertIn(r'\"scanMemoryStops\"', SOURCE)
        self.assertIn(r'\"scanOtaDeferrals\"', SOURCE)

    def test_local_ui_auto_diagnostic_is_bounded(self):
        self.assertIn("kAutoCaptureTimeoutMs = 60000", SOURCE)
        self.assertIn("kAutoMaximumConnectionAttempts = 3", SOURCE)
        self.assertIn("autoDiagnostic", SOURCE)
        self.assertIn("exclusiveConnectionRequired", SOURCE)
        self.assertIn("c6Bm2DiagRequestHistory()", SOURCE)
        self.assertIn("BM6 connected; collecting live values", SOURCE)
        self.assertIn("Battery monitor diagnostics", WEB)
        self.assertIn("d.bm2", WEB)

    def test_bm6_history_uses_captured_read_only_protocol(self):
        self.assertIn("c6Bm6DiagRequestHistory", SOURCE)
        self.assertIn("0xD1, 0x55, 0x05", SOURCE)
        self.assertIn("writeBm6EncryptedCommand", SOURCE)
        self.assertIn("decryptIndependentBlocks", SOURCE)
        self.assertIn("BM6 history transfer started", SOURCE)
        self.assertIn("BM6 history requested", SOURCE)
        self.assertIn("kBm6HistoryCadenceMinutes = 30", SOURCE)
        self.assertIn("voltage < 6.0f || voltage > 18.0f", SOURCE)
        self.assertIn("BM6 live values and bounded history captured", SOURCE)

    def test_only_current_bm6_temperature_enters_productive_chain(self):
        self.assertIn("decoded[0] != 0xD1", SOURCE)
        self.assertIn("lastTemperatureValid = true", SOURCE)
        self.assertIn("temperatureDeciC", SOURCE)
        for publisher in (AWS, LOCAL_MQTT):
            self.assertIn('system/supply_temperature_c', publisher)
            self.assertIn('system/supply_temperature_valid', publisher)
            self.assertIn('system/supply_temperature_source', publisher)
            self.assertIn('"bm6_ble"', publisher)
        self.assertIn("VehicleBoardTemperatureV1", PROTOCOL)
        self.assertIn("Kept separate from VehicleBoardNetworkV1", PROTOCOL)


if __name__ == "__main__":
    unittest.main()
