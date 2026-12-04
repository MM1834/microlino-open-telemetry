# ESP32-C6 Firmware Release Notes

> **Current MOT N16 production release:** `C6-001-REV78-DIAGNOSTICS-COPY`

### `C6-001-REV78-DIAGNOSTICS-COPY`

The C6 local WebUI can copy the displayed Runtime Diagnostics JSON. On local
HTTP it uses browser text selection as a fallback. Copying was accepted on
iPhone with B.025. This build also includes the 12-V BatMon undervoltage
qualification and BLE display polling changes from the preceding candidates.
The intermittent AWS connection failure remains unresolved.

N16 WebFlash and the existing eligible MOT OTA pilot offers use the exact
2,093,712-byte application with SHA-256
`17e720825bca638d4a2afaecef53a013dece4b66e222d432da2f6d1fd754ac59`.

### `C6-001-REV74-BLE-SCAN-MEMORY-GUARD` — bounded BLE discovery heap

REV74 retains the physically accepted REV73 display-OTA path and closes the
local `std::bad_alloc` reset observed on B.001. Address-to-line resolution of
the matching ELF identified the Arduino BLE scanner copying a parsed
`BLEAdvertisedDevice` and its service-UUID vector on the NimBLE host task after
the retained advertiser set had grown under fragmented heap.

BM2/BM6 and TPMS discovery now runs as five-second slices that clear the BLE
result map between slices. The firmware no longer registers BLEScan's by-value
completion callback, defers or stops discovery while adapter/display OTA owns
the transport, and enforces both total-free-heap and largest-contiguous-block
limits before and during scanning. Runtime diagnostics expose scan slices,
memory deferrals/stops and OTA deferrals. The change is in the shared C6 scan
component used by the current N16 path; it does not change CAN decoding,
BatMon/TPMS assignments or display pairing.

Physical acceptance completed on B.001: a bounded BLE discovery run completed
without allocation deferral or reset, followed by a successful S3 Long
`1.0.3` to `1.0.4` display OTA with stable adapter, AWS and display operation.
Three additional preconfigured N16 adapters then booted the same generic image
after hash-verified USB installation. The private 2,091,344-byte OTA artifact
has SHA-256
`f3e2206331716e8956113b0fc3e8df052b159e87dabe351ba2b3f0f966e1a905`.
READY Portal OTA records bind it to the last observed exact predecessors of
`ml-pilot-025`, `ml-pilot-021`, `ml-pilot-023`, `ml-pilot-026` and
`ml-pilot-038`; the corresponding REV71 adapter offers are `SUPERSEDED`.
Publication and OWNER-context verification created no OTA job.
The byte-identical application is active in the controlled N16 WebFlasher
catalog through replacement-free Change Set
`n16-webflash-rev74-prod-20261109`. Stack parameters and effective Lambda
environment read back the exact version, size, digest and object key. Existing
REV71 grants remain bound to REV71 and require explicit renewal; no grant was
silently migrated. REV71 remains the immutable application rollback artifact,
while USB recovery retains the accepted 16 MB partition layout and can restore
either exact application without erasing NVS or LittleFS.

Production dependency closure:

- **Application:** immutable 2,091,344-byte N16 image and digest agree across
  USB, MOT OTA and WebFlasher.
- **First install/recovery:** the private 2,156,880-byte combined factory image
  has SHA-256
  `2d357c3f6a2b34d73e5521f07068d08de718330166a4d005c754904594c539b6`
  and embeds the released application; full-object S3 read-back passed.
- **MOT OTA:** exact predecessor binding, signed manifest, inactive-slot write,
  rollback and device-reported REV74 behavior retain the accepted REV73 path.
- **WebFlash:** the application-only `0x10000` path is active with exact
  metadata and preserves NVS, OTA data, LittleFS and credentials.
- **Compatibility:** dual CAN, GPS, AWS, BLE display, BatMon/TPMS discovery and
  the S3 Long display-OTA coexistence run passed on the production source.
- **Permissions:** existing object-specific IAM and shared Thing-scoped Jobs
  policy were reused; the Change Set introduced no replacement or deletion.
- **Operations:** REV71 remains the immutable application rollback point;
  WebFlasher grants require explicit renewal and no fleet job was started.

### `C6-001-REV71-AWS-WIFI-SESSION-RESET-B035` — AWS session reset after WiFi switch

REV71 retains REV70 and resets the AWS TLS socket, failure counter and retry
backoff immediately after a successful WiFi profile/IP transition. The exact
generic N16 application is 2,088,288 bytes with SHA-256
`a84a122b0320d972529d292630a3f77e59ea99b45404c247bb8a014e85daae10`.
It was activated in the controlled WebFlasher catalog through replacement-free
Change Set `n16-webflash-rev71-wifi-session-reset-20261107`; the audited
`ml-pilot-026` OWNER grant was renewed for this exact artifact through
2026-11-09 19:37 CET. The same binary was prepared in the private MOT Portal
OTA catalog for `pioneer`, `ml-pilot-025`, `ml-pilot-021`, `ml-pilot-023`,
`ml-pilot-026`, `ml-pilot-033`, `ml-pilot-038` and `ml-pilot-034`, each bound
to its observed predecessor. Those adapter entries are now `SUPERSEDED` after
REV74 acceptance or direct USB installation. The `ml-pilot-026` release was
bound specifically to its reported REV70 predecessor and Thing
`mot-ml-b8f6da`.
`ml-pilot-035` is also authorized for Portal OTA but already reports REV71, so
no same-version catalog entry is exposed. OWNER-context reads returned the exact
release where an update is applicable. No OTA job or installation was started
during publication.

### `C6-001-REV70-AWS-BATMON-TPMS-OTA-POLICY-GUARD-B001` — Jobs policy guard

REV70 retains the complete accepted REV69 feature set. It adds a persistent
Remote-OTA safety guard: after two consecutive immediate broker disconnects
following an AWS Jobs `start-next` request, Remote OTA disables itself while
ordinary AWS telemetry continues. The matching fleet migration attaches a
shared, connection-Thing-bound Jobs policy to all registered C6 adapters.

The exact generic N16 WebFlasher application is 2,087,792 bytes with SHA-256
`1a9a9f7f9a22b6852348380880d657d30ff584152480f30cd92fa55ea012a2bd`.
It is active in the private `nanoesp32c6-n16` catalog through replacement-free
Change Set `n16-webflash-rev70-policy-guard-20261107`. Existing grants were not
migrated. A separate audited 48-hour grant was created for the OWNER of
`ml-pilot-026` and validated through the deployed access handler.

### `C6-001-REV69-AWS-BATMON-TPMS-OTA-BM6TEMP-B001` — BM6 live temperature

REV69 forwards the already qualified current BM6 temperature through local and
AWS MQTT, cloud current state, portal and a separate additive encrypted BLE
packet for MOT Displays. BM2 and battery-monitor history remain deliberately
temperature-free because no corresponding frame has been qualified.
The matching display successors are `MOT-DISPLAY-1.85-0.5.2` and
`MOT-DISPLAY-S3-LONG-1.0.3`.
>
> **B.025 installed acceptance candidate:** `C6-001-REV60-AWS-TPMS`

> **Separate analysis build:** `C6-001-REV36-BM2-BM6-DIAG` is an N16-only,
> BLE battery-monitor qualification image for separate BM2 and BM6 protocols. It does not change the production REV36
> release or its WebFlash artifacts.
>
> **Current field-accepted release:** `C6-001-REV29-AWS`

### `C6-001-REV68-AWS-BATMON-TPMS-OTA-B001` — Remote-OTA isolation switch

