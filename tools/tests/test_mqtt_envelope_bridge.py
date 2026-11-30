from pathlib import Path
import json
import tempfile
import unittest

from tools.mqtt.envelope_bridge import (
    EnvelopeBridge,
    EnvelopeError,
    StateStore,
    decode_envelope,
)

SOURCE = (Path(__file__).resolve().parents[2] / "tools/mqtt/envelope_bridge.py").read_text(
    encoding="utf-8"
)


class PublishResult:
    rc = 0


class FakeClient:
    def __init__(self):
        self.messages = []

    def publish(self, topic, payload, qos, retain):
        self.messages.append((topic, payload, qos, retain))
        return PublishResult()


def payload(sequence=73, sampled_at=1790426940000, values=None):
    return json.dumps({
        "version": 1,
        "vehicleId": "pioneer",
        "deviceId": "MOT-80A2DA",
        "sequence": sequence,
        "sampledAt": sampled_at,
        "values": values or {
            "display/soc": 21,
            "access/central_locked": True,
            "system/ip_address": "192.168.11.28",
        },
    }, separators=(",", ":")).encode()


class MqttEnvelopeBridgeTests(unittest.TestCase):
    def test_manual_shutdown_is_clean(self):
        self.assertIn("except KeyboardInterrupt:", SOURCE)
        self.assertIn('"reason":"keyboard_interrupt"', SOURCE)
        self.assertIn("client.disconnect()", SOURCE)

    def test_decodes_vehicle_from_topic_and_rejects_identity_mismatch(self):
        prefix, vehicle, envelope = decode_envelope(
            "mot/pioneer/telemetry/state/v1", payload()
        )
        self.assertEqual((prefix, vehicle), ("mot", "pioneer"))
        self.assertEqual(envelope["sequence"], 73)
        changed = json.loads(payload())
        changed["vehicleId"] = "other"
        with self.assertRaises(EnvelopeError):
            decode_envelope(
                "mot/pioneer/telemetry/state/v1",
                json.dumps(changed).encode(),
            )

    def test_expands_to_legacy_retained_topics_with_legacy_scalar_text(self):
        with tempfile.TemporaryDirectory() as directory:
            client = FakeClient()
            bridge = EnvelopeBridge(client, StateStore(Path(directory) / "state.json"))
            result = bridge.expand("mot/pioneer/telemetry/state/v1", payload())
            self.assertEqual(result["published"], 3)
            self.assertEqual(client.messages, [
                ("mot/pioneer/display/soc", b"21", 1, True),
                ("mot/pioneer/access/central_locked", b"true", 1, True),
                ("mot/pioneer/system/ip_address", b"192.168.11.28", 1, True),
            ])

    def test_duplicate_is_not_republished_and_state_survives_restart(self):
        with tempfile.TemporaryDirectory() as directory:
            state_path = Path(directory) / "state.json"
            first = FakeClient()
            EnvelopeBridge(first, StateStore(state_path)).expand(
                "mot/pioneer/telemetry/state/v1", payload()
            )
            second = FakeClient()
            result = EnvelopeBridge(second, StateStore(state_path)).expand(
                "mot/pioneer/telemetry/state/v1", payload()
            )
            self.assertEqual(result["reason"], "duplicate")
            self.assertEqual(second.messages, [])

    def test_removed_value_is_cleared_with_retained_tombstone(self):
        with tempfile.TemporaryDirectory() as directory:
            client = FakeClient()
            bridge = EnvelopeBridge(client, StateStore(Path(directory) / "state.json"))
            bridge.expand("mot/pioneer/telemetry/state/v1", payload())
            client.messages.clear()
            result = bridge.expand(
                "mot/pioneer/telemetry/state/v1",
                payload(sequence=74, sampled_at=1790427000000,
                        values={"display/soc": 20}),
            )
            self.assertEqual(result["cleared"], 2)
            self.assertIn(
                ("mot/pioneer/system/ip_address", b"", 1, True),
                client.messages,
            )

    def test_envelope_tombstone_clears_all_derived_retained_values(self):
        with tempfile.TemporaryDirectory() as directory:
            client = FakeClient()
            bridge = EnvelopeBridge(client, StateStore(Path(directory) / "state.json"))
            bridge.expand("mot/pioneer/telemetry/state/v1", payload())
            client.messages.clear()
            result = bridge.expand("mot/pioneer/telemetry/state/v1", b"")
            self.assertEqual("cleared", result["status"])
            self.assertEqual(3, result["cleared"])
            self.assertTrue(all(message[1] == b"" for message in client.messages))

    def test_vehicle_allowlist_and_recursive_key_are_fail_closed(self):
        with self.assertRaises(EnvelopeError):
            decode_envelope(
                "mot/pioneer/telemetry/state/v1", payload(), {"other"}
            )
        with self.assertRaises(EnvelopeError):
            decode_envelope(
                "mot/pioneer/telemetry/state/v1",
                payload(values={"telemetry/state/v1": "loop"}),
            )


if __name__ == "__main__":
    unittest.main()
