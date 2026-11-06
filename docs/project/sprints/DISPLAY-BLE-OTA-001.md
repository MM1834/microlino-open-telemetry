# DISPLAY-BLE-OTA-001 — Display-initiated local update

**Status:** OTA-v2 PRE41-to-PRE42 physically accepted

**Owner:** MOT Display / C6 firmware
**Last reviewed:** 2026-10-30

## Objective

Allow an already initialized MOT Display to install a target-matched successor
image directly from its bonded MOT adapter over BLE. Keep first installation in
the controlled WebFlasher and keep AWS outside the firmware transport and start
decision.

## Accepted boundary

- the display initiates the operation through an explicit local gesture;
- the adapter exposes one immutable image compiled into its N16 release;
- manifest, control and data characteristics require encrypted GATT access;
- target identity and firmware version must match before any flash write;
- the display writes only the inactive OTA partition and verifies the complete
  SHA-256 digest before activating it;
- a disconnect, malformed record, CRC error, write error or hash mismatch aborts
  the candidate and leaves the running application selected;
- no AWS command, portal command, WiFi credential or arbitrary uploaded image is
  part of the path.

## Current implementation

The common BLE contract retains the v1 manifest, control and bounded 112-byte
data records and adds a separate v2 read characteristic. Its final record is
236 bytes and carries a 224-byte data payload plus fixed metadata and CRC. The
v2 receiver requests MTU 517 and selects the larger records only during an
explicit update; an older peer continues over v1. The record remains below the
observed 247-byte physical PDU boundary; 400- and 480-byte payload experiments
were rejected after reproducible fragmentation corruption. The adapter advertises the
feature only in N16 builds that embed a
reproducibly hashed display bundle. The first bundle target is exactly
`waveshare-esp32-s3-touch-lcd-185c-v2`. The 1.85C MOT Status page exposes the
update only after a ten-second touch/key hold and reports progress locally.
PRE21 additionally serializes re-pairing teardown: it disconnects GATT first and
clears the controller bond from the normal loop only after the disconnect
callback has released the remote characteristics.
PRE22 fixes a physically reproduced NimBLE descriptor-discovery queue assertion.
Only the time-critical telemetry, driving and status records retain CCCD
subscriptions; extended and low-rate records are now read on staggered bounded
intervals, avoiding the connect-time descriptor burst without changing their
wire format or presentation.
PRE24 is the first intended physical adapter-to-display OTA acceptance image. It
also extends both startup images to one second each on 1.85C, keeps both DualEye
images visible for two seconds, gives the multilingual regeneration state a
smaller style, raises the 12-V chart within the round safe area and uses a safer
multilingual settings-title position.
PRE27 adds a dedicated MOT-image progress page and an encrypted, additive
`display-identity-v1` write. After each bonded connection the display reports
the exact target and firmware version it is actually running. The adapter
publishes a changed identity, and otherwise refreshes it at most daily, as
`system/display_target` and `system/display_firmware_version`; the portal shows
both as optional adapter information. An older display or adapter simply leaves
these values unavailable.

PRE40 freezes the PRE39 feature set under a strictly newer immutable identity.
It intentionally contains no functional change: PRE39 remains installed on the
test display while REV59 embeds PRE40, allowing the full and interrupted OTA
acceptance to exercise the exact binary intended for later production promotion.

PRE41 is the USB-installed v2 receiver baseline. REV60 embeds the strictly newer
PRE42 image. This pair is intentionally otherwise identical and therefore tests
the additive v2 transport plus PRE41's complete ESP-image digest comparison
without mixing an unrelated UI change into the acceptance run.

The receiver compiles for 1.85C, DualEye and 1.28 non-touch. It is operationally
enabled only for 1.85C. DualEye has suitable A/B space but no offered bundle or
UI acceptance yet. The 1.28 non-touch target's current small application layout
does not provide a safe maintained A/B update path and remains WebFlash-only.

## Validation

- PRE40 1.85C candidate: 1,544,704 of 6,553,600 application bytes (23.6%),
  SHA-256 `5113d98b6866a24b338ab00046fe007caa3989f737fde3882035d49de445f834`;
- DualEye compatibility build: 1,005,603 of 6,553,600 bytes (15.3%);
- 1.28 compatibility build: 1,075,966 of 1,310,720 bytes (82.1%); OTA disabled;
- REV59 N16 adapter with byte-identical PRE40 image: 3,561,552 bytes,
  66.3% application flash, SHA-256
  `4196e0f1ae510a0be632af164d248df68548e2e5bdeddd060fdeeb1686c05cca`;