REV68 adds a persistent local Remote-OTA runtime switch for isolating an observed
AWS Jobs/MQTT reconnect loop without removing the adapter claim, certificate,
vehicle assignment or OTA policy. `remote ota disable` stops Jobs subscription
and `start-next` polling immediately and survives reboot; `remote ota enable`
restores it. A change is rejected while an adapter/display transfer or boot
confirmation is pending. `remote ota status` and the support status expose the
compiled and effective state. Remote OTA remains enabled by default.

### `C6-001-REV67-AWS-BATMON-TPMS-OTA-B001` — shared BM2/BM6 cloud History candidate

REV67 adds BM6's physically qualified 30-minute device History to the existing
acknowledged offline backfill path. It preserves the common `supplyVoltage`
series, labels recovered points `bm6-history-backfill-v1`, uses a separate
persistent cursor and leaves the local 1.85C/S3 Long display packet unchanged.
The Vehicle API exposes `bm6_ble_history` to ACTIVE OWNER and VIEWER assignments
without widening vehicle authorization. The original BM2 envelope remains
compatible. `ml-pilot-021` is the controlled physical acceptance target.

The exact 2,069,344-byte application has SHA-256
`8d7964ee416bd600058da50826cf60869003b5c5344efcca1d316b7ff922b000`.
It is stored as an AES256-encrypted, versioned private artifact and activated in
the controlled `nanoesp32c6-n16` OTA-MOT/Web-Flasher catalog through the
replacement-free Change Set
`webflash-rev67-n16-bm6-history-20261106`. The onboarding stack reached
`UPDATE_COMPLETE`. Seven-day grants were created for the two explicitly named
pilot accounts and read back as `authorized=true`; they expire on 2026-11-13.
No adapter was updated by catalog activation itself.

### `C6-001-REV66-AWS-BATMON-TPMS-OTA-B001` — consolidated BM2/BM6 production candidate

REV66 consolidates the physically qualified BM6 live/history decoder with the
BM2 bounded-window, wire-order, exact-binding and BLE recovery corrections. The
canonical `nanoesp32c6-n16` environment is now the generic B.001 downloaded-OTA
production profile and emits REV66 at the standard build path. The former
embedded 1.85C bundle remains available only as
`nanoesp32c6-n16-embedded-185c-legacy`; the longer B.001 production environment
name is retained as an alias. Physical BM2 reacquisition on B.001 remains the
release gate.

### `C6-001-REV61-AWS-TPMS` — stable 1.85C product bundle

REV61 retains the physically accepted REV60 OTA-v2 and assignment-gated TPMS
behaviour, but replaces the prototype display identity with the stable product
identity `MOT-DISPLAY-1.85-0.4.1`. The display application is 1,545,872 bytes
with SHA-256
`f6036094c48d321feb49950c46ab0d77c25e36cb18bb7c9ba571a87591f920b0`.
The 3,563,424-byte adapter application has SHA-256
`10978248fe37b1acb521322721243e2a4e4d2dd2a74f7af05fc6b7c8ad24ddfa`
and embeds that display file byte-identically.

The full ESP32-S3 factory-install image is 1,611,408 bytes with SHA-256
`9c818458d58da6e6f07144debb8177a539cd646776fadfaec4990a2c017ee883`.
Replacement-free Change Set
`webflash-rev61-display-185-0-4-1-20261030` activated REV61 and the stable
display release together in the private versioned WebFlash catalog. Both S3
objects are AES256 encrypted and were downloaded again with matching hashes;
the stack reached `UPDATE_COMPLETE`, Lambda is active/successful and recent
error logs are empty. XIAO and both 1.28-inch release slots were unchanged.
Existing exact-release grants were deliberately not migrated. Physical adapter
WebFlash followed by PRE42-to-stable local display OTA remains the final field
acceptance sequence.

### `C6-001-REV60-AWS-TPMS` — physically accepted display OTA-v2

REV60 promotes the additive display OTA-v2 transport into the canonical N16
production profile while retaining encrypted GATT, exact target/version checks,
inactive-slot writes, per-record CRC and complete ESP-image SHA-256 validation.
The separate v2 read record carries 224 data bytes in 236 bytes and negotiates
MTU 517 only after an explicit update start; older displays retain the 112-byte
v1 path. Both qualified, assignment-gated TPMS families remain enabled.

The exact 1,545,888-byte PRE42 display image has SHA-256
`e5eb17e53a318b91760e3cba6a7ce5bbdc037ff9837af09d2efc3630f79a67bd`.
The 3,563,456-byte REV60 adapter application has SHA-256
`f58df8ebe4ef8edd00e46c2bca0c10fc299049b18676980b722cd0e00245a8a1`
and embeds that byte-identical image. REV60 was written hash-verified to both
B.025 application slots with NVS, AWS, pairing and all four TPMS assignments
retained.

The physical PRE41-to-PRE42 run selected v2, transferred the complete image in
about five minutes without record corruption, passed the complete digest check,
activated the inactive slot and rebooted as PRE42. The display restored its
normal bonded telemetry link, and the maintainer confirmed PRE42 locally.
Eleven focused OTA contracts pass. Public WebFlash catalog activation remains a
separate release action.

The accepted source state is now wired into both product build entry points:
the default display environment selects PRE42, and canonical
`nanoesp32c6-n16` builds REV60 with that PRE42 bundle. A 2026-10-30 verification
build produced a byte-identical standalone/embedded 1,545,888-byte PRE42 image
with SHA-256
`788e4a11ce836cf8963e2065de8dece81499c203e0beecd2904bd52ec622970c`
and a 3,563,456-byte REV60 application with SHA-256
`6814fefb3c4f1ac11210a34e70a5c4622c75736f7b4ad4e9115633c0d73a8953`.
ESP build metadata means these verification-build hashes do not replace the
hashes of the physically installed acceptance artifacts above.

### `C6-001-REV59-AWS-TPMS` — PRE39 subscription-settle compatibility

REV59 keeps the exact PRE40 bundle and all REV57 TPMS behaviour. It makes the
primary display telemetry characteristic notify-only and defers adapter
notifications for 1.5 seconds after each required subscription. This avoids a
Bluedroid PRE39 race in which the 5 Hz stream could begin before
`registerForNotify()` had completed locally.

The 3,561,552-byte application has SHA-256
`4196e0f1ae510a0be632af164d248df68548e2e5bdeddd060fdeeb1686c05cca` and was
hash-verified in both B.025 application slots without touching NVS. Physical
logs then confirmed PRE39 telemetry subscription, OTA-manifest subscription and
acceptance of the 1,544,704-byte PRE40 offer. The interrupted transfer left
PRE39 bootable and able to reconnect. A subsequent complete encrypted transfer
passed, rebooted from the new slot and reported
`MOT-DISPLAY-1.85-0.4.1-PRE40` both locally and back to the adapter. Transfer
throughput was operationally too slow and remains a production-optimization
item; PRE40's newly added image-digest comparison can only be exercised by a
later offered image or a controlled corrupt-image negative test.

### `C6-001-REV57-AWS-TPMS` — PRE40 display-OTA acceptance bundle

REV57 retains the complete REV56 adapter and TPMS behaviour and changes the
embedded 1.85C display bundle to the frozen
`MOT-DISPLAY-1.85-0.4.1-PRE40` release-acceptance candidate. PRE40 is
functionally identical to PRE39 apart from its identity and an explicit check of
the ESP application image's embedded SHA-256 before OTA slot activation. The
20-byte manifest remains wire-compatible so the installed PRE39 receiver can
fetch PRE40.

