# DISPLAY-DEMO-001 — isolated exhibition display environment

**Status:** Completed — four display variants physically accepted

**Completed:** 2026-11-08

## Objective

Provide an exhibition environment for the maintained MOT Displays without
using a productive MOT adapter, vehicle, CAN bus or cloud service. Existing
display firmware and the encrypted BLE display contract remain the integration
boundary.

## Delivered system

`firmware/mot-display-demo-hub` is an independent firmware product. It simulates
an endless driving, parking and charging sequence plus journey, GNSS, altitude,
tyre-pressure, 12-V history, BM6 temperature, warning and software-version
records. A local access point retains authenticated scene control. AWS, ABRP,
MQTT, portal, vehicle credentials and OTA are absent.

Two ESP32-S3-CAM N16R8 modules run the same three-peer demo behavior through
NimBLE. Hub A retains `0.2.0-S3`; Hub B uses `0.2.1-S3-AP2`, which differs only
in its version marker and local access-point SSID. The earlier classic ESP32
line is retained as the independently buildable `0.3.0` single-display fallback
but is not part of the accepted exhibition setup.

The S3 Long display additionally received the production-stream candidate
`MOT-DISPLAY-S3-LONG-1.0.4`. Its three-second status-page re-pairing action now
clears the fixed adapter assignment and BLE bond while touch remains held,
rather than depending on an unreliable AXS15231B release report. The ten-second
OTA gesture is unchanged. This display image is physically accepted for the
exhibition but is not thereby published or promoted through any release catalog.

## Physical acceptance

The final bench configuration passed with all equipment initially powered off:

- S3-CAM A reconnected the 1.28-inch DualEye, 1.28-inch non-touch and 1.85C
  displays and drove all three concurrently;
- S3-CAM B paired and drove the S3 Long display after its local re-pair fix;
- all four variants followed the running demo sequence without display-side BLE
  protocol changes;
- both S3-CAM modules start the demo automatically after power restoration.

The three-display demo application is 1,201,808 bytes with SHA-256
`dcfc0ac82d6fd10390883f6f21bcd6bef9603d1cd958f62309a7d546b5bf066b`.
The AP2 variant written to Hub B is 1,201,824 bytes with SHA-256
`28ebb930ba140c4c75225690c5c77f851f4508e68a3d7feae454209701eca066`.
The S3 Long 1.0.4 application written during physical acceptance was 2,109,568
bytes with SHA-256
`838a0456a36ecfebec926b9ae978b55f85e46828e3388e173b154872da35e3a4`.
The subsequently rebuilt, source-equivalent OTA artifact has the same size and
SHA-256 `38a9b11a64676a9251d685ed5219bef226f5b7f9fa84cc62045f4429d4011458`;
that exact immutable binary is the one published for `ml-pilot-025`. The
physically written applications passed device-side hash verification. The
focused display contract suite passed 25 tests before OTA publication.

The second hub uses the dedicated `0.2.1-S3-AP2` variant so its local access
point is distinguishable as `MOT-Display-Demo-ap2`; the first hub retains
`MOT-Display-Demo`. Password, control address and BLE simulation are identical.

## Accepted boundary

Three simultaneous displays per S3-CAM are accepted. Four displays on one
module are excluded because the packaged NimBLE host is compiled for three
connections; the exhibition instead uses the two accepted modules. No automatic
feature synchronization with productive adapter firmware is required. New demo
records are added manually when useful.