- source contract tests cover encrypted access, explicit start, exact target,
  packet sizes, inactive-partition write and SHA-256 gating; eight pass;
- the ESP image's appended SHA-256 was independently reproduced from all prior
  image bytes and PRE40 explicitly compares it before slot activation;
- REV59 is hash-verified in both B.025 slots with NVS and assignments retained;
- PRE39 physically completed telemetry and manifest subscriptions and accepted
  the PRE40 offer after the server-side subscription-settle guard was applied.
- PRE41 USB baseline: 1,545,888 bytes, SHA-256
  `610c0181df5bb3629558067b49ed29036464424db698005a53dbe3ac784e120a`;
- PRE42 OTA-v2 target: 1,545,888 bytes, SHA-256
  `e5eb17e53a318b91760e3cba6a7ce5bbdc037ff9837af09d2efc3630f79a67bd`;
- REV60 N16 adapter: 3,563,456 bytes, SHA-256
  `f58df8ebe4ef8edd00e46c2bca0c10fc299049b18676980b722cd0e00245a8a1`;
- the PRE42 file embedded in REV60 is byte-identical to the independently built
  target; eleven focused OTA contract tests pass;
- PRE41 is installed over USB and REV60 is hash-verified in both B.025 app slots;
  retained provisioning reconnected the display and exposed the PRE42 offer.
- a physical 9.95-second hold exposed an unsafe UI fall-through into the
  three-second re-pair action. PRE41 now accepts the final 500 ms of the
  advertised ten-second hold and suppresses re-pairing whenever an update is
  offered; the corrected baseline reconnected and exposed PRE42 again.

## Physical acceptance

1. **Passed:** receiver-capable PRE39 was installed once over USB.
2. **Passed:** REV59 carried the byte-identical, strictly newer PRE40 image.
3. **Passed:** availability appeared only after the bonded encrypted link and
   offered the ten-second explicit action.
4. **Passed:** a deliberately interrupted transfer left PRE39 bootable and able
   to reconnect to the same offer.
5. **Passed:** the complete transfer activated the inactive slot, rebooted and
   reported `MOT-DISPLAY-1.85-0.4.1-PRE40` locally and to the adapter.
6. **Passed:** PRE41 selected OTA-v2 with 224-byte payloads and MTU 517 for the
   explicit PRE42 update; no record CRC failure occurred.
7. **Passed:** the 1,545,888-byte PRE42 transfer completed in about five minutes,
   passed the complete ESP-image digest check and activated the inactive slot.
8. **Passed:** the display rebooted, restored normal bonded telemetry and the
   maintainer confirmed `MOT-DISPLAY-1.85-0.4.1-PRE42` locally.

The completed v1 run remains compatibility and interruption evidence. OTA-v2
roughly halves the request count while staying below the corruption boundary;
larger read records are not accepted on the tested S3 Bluedroid/C6 NimBLE path.
Further speed improvement would therefore require a separately designed
push/streaming transport rather than another record-size increase.

The transport gates are complete. WebFlasher remains the first-install method;
public WebFlash activation and a production label remain explicit release
actions and are not implied by this prototype acceptance.

## Product build integration

The accepted code is integrated into both product build entry points. The
display project's default environment is the audit-stable PRE42 environment,
and canonical `nanoesp32c6-n16` builds REV60 with its generated PRE42 bundle.
The 2026-10-30 verification build passed at 23.6% display flash and 66.4% adapter
flash. Its standalone and embedded PRE42 files are byte-identical; 12 focused
OTA contracts and 21 TPMS contracts pass. These newly built hashes contain new
ESP build metadata and do not supersede the physically installed artifact
hashes recorded above.

## Stable product promotion

The accepted transport is now carried by stable display identity
`MOT-DISPLAY-1.85-0.4.1` and embedded byte-identically in N16 REV61. Both are
active in the private AWS WebFlash catalog after replacement-free Change Set
`webflash-rev61-display-185-0-4-1-20261030`; immutable artifact read-back and
backend health checks pass. Exact-release grants were not migrated. The final
physical product gate is B.025 WebFlash to REV61 followed by the explicit local
PRE42-to-stable OTA and normal telemetry reconnection.