The exact PRE40 application is 1,544,704 bytes with SHA-256
`5113d98b6866a24b338ab00046fe007caa3989f737fde3882035d49de445f834`.
Its embedded ESP image digest was independently reproduced byte-for-byte. The
REV57 application is 3,561,200 bytes with SHA-256
`611f7951b784ea625c006320a90e489b1f85720a513d72b5f95f35376e72a05a`
and embeds that exact PRE40 binary. Eight display-OTA contracts and 21 focused
TPMS contracts pass.

REV57 was written hash-verified to both B.025 application slots without touching
NVS. It booted with all four TPMS assignments retained and reconnected to AWS.
The later REV59 compatibility increment completed the PRE39-to-PRE40 transfer,
restart/version read-back and deliberately interrupted-transfer tests. No
WebFlash catalog was changed.

### `C6-001-REV56-AWS-TPMS` — assignment-gated TPMS production profile

REV56 promotes the physically validated passive TPMS receiver from the B.025
special profile into the canonical N16 production build. It supports the two
qualified BLE advertisement families (`0x00AC` and `0x0100`) but remains inert
until an administrator explicitly assigns a discovered identity and protocol to
a wheel. There is no automatic sensor selection and no simulated or retained
boot value.

The second-family conversion was checked against a physical reference gauge on
2026-10-29: adapter and gauge independently reported `1.38 bar`. This validates
the decoder and pressure conversion, not the accessory's mechanical quality.
The tested external sensor has very little usable valve thread and can leak
unless tightened firmly; it is therefore retained as protocol evidence rather
than a recommended production accessory. Mounted-wheel drive and long-term
battery qualification remain open. The public WebFlash catalog is not advanced
by this repository promotion.

Both maintained N16 profiles build successfully at 24.3% RAM and 66.3% of the
application partition. The canonical application SHA-256 is
`a785d632480453a3b0e14bd34694ba76659963322f74a200ca4adeca6f1d7681`;
the B.025 application SHA-256 is
`b9608743bfa1d2c7f3380247012496d0fb4de593a0bfcd303a4994e22b8578b7`.
Binary string inspection confirms the intended REV56 identities in both images.
The canonical application was then written hash-verified to both OTA slots of
B.025 without touching NVS. It booted as `C6-001-REV56-AWS-TPMS`, reconnected to
AWS as `ml-pilot-025` and retained all four explicit wheel assignments.

### `C6-001-REV55-AWS` — Display BLE OTA candidate and TPMS pilot consolidation

REV55 keeps the standard N16 product free of an automatically selected local
sensor. Its bundled 1.85-inch Display image and encrypted local update service
form the current adapter-to-display BLE OTA candidate. Transfer, inactive-slot
write and integrity verification are implemented; successful and deliberately
interrupted physical transfer acceptance remain release gates.

The separate B.025 build consolidates the controlled local sensor path: one
assigned BM2/BM6-family 12-V monitor and four real TPMS sensors with persistent
front-left, front-right, rear-left and rear-right assignments. Fresh assigned
values reach the encrypted MOT Display record, AWS and local MQTT. The portal
provides live state, History and vehicle-specific notification settings; the
deployed daily email path is limited to one qualifying red-pressure observation
per user, vehicle and Europe/Zurich day. TPMS SMS remains a separate, disabled
opt-in. Fresh mounted-wheel presentation, drive acceptance and broader release
remain open, so this build is not a general TPMS release.

REV54 established restart/freshness behaviour and REV53 added the assigned
four-wheel stream. All additions preserve the released CAN and Display records.

### `C6-001-REV52-AWS` — bounded software-version publication

REV52 keeps VCU, IPC and BDU versions as retained state instead of repeating
them in every telemetry envelope. AWS and local MQTT include all currently
valid version tuples on the first successful publication after adapter start,
immediately when a tuple is first detected or changes, and otherwise at most
once per 24 hours. Failed publishes do not advance the cadence. All REV51 BM2
History recovery and REV50 receive-only decoder behaviour remain unchanged.

### `C6-001-REV51-AWS` — BM2 History gap recovery

REV51 adds acknowledged, deduplicated two-minute BM2 voltage recovery through
the existing offline History channel. A persistent UTC-bucket cursor avoids
requeueing overlapping monitor reads, mixed History records are sorted before
publication, and AWS accepts only `6–18 V`. Reconstructed timestamps are
identified as `bm2_ble_history`. Productive `pioneer` read-back physically
confirmed multiple batches and plausible `12.49–13.75 V` values.

### `C6-001-REV50-AWS` — Display-CAN IPC routing correction

REV50 corrects one receive-only dual-CAN routing condition from REV49. With a
Standard-CAN profile active, Display-CAN `0x603` remains local-only so it cannot
override the canonical Standard-CAN charging state. Display-CAN `0x604` now
continues through the normal Display-CAN decoder and publishes its passively
received IPC software-version tuple. VCU `0x700`/`0x606`, BDU `0x0AC`, CAN
listen-only mode and every REV49 board-network feature are unchanged.

The configuration-preserving N16 application is 1,994,848 bytes with SHA-256
`d304100bd3e76c2fd6f828a32bfedaa0c922749eb2f9a4c0c87681b0f9b99c83`.
The focused routing contract passes 6 tests and the N16 build uses 74,584 bytes
RAM (22.8%) and 1,913,438 bytes flash (36.5%).

### `C6-001-REV49-AWS` — consolidated N16 production candidate

REV49 consolidates the physically accepted REV47/REV48 board-network work into
the regular 16 MB C6 target. Its authenticated local WebUI can discover, assign,
persist and remove one BM2/BM6 12-V monitor. No monitor is preselected, BLE
capture remains idle until the owner assigns a device, and simulated tyre
pressures are excluded. The four tyre positions remain reserved but inactive
until real sensors are qualified. B.025 retains a separate one-time migration
image for its already accepted AEG monitor; after migration the assignment is
ordinary NVS state.

The same release adds receive-only decoding for the confirmed VCU and BDU
software versions and the IPC candidate established by the B.025 capture. The additive
`vehicle/*_software_version` strings are available in the authenticated local
UI, AWS and local-MQTT state envelopes, the responsive portal home page and the
encrypted MOT Display record. Standard-CAN `0x105` temperatures and active
diagnostic requests remain excluded.

The consolidated standard N16 build uses 74,584 bytes RAM (22.8%) and
1,913,448 bytes of its 5,242,880-byte application partition (36.5%). Its
configuration-preserving application is 1,994,848 bytes with SHA-256
`30578863e299dae9636586422beb6f76024c666dde7089c7be4190730ccb79a1`;
the factory image is 2,060,384 bytes with SHA-256
`93182eb245719cdf3dabc1b2f77a0f884ea3f9d8a32ef74a1c344d7bd4eeec35`.
The separate B.025 migration application is 1,995,104 bytes with SHA-256
`e89aec29f3887b1e617bbf6bbdf0d88e2563c06152cc4df4621f164b1292ebe0`.
Standard N16, B.025 migration, XIAO regression and all three MOT Display targets
compile successfully. The ECU software-version contract passes. The production
N16 binary contains `C6-001-REV49-AWS` and no simulated tyre-pressure fixture.
No image was flashed or deployed as part of this consolidation.

### `C6-001-REV47-AWS-BM2-B025` — B.025 production candidate

REV47 packages the physically accepted AEG BM2 board-network integration for
B.025. The target is bound to monitor `9C:1D:58:12:74:6E`, publishes a fresh
12-V value after adapter start, on driving/off/charging transitions and at least
every five minutes, and labels the cloud source `bm2_ble`. Its bounded local
two-minute monitor history remains available to the encrypted MOT Display
record; AWS stores the bounded live series rather than bulk raw history.

The production target deliberately omits all simulated tyre pressures. The
additive BLE/cloud fields remain compatible but invalid/absent until real TPMS
sensors are qualified. Fixed tyre values remain restricted to the explicit
`nanoesp32c6-n16-data-analysis-b025` test target.

