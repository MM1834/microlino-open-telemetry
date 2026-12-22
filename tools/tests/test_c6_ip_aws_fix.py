from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
AWS = (ROOT / "firmware/esp32-c6/src/c6_aws.cpp").read_text(encoding="utf-8")
CLIENT = (ROOT / "firmware/shared-libs/MotAwsIot/src/MotAwsIot.cpp").read_text(
    encoding="utf-8"
)
HEADER = (ROOT / "firmware/shared-libs/MotAwsIot/src/MotAwsIot.h").read_text(
    encoding="utf-8"
)
RESOLVED = (
    ROOT / "firmware/common/network/resolved_network_client_secure.h"
).read_text(encoding="utf-8")
VERSION = (ROOT / "firmware/common/system/version.h").read_text(encoding="utf-8")


class C6IpAwsFixTests(unittest.TestCase):
    def test_rev81_identity_is_explicit(self):
        self.assertIn('#define MOT_REVISION "REV81"', VERSION)
        self.assertIn('C6-001-REV81-IP-AWS-FIX', VERSION)

    def test_network_path_includes_profile_ip_and_bssid(self):
        identity = AWS.split("String networkPathIdentity()", 1)[1].split("\n}", 1)[0]
        self.assertIn("c6NetworkProfileName()", identity)
        self.assertIn("c6NetworkIp()", identity)
        self.assertIn("c6NetworkBssid()", identity)
        self.assertIn("networkPath != activeAwsNetworkPath", AWS)

    def test_path_change_forces_fresh_endpoint_resolution(self):
        prepare = AWS.split("void c6AwsPrepareNetwork()", 1)[1].split(
            "void c6AwsDisconnect()", 1
        )[0]
        self.assertIn("client.clearEndpointResolution()", prepare)
        self.assertIn("client.resolveEndpointOnLoopTask()", prepare)
        self.assertIn("client.endpointResolutionReady()", prepare)

    def test_repeated_tls_failures_request_dns_refresh(self):
        self.assertIn("ENDPOINT_REFRESH_FAILURES = 3", HEADER)
        self.assertIn("secureClient_.clearResolution()", CLIENT)
        self.assertIn("endpoint refresh requested", CLIENT)

    def test_runtime_diagnostics_include_resolved_endpoint(self):
        self.assertIn('" endpointIp="', AWS)
        self.assertIn("resolvedEndpointAddress()", AWS)
        self.assertIn("String resolvedAddress() const", RESOLVED)

    def test_display_tls_handshake_has_observed_margin(self):
        display_setup = CLIENT.split("#ifdef MOT_DISPLAY_BLE", 1)[1].split(
            "#else", 1
        )[0]
        self.assertIn("setHandshakeTimeout(7)", display_setup)


if __name__ == "__main__":
    unittest.main()