The configuration-preserving application is 1,978,432 bytes with SHA-256
`e2e808cbad82a85cb492249ae1c3bc42c7b5b061688ec72112789e8ff2ad05aa`.
The separately packaged factory image is 2,043,968 bytes with SHA-256
`9fd68d4cd3acd73653551f1f3ce8a75e241144b49b3d9270fa2ce6b7f36bbfee`.
Build, embedded identity, fixed monitor address and simulated-TPMS absence checks
pass. The image was not flashed during packaging.

### `C6-001-REV46-AWS` — active N16 WebFlash release

REV46 is the current standard N16 build and carries the accepted additive MOT
Display configuration, completed-charge summary and journey-altitude records.
Existing BLE records remain compatible; display-only vehicle states remain
excluded from AWS and local MQTT.

The configuration-preserving N16 application is 1,933,232 bytes with SHA-256
`716429bc60d9a6321693bc12a03ad65d238cd9478e7106f436e76c14a6c14a1d`.
It is active through replacement-free Change Set
`n16-webflash-rev46-20261020`; the stack reached `UPDATE_COMPLETE`, Lambda is
active/successful and existing grants were not migrated.

### `C6-001-REV44-AWS` — active N16 WebFlash release

REV44 republishes only the retained `system/ip_address` topic when the active
WiFi address changes, with a bounded five-second retry after a failed publish.
This fixes a portal state that could retain the Home-WLAN address after the
adapter had already moved to a mobile hotspot. The complete retained birth
sequence remains once per boot, preserving the REV39 display/network stability
boundary. The BLE status packet already used the live address and is unchanged.

The configuration-preserving N16 application is 1,926,688 bytes with SHA-256
`baf1e448e7c37469e35ac2a1b2eb04416fbb6954d9d7511bf0e0611b35dafc5a`.
It is active in the controlled WebFlash catalog through replacement-free Change
Set `n16-webflash-rev44-20261014`. The stack reached `UPDATE_COMPLETE`; the
onboarding Lambda is active with successful update status and current error logs
are empty. XIAO remains on REV36 and existing grants were not migrated.

### `C6-001-REV43-AWS` — repository candidate

REV43 keeps the Display BLE `DrivingStatusV1` record byte-for-byte at 14 bytes
and uses the seven formerly reserved flag bits for compact gear, the two raw
light bits, the two raw Eco/Sport bits and one shared candidate-valid marker.
These Display-CAN candidates remain local
to the encrypted adapter/display link and are still excluded from AWS and local
MQTT. Older displays ignore the upper bits.

Matching display candidate `MOT-DISPLAY-1.2.0-RC4` renders those states in both
BLE and standalone modes. It also separates short status-page navigation from
the three-second pairing service gesture: a short tilt changes page after the
display returns to neutral, while only a continuously held three-second tilt
starts pairing confirmation. Twenty-eight focused contracts plus the N16 and
display builds pass. BLE backward compatibility, gear and Sport presentation
and status-page navigation passed physically on 2026-10-14. Follow-up testing
confirmed the first raw state matches the vehicle label `LICHT 0`; the second
state is unchanged across both higher switch positions, and Fernlicht changes
neither decoded bit. RC4 therefore labels only the observed raw states while
the missing higher-position and high-beam signals remain open. Detailed
warning-code interpretation also remains open;
no OTA or WebFlash catalog was changed.

### `C6-001-REV42-AWS` — physically accepted BLE candidate

REV42 first added gear, semantic light and Normal/Eco/Sport states to the six
then-free upper driving flags without changing the 14-byte record. Physical BLE
testing on 2026-10-14 confirmed backward compatibility with the older display,
the new functions after paired update, N/D/R and Sport presentation, distinct
warning codes and normal page navigation. The vehicle exposed two light bits in
combinations that did not support the provisional `Stand`/`Licht` semantics;
REV43 therefore supersedes that candidate with raw light-bit presentation and a
shared validity marker. REV42 was not promoted to OTA or WebFlash.

### `C6-001-REV41-AWS` — repository candidate

REV41 extends the encrypted local Display-CAN emergency-instrument record with
four `0x603` states: parking brake at Intel start bit 20, warning byte 3,
HBL/AH warning at bit 43 and yellow drivetrain warning at
bit 45. Display firmware `MOT-DISPLAY-1.1.0` renders a red `(P)`-style symbol
and replaces the lower informational lines with active yellow warning text.

This is a deliberate controlled break of the 12-byte Display 1.0 driving
record: the paired record is now 14 bytes. Both known adapters and both known
1.28-inch displays must therefore be updated together. The four states remain
local to the adapter/display BLE link and are absent from AWS and local-MQTT
payloads. Seventy-nine focused contracts and both N16/display builds pass.
The reviewed configuration-preserving N16 OTA application is 1,926,000 bytes with SHA-256
`6ddd205feb731650191f9818712762838f445771718af70743d078491667c59d`.
The Display 1.1.0 application is 856,224 bytes with SHA-256
`1e392f648ab8897fb9a577ecac2fa6a0e9a6ae310719a14648607866791dacab`.
The XIAO regression application is 1,493,808 bytes with SHA-256
`99d583b82a4ebf5d3d7b553d77366fbe37be62866ba31ce454c0785935e311f5`;
it remains without Display BLE.
The USB-connected N16 adapter and 1.28-inch display were updated together and
verified by the flash loader. The display layout marker was restored after the
USB upload and read back with its expected SHA-256. Display WebFlash factory and
marker-gated update catalogs are active on 1.1.0 through the replacement-free
Change Set `display-webflash-1-1-0-20261013`. The normal N16 WebFlash catalog
was promoted to REV41 through replacement-free Change Set
`n16-webflash-rev41-20261013`; the stack reached `UPDATE_COMPLETE`, Lambda is
active/successful and no grants were migrated. The controlled pair is installed and boot-verified;
the final vehicle warning-signal spot check is part of the pre-shipment
operational acceptance.

### `C6-001-REV40-AWS` — repository production candidate

REV40 promotes the accepted local Display BLE contract into the canonical N16
release identity. It adds the optional driving-status record with Display-CAN
speed and locally decoded left/right/hazard state. Indicator state is used only
by the encrypted local display service and is absent from AWS and local-MQTT
payload construction. The former `nanoesp32c6-n16-display-ble` environment is a
configuration compatibility alias for `nanoesp32c6-n16`, not a separate firmware stream.
The XIAO build remains without Display BLE.

The configuration-preserving N16 application is 1,925,648 bytes with SHA-256
`45e71f144abca73623398199637f9aa610ae8942fbf71c544bb125c676919e4c`.
The XIAO compatibility application is 1,493,696 bytes with SHA-256
`a2d358a2e6582ee64e602058fdec6d0bd8834b727f06f804fc56df1a98040971`.
Both builds, the compatibility alias, the Display 1.0.0 build and 68 focused
contracts pass. Catalog activation and physical installation remain separately
controlled release operations.

### `C6-001-REV39-AWS` — repository production candidate

REV39 promotes the physically validated PRE7 N16 service-coexistence work into
the canonical production build. `nanoesp32c6-n16` now includes the bonded,
read-only MOT Display BLE service and the bounded TLS ownership handoff between
AWS IoT, secure local MQTT and ABRP. Endpoint resolution remains on the Arduino
loop task; blocking cloud work remains on the dedicated worker. AWS yields only
after a stable, recently productive connection, reconnects after ABRP or local
MQTT releases TLS, and disabled ABRP cannot request a pause.

The exact N16 application is 1,924,800 bytes with SHA-256
`25de26cfff41fd0de3cb8e98a9163d4cc2513cca771aef5420727f3ccbd5c9f0`.
The XIAO compatibility application remains without Display BLE and is 1,493,488
bytes with SHA-256
`d41f76b3bc6eecad41d4eb79a675fac68239b4cef81717901d4f804f93bcb5ac`.
Both builds and 112 focused firmware/service/policy/backfill tests pass. Physical
PRE7 evidence covers the N16 implementation: ABRP returned HTTP 200, the local
MQTT burst completed and AWS reconnected stably after its policy correction.
REV38 remains the active controlled WebFlash release and rollback point; no
catalog object, grant or deployed firmware was changed by this promotion.

### `C6-001-REV38-AWS-DISPLAY-BLE-PRE7` — physically validated recovery candidate

PRE7 completes the display-build TLS ownership work started in PRE5/PRE6. AWS
now yields deliberately to bounded ABRP and secure-local-MQTT TLS windows and
reconnects after their TLS objects are released. On the physical Pioneer N16,
ABRP returned HTTP 200, the local-MQTT burst completed, AWS reconnected with
zero current failures, and free heap recovered to 118,364 bytes with an 88,052-
byte largest block. The connected MOT Display was previously measured at only
about 2.4 KiB additional heap and is not the cause of the original ABRP deferral.

The remaining AWS MQTT state `-3` was independently traced with an adapter-only
AWS IoT debug target to a missing authorization for
`mot/pioneer/charge/backfill/ack/v1`. Policy version 4 adds only
`iot:Subscribe` on that exact topic filter and `iot:Receive` on that exact topic.
After propagation, AWS IoT recorded successful subscriptions for charge,
journey and history acknowledgements, followed by successful heartbeat,
telemetry and MQTT ping traffic. The provisioning script and its contract test
now include all three acknowledgement paths so future device policies retain the
fix. Temporary adapter-specific debug logging and its IAM role were removed;
the diagnostic log group expires under its 30-day retention setting.

The exact PRE7 application is 1,924,848 bytes with SHA-256
`fc750606b085227691aa60ef7d4c43077efef713cd9c03ff03304db1b49b5d1f`.
It is installed on the Pioneer qualification adapter. Forty-seven focused AWS
policy/service-parity/local-MQTT tests pass. PRE7 remains a local candidate; no
controlled WebFlash release was changed. A follow-up account-wide audit then
added the same vehicle-bound Charge-ACK Subscribe/Receive pair to the other 25
regular bidirectional MOT device policies. Read-back confirms the exact pair on
all 26 such policies. The publish-only Node-RED and WiCAN Lite identities plus
the generic historical test policy remain unchanged.

### `C6-001-REV38-AWS-DISPLAY-BLE-PRE6` — local recovery candidate

PRE6 fixes the ABRP pause-state regression isolated during the 2026-10-12 PRE5
physical soak. In the display build, an elapsed ABRP cadence could request and
immediately release the cloud-worker TLS pause even while ABRP was disabled.
That repeatedly closed an otherwise successful AWS MQTT connection after about
100–300 ms (`MQTT_CONNECTION_LOST`, state `-3`). AWS-only testing reproduced
the failure with local MQTT disabled and ABRP configured off, while the serial
log exposed the repeated ABRP pause/release cycle.

The C6 ABRP adapter now exits before network preparation or pause arbitration
when ABRP is disabled or its credentials are incomplete. It also cancels a
pending display-build request exactly once if ABRP is disabled during a send.
The regression test asserts that this enabled check precedes every pause
request. The PRE6 display application builds at 1,923,760 bytes with SHA-256
`bc310e06643881a10503edbae0ce23d6ef64d4651ec8b7eec197bdd72d4c0768`;
all 68 focused display/service/MQTT/cadence tests pass. Physical AWS-only and
combined-service acceptance remain required before promotion.

### `C6-001-REV38-AWS-DISPLAY-BLE-PRE5` — local recovery candidate

PRE5 corrects the cloud-task and ABRP regression found during the 2026-10-12
Pioneer USB diagnosis. The failing PRE4 build invoked Arduino's hostname
resolver from the separate cloud worker; the decoded panic ended in lwIP
`udp_new_ip_type` with `Required to lock TCPIP core functionality`. PRE5 resolves
AWS, secure local MQTT and ABRP endpoints on the Arduino loop task, then gives
the worker a resolved-address TLS client that retains the original hostname for
SNI and certificate verification.

The display build also treats AWS, secure local MQTT and ABRP as serialized TLS
owners. Before an ABRP HTTPS task starts, the cloud worker closes both persistent
MQTT transports and acknowledges the pause. It reconnects them only after the
ABRP task has destroyed its HTTP/TLS objects. This retains the independent
service settings and credentials while preventing the measured overlapping-heap
condition. The canonical non-display N16 path keeps its established scheduling.

Live evidence preceding the correction showed that the connected display itself
cost only about 2.4 KiB. With local MQTT removed, ABRP immediately returned HTTP
200 with zero low-memory skips; the separate worker DNS call then reproduced a
panic reset. The PRE5 repository candidate builds at 1,923,696 bytes with SHA-256
`701b4dfa2991373d65bef4e22554021046578d138321898e5fd253bf00c608fd`.
The canonical N16 regression build also passes at 1,526,496 bytes. Sixty-eight
focused display/service/MQTT/cadence tests pass. Physical installation and a
combined AWS/local-MQTT/ABRP soak remain open; PRE5 is not a WebFlash release.

### `C6-001-REV38-AWS` — active N16 WebFlash release

REV38 adds the bounded N16 offline-charge journal from OFFLINE-ACT-001. A
completed charging session that experienced a connectivity gap is retained in
LittleFS and replayed as `charge/backfill/v1`; it is removed only after the
matching AWS acknowledgement. The journal holds at most 16 compact records and
is covered by the existing offline-cache setting and purge operation. AWS also
reconciles fully offline charging from reconnect SOC and odometer snapshots.

The initial release scope is `nanoesp32c6-n16`. XIAO and all other hardware
remain outside this REV38 release until separately approved. Physical smoke and
offline-charge replay acceptance remain open. The exact configuration-preserving
N16 application is 1,523,824 bytes with SHA-256
`c40a77ba5fc34c2425326dc500f6c3202104fd9bd90b0cfa117929afecb9eacf`.
Private AES256/versioned S3 read-back matched on object version
`f7wSa87gZALHAWwCPXJuNI3ezAsY6.8d`. Replacement-free Change Set
`webflash-rev38-20261004` updated only the existing Onboarding Lambda and its
exact-object IAM policy; the stack returned to `UPDATE_COMPLETE`. XIAO remains
on REV36. Existing REV37 grants were deliberately not migrated and therefore
fail closed until REV38 access is separately approved.

### `C6-001-REV37-AWS` — repository candidate

REV37 adds the N16 local journey recuperation peak from JNY-REGEN-PEAK-001. It
updates the peak only from fresh valid Standard-CAN vehicle power while movement
is confirmed and no plug/charging boundary is active. The non-decreasing whole-
watt value joins the existing journey checkpoint and bounded offline journal;
AWS prefers it over the lower-resolution observed telemetry peak for the same
journey. No high-frequency history is added. XIAO retains the shared firmware
line but its N16-only journey counter remains disabled.

The exact configuration-preserving N16 WebFlash application is 1,516,064 bytes
with SHA-256
`53e50d2aabf4c6c93467e73814641ec0be3e313a856a3f2b1dd59737da7eca0d`.
Private AES256/versioned S3 read-back matched on object version
`EankjqU6MxPeo.DkSM93fePAFqBzz0yM`. Reviewed replacement-free Change Set
`webflash-rev37-20261001` updated only the existing Lambda, its exact-object IAM
policy and dynamically referenced API integration; the stack returned to
`UPDATE_COMPLETE`. XIAO remains on REV36. Exactly four previously active N16
grants were atomically migrated from the REV36 identity to REV37 with their
existing expiries preserved and four audit events. All four read-only access
checks return the exact REV37 release, anonymous HTTP remains 401 and the recent
Lambda error log is clean. Physical installation remains open.

### `C6-001-REV36-AWS` — repository candidate

REV36 connects direct ABRP to the same adaptive scheduler introduced for AWS
and local MQTT. ABRP keeps its independent HTTPS/JSON protocol and 60-second
active base interval, but uses the 5-/10-minute parked steps and immediately
queues on scheduler events. The controlled Nano test of REV35 remains valid as
the MQTT-envelope/cadence baseline; REV36 adds only this ABRP scheduling slice.

The exact REV36 application artifacts are active in the controlled WebFlash
catalog for both `nanoesp32c6-n16` and `xiao-esp32c6` through replacement-free
Change Set `webflash-rev36-20260928`. N16 is 1,506,752 bytes with SHA-256
`b067438d46a8e4502065f22be25733bb57fbb90911f1876a4e8fb65f04bab71a`;
XIAO is 1,481,264 bytes with SHA-256
`aa8718e33763972c16282dfd401e26e28e7d1525237c89a9d636e638c0234ca3`.
Both S3 read-backs matched, the objects are AES256 encrypted and versioned, the
stack and Lambda are healthy, and anonymous firmware access remains HTTP 401.
Physical WebFlash installation of this exact release remains open.

### `C6-001-REV35-AWS` — repository candidate

REV35 extends `telemetry/state/v1` to secure local MQTT with no local scalar or
dual-publish mode. AWS and local MQTT now use independent configurable active
intervals (defaults 5 s and 60 s) plus one shared adaptive cadence: 30 s minimum
while charging, 5 minutes after 10 minutes parked and 10 minutes after 30
minutes parked. Motion, charge, plug, door, electronic-lock and entry into the
provisional absolute 12 kW peak band publish immediately; reconnect also sends
immediately. The first local connection removes retained telemetry scalars left
by older firmware and records completion. An envelope-aware ioBroker consumer
and physical cadence/migration testing remain release gates.

### `C6-001-REV34-AWS` — controlled AWS-envelope milestone

REV34 replaces the periodic C6 AWS scalar burst with one retained, versioned,
sub-4096-byte `telemetry/state/v1` envelope. AWS accepts both the new exact topic
and legacy scalar topics automatically and normalizes them behind the unchanged
State, History, WebSocket, notification and Vehicle API contracts. REV34 does
not dual-publish periodic telemetry; rollback uses the previous firmware. N16
and XIAO builds pass at 27.4%/18.2% and 83.0%/17.9% Flash/RAM respectively.
Backend deployment and synthetic productive-IoT coexistence acceptance passed
on 2026-09-26 with encrypted rollback artifacts. Controlled physical REV34
publication, reconnect and roaming measurement remain open.

### `C6-001-REV33-AWS` — repository candidate

REV33 starts JNY-OFFLINE-001. On N16, the existing offline-cache setting now
controls both the unchanged SOC/Speed History journal and a separate checksummed,
bounded completed-journey journal. A journey that experienced an Internet gap is
checkpointed, survives restart and is replayed on its own versioned MQTT path;
local deletion follows only a matching AWS acknowledgement. The compact record
contains UTC, odometer/SOC endpoints and energy totals but no GPS, route, WiFi or
IP data. The AWS repository path is fail-closed behind a global default-off
switch and has no vehicle allowlist. N16 builds at 27.4% flash and 18.1% RAM;
automated backend, isolation and firmware-contract tests pass. Physical outage,
reconnect and restart acceptance remains open.

### `C6-001-REV32-AWS` — repository candidate

REV32 adds the decoder-valid BMS SOC and cell-voltage values to C6 secure local
MQTT, matching the existing AWS topic contract. This includes the Pioneer V1
internal and display-correlated SOC candidates, V2 Standard-CAN SOC, pack
voltage and the provisional cell-voltage extrema and delta. Seventeen focused
BMS/local-MQTT tests pass. C6 N16 builds at 27.2% flash and 18.1% RAM; XIAO
compatibility builds at 82.8% flash and 17.9% RAM. The functionality was
physically accepted from the preceding build on 2026-09-21; installation and
confirmation of the correctly identified REV32 artifact remain open.

### `C6-001-REV31-AWS` — repository candidate

REV31 adds local altitude-filter diagnostics without publishing rejected data.
Runtime Diagnostics and serial output now show raw GNSS height/validity, the
current acceptance decision and reason, filter state, rejection count and last
accepted moving height. MQTT/AWS qualification remains unchanged. The exact N16
WebFlash application is 1,484,336 bytes with SHA-256
`3df6a9148bde70a7d1088e4fe44d3e35b501042319b95b44edd9d7585ad4a77a`.
S3 read-back reproduced that hash and confirmed AES256 encryption on object
version `u0YCc22.0cFUJZqxtVrpxPMRWPQHK0z8`. Reviewed Change Set
`webflash-rev31-20260918` updated only the existing Lambda, integration and IAM
role with `Replacement: False`; the stack is `UPDATE_COMPLETE` and Lambda is
`Active`/`Successful`. The four still-active N16 grants were atomically updated
to the exact REV31 identity with four audit events; the separately revoked grant
remains untouched. Anonymous firmware access returns HTTP 401. Local OTA and
diagnostic-field acceptance passed; physical WebFlash installation remains open.

### `C6-001-REV30-AWS` — repository candidate

REV30 discards Display-CAN `0x604 data[4] bit 4` as a plugged-state source on
every board. An unplugged B.031 live test reported the bit as set, disproving the
former interpretation. Standard-CAN V1/V2 remain the only authoritative plugged
sources. C6 drive diagnostics retain the raw bit solely as a clearly labelled
discarded candidate. C6 N16, XIAO and LilyGO A7670 AWS builds pass; physical
installation and release publication remain open.

### `C6-001-REV29-AWS`

REV29 makes the N16 onboard status LED unambiguous for remote support. An
incomplete onboarding state breathes white; configured WiFi that is currently
offline breathes magenta instead of the former yellow that multiple observers
perceived as green. Solid blue continues to mean WiFi without a connected cloud
service, solid green means AWS IoT connected, cyan means local MQTT only, green
with a blue component means AWS plus local MQTT, and breathing red remains the
Dual-CAN startup-error indication. XIAO remains excluded from the GPIO8 LED path.
Focused contracts pass, and N16 plus XIAO builds pass; XIAO uses 82.5 percent of
its application slot. The exact N16 WebFlash candidate is 1,479,632 bytes with
SHA-256 `3879d337c88eb18c6b958ede018ebdf4894bc40045ee901e3e1a5a2d505b98a4`.
Its private AES256-encrypted S3 object version is
`q4WkhrOFo22Br9lsIaNOmNTzOXnZSdNa`.
Reviewed Change Set `webflash-rev29-20260917` modified only the existing Lambda,
API integration and IAM role with `Replacement: False`; the stack returned to
`UPDATE_COMPLETE` and the Lambda is `Active`/`Successful`. The four previously
valid N16 users have audited 48-hour grants for the exact REV29 version/hash; the
older independently revoked grant remains revoked. Anonymous access remains HTTP
401. Physical REV29 acceptance passed on 2026-09-17: USB diagnosis left the
adapter stable, USB selection kept it online until the explicit flash start, the
complete write restarted it into normal network operation, and the white
incomplete-onboarding plus magenta WiFi-offline LED indications were confirmed.

### `C6-001-REV28-AWS`

REV28 adds backward-compatible, read-only USB support diagnostics. The new
`support status` command reports firmware/device identity, uptime and reset
reason, heap watermarks, WiFi link and disconnect state, AWS/TLS status,
offline-cache counters, clock validity and CAN1/CAN2 frame health without
exposing credentials. `wifi status` additionally identifies the configured home
and mobile SSIDs after serial-safe normalization. The portal continues to issue
the established `profiles`, `wifi status`, `aws status` and `cache status`
commands after the new command, so adapters still running older firmware remain
diagnosable during rollout. Repository builds and automated contracts pass.
Physical diagnosis acceptance passed without resetting the adapter. Two complete
WebFlash recovery runs passed with the explicit DTR/RTS reset pulse returning the
adapter to normal operation. The exact 1,479,584-byte N16 application with
SHA-256 `1f7e1432ba154cbccf0f0ddfab110034ddb72169395886d1247979e20c933dd4`
is active in the controlled WebFlash catalog through replacement-free Change Set
`webflash-rev28-20260917`. Its private AES256-encrypted S3 object version is
`1fsXBRMpBZCqLif4PY6TIc_5M3mLMfCV`. The four previously valid N16 users were
granted the exact REV28 release for 48 hours; an older independently revoked
grant remains revoked.

### `C6-001-REV27-AWS`

REV27 adds the field-derived Display-CAN `0x601` access decoder. Byte 3 reports
the electronic central-lock state (`0x01` locked, `0x02` unlocked), while bit 7
of byte 0 reports the observed door-open state. Because tests showed that the
lock byte can remain stale during charging and after unplugging, firmware emits
a separate validity topic and requires a later electronic transition before the
lock state becomes valid again. Mechanical key operation remains outside the
confirmed signal boundary. C6 N16 and both maintained LilyGO AWS builds pass;
Physical firmware, AWS publication, the charging-uncertain presentation and live
language switching are field-accepted. The exact 1,477,344-byte N16 application
with SHA-256
`993b32c65904db00eda65166c58cea9577355baebde693db89ef9e5dde0bee4c` is active
in the controlled WebFlash catalog through replacement-free Change Set
`webflash-rev27-20260916`. Its private AES256-encrypted S3 object version is
`TBtGb9yKfGEiNncJIfPETi4O9ibPsQ.w`. The three existing N16 pilot grants were
atomically renewed for REV27 with unchanged expirations and successful audit
events. ACCESS-001 is complete.

### `C6-001-REV26-AWS`

REV26 closes the cold-start exception found when leaving the garage on REV25.
The first moving altitude after boot is now provisional and never published. A
second point at least 10 m away must pass the same distance-relative height check
before becoming the accepted anchor. Failed qualification restarts from the
newer provisional point without sending it, so a degraded initial fix cannot
poison the filter. The parallel C6 status-LED work remains intact.
Physical N16 acceptance passed on 2026-09-16: a short drive established valid
height, and subsequent waiting inside the garage produced no drifting replacement
value. The onboard GPIO8 RGB LED was also accepted on the physical N16 for boot,
WiFi, AWS IoT and local MQTT states. Its red Dual-CAN startup-error indication is
covered by source/build contracts but was not destructively provoked during the
field test.

The exact N16 application from commit `b427650` was activated in the controlled
WebFlash catalog through replacement-free Change Set
`webflash-rev26-20260916`. The private AES256-encrypted, versioned object is
1,476,224 bytes with SHA-256
`597c00565204d0531ec8b46d676071f3dc4dab1b4949a6ebe98fdcfaed0882d0`.
All three previously active N16 pilot grants were explicitly and atomically
renewed for the REV26 identity while retaining their existing expirations; each
renewal has a successful audit record. The XIAO catalog entry remains on REV21.

### `C6-001-REV25-AWS`

REV25 addresses the remaining height drop while rolling into the garage. It
requires at least six satellites and retains REV24's CAN-motion gate. After the
first moving anchor, height is published only after at least 10 m horizontal
movement and when the height change remains within 10 m plus 50 percent of that
distance. Rejected measurements do not advance the anchor, preventing degraded
indoor fixes from ratcheting the accepted height downward.

### `C6-001-REV24-AWS`

REV24 increases the socket inactivity timeout only for an authenticated,
same-origin local OTA upload from the ESP32 framework default of 5 seconds to
30 seconds. This tolerates transient packet loss and retransmission on weak WiFi
without changing Home/Mobile/AP selection, ordinary WebUI timeouts or image
validation. An actual connection loss still requires restarting the upload.

### `C6-001-REV23-AWS`

REV23 corrects an over-restrictive REV22 altitude gate. The first REV22 road test
recorded Display-CAN speeds up to 38 km/h and later 12 satellites but published
no height. REV23 keeps the decisive fresh CAN-motion requirement that suppresses
stationary garage drift, while restoring REV21's proven four-satellite and HDOP
5.0 GNSS thresholds. Invalid or stationary height remains omitted without a
separate validity topic.

### `C6-001-REV22-AWS`

REV22 closes the remaining indoor-altitude path observed with REV21. Satellite
count and HDOP must now be fresh as well as position and altitude, the height
gate requires at least six satellites and HDOP no greater than 2.5, and C6 plus
LilyGO publish height only with fresh Display-CAN motion above 1 km/h. Invalid or
stationary height is omitted; no separate validity topic is introduced.
The focused altitude contract and the N16, XIAO, T-A7670X and
T-SIM7670G-S3 AWS build gates pass. Physical road-to-garage acceptance remains
open.

### `C6-001-REV21-AWS`

REV21 hardens the REV20 altitude publisher after an indoor field observation.
A general fresh location fix is no longer sufficient for height: location and
altitude must both be at most five seconds old, at least four satellites must be
reported and HDOP must be no greater than 5.0. When that separate quality gate
fails, C6 and LilyGO omit `location/altitude_m` instead of publishing a drifting
indoor value. GPS diagnostics expose `altitudeValid` and `altitudeAgeMs`.

The immutable N16 and XIAO application images are active in the controlled
WebFlash catalog. Change Set `webflash-rev21-20260915` updated only the existing
Lambda environment, its exact S3 object permissions and the dependent API
integration, all without replacement. The stack returned to `UPDATE_COMPLETE`;
the Lambda is `Active`/`Successful` and both private artifacts are AES256
encrypted and versioned. Existing user grants remain release-bound and therefore
must be explicitly issued or renewed for REV21.

### `C6-001-REV20-AWS`

REV20 publishes raw valid-fix GPS altitude as `location/altitude_m` through MOT
Cloud/AWS and the optional secure local MQTT service. Physical C6 testing
confirmed plausible outdoor altitude on both transports. The N16 and XIAO build
gates remain part of the release validation; WROOM remains outside this release
boundary because its existing image exceeds its OTA slot.

REV20 includes the now accepted REV19 Standard-CAN V2 plug and charging-state
decoder described below.

### `C6-001-REV19-AWS`

REV19 separates the newly verified Standard-CAN V2 charging-state decoder from
the previously accepted REV18 release identity. On the tested newer-generation
large-battery vehicle, Standard-CAN `0x60D` byte 1 bit 3 identifies a connected
charge cable, while `0x610` byte 0 distinguishes unplugged (`0x01`), plugged and
idle (`0x05`) and actively charging (`0x02`). Pack voltage, current and derived
power remained plausible during controlled 6 A and 8 A charging tests, and both
CAN channels remained error-free.

The plug and active-charging portion is field-accepted after the original
large-battery test and a subsequent V2 confirmation. This does not claim that
traction and regeneration have been validated on every newer-generation
battery/BMS variant.
>
> **Targets:** nanoESP32-C6-N16 and Seeed XIAO ESP32-C6

This page summarizes the operational C6 revision sequence beginning with the
first XIAO-capable `C6-001-AWS` pilot. Some intermediate field revisions were
built and validated between consolidated repository commits; the entries below
therefore describe their functional boundary rather than claiming one Git commit
per revision.

## Revision history

### `C6-001-AWS` / `C6-001-REV1-AWS`

- first shared N16/XIAO ESP32-C6 firmware line;
- two passive 500 kbit/s TWAI/CAN inputs with independent decoder profiles;
- Display-CAN, Pioneer Standard-CAN V1 and provisional V2 profiles;
- WiFi/AWS telemetry, GPS, CAN scan and bounded drive capture;
- separate 16 MB N16 and 4 MB XIAO partition/pin profiles.

### `C6-001-REV2-AWS`

- protected setup/fallback access point and authenticated local WebUI;
- configuration backup/restore and factory reset;
- local OTA, failed-image recovery and physical USB administrator recovery;
- cooperative WiFi/CAN/GPS/AWS runtime hardening.

### `C6-001-REV3-AWS`

- expanded WiFi/AWS/TLS, reset, heap and disconnect diagnostics;
- weak-link and mesh/BSSID observation support;
- diagnostic field revision; no intended telemetry-contract break.

### `C6-001-REV4-AWS`

- ABRP TLS object lifetime and heap-leak correction;
- ABRP memory gates and asynchronous/manual status controls;
- associated Home WiFi is no longer abandoned only because of weak RSSI;
- bounded Home/Mobile/AP recovery retained.

### `C6-001-REV5-AWS`

- restored unconditional Home-WiFi priority when the configured Home SSID is
  visible;
- automatic Mobile-to-Home return without depending on an RSSI threshold;
- AWS, ABRP, Dual-CAN and GPS coexistence field-validated on N16.

### `C6-001-REV6-AWS`

- persistent GPS enable/disable control in Configuration and onboarding;
- explicit `GPS_DISABLED` diagnostics and backup/restore support;
- service and Standard-CAN plausibility hardening.

### `C6-001-REV7-AWS`

- receive-only/listen-only CAN contract aligned across maintained adapters;
- optional offline SOC/speed History cache and acknowledged AWS backfill;
- N16 cache limit 256 KiB, XIAO cache limit 128 KiB;
- no GPS/location storage in the offline cache.

### `C6-001-REV8-AWS`

- Standard-CAN V1/V2 becomes authoritative for plug and charging state;
- Display-CAN charging frames `0x603` and `0x604` are ignored whenever a
  Standard-CAN profile is configured;
- prevents false journey completion from conflicting Display-CAN charge data.

### `C6-001-REV9-AWS`

- guided local onboarding refined into a persistent seven-step flow;
- first setup separated from WiFi, CAN and optional-service configuration;
- protected device AP retained until onboarding completes;
- configuration-preserving migration for already deployed adapters.

### `C6-001-REV10-AWS`

- Standard-CAN V2 decoding expanded for pack voltage, cell extrema, SOC, SOH,
  current and vehicle power;
- MOT Cloud and ABRP can be controlled independently without deleting AWS
  credentials;
- ABRP credential deletion and additional AWS/TLS diagnostics;
- charging/status freshness and floating-point SOC handling corrected.

### `C6-001-REV11-AWS`

- N16 RAM-only journey-energy accumulator;
- separate drawn and regenerated Wh counters with stable journey identity;
- checkpoints at journey start, every 60 seconds and at stop/charge boundaries;
- backend can label journey email as `Firmware-Zähler`, with telemetry fallback;
- intentionally disabled on XIAO.

### `C6-001-REV12-AWS` — withdrawn

- first pre-write OTA chip/flash compatibility guard;
- rejected images safely, but used the wrong ESP32-C6 compile-target macro and
  therefore also rejected a matching N16 image;
- requires one-time USB update to REV13 when REV12 is already installed.

### `C6-001-REV13-AWS`

- corrected ESP32-C6 target detection;
- validates Espressif image magic, chip family and declared physical flash size
  before opening the OTA partition;
- physical positive test: matching N16 image accepted;
- physical negative tests: XIAO image rejected for 4/16 MB mismatch and LilyGO
  image rejected for ESP32/ESP32-C6 mismatch;
- failed validation leaves the running firmware unchanged.

### `C6-001-REV15-AWS`

- adds Pioneer-only `0x48D` decoding as the optional
  `bms/soc_internal` and `bms/soc_display` topics;
- keeps `display/soc` as the canonical product SOC and never substitutes either
  Pioneer diagnostic value;
- publishes the independent V2 `0x1B1` values as `bms/standard_soc` and
  `bms/soh_percent` when that profile receives them;
- leaves all optional SOC/SOH values absent when their profile-specific frame is
  unavailable.

### `C6-001-REV17-AWS`

- publishes the configured CAN1 and CAN2 decoder keys as retained AWS birth
  state alongside the firmware version;
- seals and prioritizes the final N16 journey-energy checkpoint immediately when
  fresh Standard-CAN plug or charging state becomes active;
- treats `Speed = 0` only as a stop candidate and seals the counter after ten
  continuous stopped minutes, not on the first zero sample;
- preserves a sealed counter until its final MQTT triplet is accepted before a
  later movement starts a new counter identity;
- leaves the XIAO journey-counter boundary unchanged and disabled.

REV16 was an internal, unpublished journey-fix worktree state. Its revision
counter had been raised while the embedded runtime release string still reported
REV15, so it was deliberately never packaged or activated for WebFlash. REV17 is
the first immutable release containing both that journey fix and the CAN-profile
telemetry.

### `C6-001-REV18-AWS`

- publishes the compile-time hardware identifier as retained AWS birth state at
  `system/board`;
- renames the V1 stable decoder key to
  `standard-can-v1-pioneer-gen1-midrange` and its local UI label to
  `Standard-CAN V1 - Pioneer / Gen1 Mid-Range`;
- preserves numeric decoder profile value `2` and accepts the former
  `standard-can-v1-pioneer` command alias, so stored configuration and service
  workflows remain compatible.

### `C6-001-REV14-AWS`

- publishes `journey/energy_counter_id` as a valid JSON string;
- enables the journey backend to combine the ID with drawn/regenerated Wh values
  instead of falling back to the telemetry estimate;
- keeps the N16 RAM-only journey counter and REV13 OTA compatibility guard
  otherwise unchanged.

## XIAO feature boundary

### Not supported on XIAO

- **Firmware journey-energy counter (REV11+):** the RAM Wh accumulator and its
  `journey/energy_*` checkpoints are N16-only. XIAO journey emails continue to use
  the compatible backend `Telemetrie-Schätzung` path.
- **N16 firmware images:** REV18 deliberately rejects a 16 MB N16 OTA image on a
  4 MB XIAO. XIAO requires the `xiao-esp32c6` image.

### Supported with a reduced limit

- **Offline History cache:** supported, but capped at 128 KiB instead of the
  N16's 256 KiB because XIAO has only 4 MB flash.
- **Firmware growth:** the XIAO image must remain below 85% of one OTA application
slot. REV18 remains subject to the 85% gate, so additional N16 features are not automatically
  enabled on XIAO.

### Still supported in the current XIAO image

- passive Dual-CAN and Display/V1/V2 decoder selection;
- GPS, Home/Mobile WiFi fallback and protected local AP;
- AWS IoT telemetry, ABRP and optional offline History backfill;
- authenticated WebUI, guided onboarding, backup/restore and factory reset;
- local OTA with the REV13+ chip/flash compatibility validation.

XIAO remains a supported compatibility target, but it does not have the same
extended vehicle Dual-CAN/AWS field qualification as the N16 production pilot.
