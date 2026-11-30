# MOT-LITE-WICAN-001 — MOT Lite for WiCAN

> **Status:** Active — REV14 is the maintained WiCAN Lite revision; production backend and physical acceptance remain open
>
> **Started:** 2026-09-20

## Objective

Deliver one deliberately small, independent firmware image for the original
MeatPi WiCAN with ESP32-C3 and 4 MB flash. The product name is **MOT Lite**; its
optional direct ABRP integration is **MOT ABRP Lite**.

## REV13 envelope and adaptive-cadence work package — 2026-09-26

REV13 is the WiCAN counterpart to TEL-ENV-001. Its target is one retained AWS
`telemetry/state/v1` message instead of the periodic scalar burst, with no
device-side scalar fallback. MOT ABRP Lite retains the official ABRP HTTPS
format, but shares the same scheduler.

WiCAN has no Display-CAN speed, so activity is inferred only while the fresh
absolute vehicle-power value is at least 200 W. Charging has priority once
traction power is inactive. The scheduler uses the configured 5-second AWS base
and the fixed 60-second ABRP base, at least 30 seconds while charging, five
minutes after ten minutes inactive and ten minutes after thirty minutes.
Power-activity, plug/charge, 12-V undervoltage and entry into the provisional
absolute 12 kW peak band trigger immediate publication.

Repository implementation has started:

- AWS periodic values are serialized into one bounded version-1 envelope;
- AWS and ABRP Lite consume one WiCAN-specific cadence state machine;
- diagnostics expose cadence and effective interval;
- Foundation and Notification envelope allowlists now include
  `system/supply_voltage` and `system/supply_undervoltage`.

The first repository qualification passes: the combined focused C6/WiCAN/backend
suite has 129 passing tests. `wican-lite-esp32c3` builds at 73.9% application
flash (1,316,973 of 1,781,760 bytes), 13.0% static RAM and leaves 464,787 bytes
in its OTA slot. The generated 1,365,376-byte `firmware.bin` has SHA-256
`989c5407748ebc36bc19e283d4ef47d7afdede88062d51ebca1148ff84745a56`.

The backend allowlist was deployed code-only on 2026-09-26 to
`mot-dev-state-ingest` and `mot-dev-notifications`. Their previous ZIPs are
AES256-encrypted, versioned rollback objects under
`wican-env-001/rollback/20260926/`. The first smoke run exposed that the
Notification role's existing SessionTable statement lacked `UpdateItem`; the
repository template and exact inline policy were corrected, with the previous
policy stored as another encrypted/versioned rollback object. After refreshing
the Lambda execution environment, the isolated production smoke envelope stored
both 12-V values through State Ingest and normalized both through Notification
with zero deliveries. Test State and Session rows were deleted and both Lambda
error-log checks were empty.

Remaining release gates are physical REV13 envelope/cadence testing and
measurement of the repeated ABRP pause/AWS reconnect path, which may dominate
roaming overhead. No physical flash is authorized by this backend rollout.

The adapter reads the Microlino Pioneer/Gen1 Standard CAN passively at 500 kbit/s
and exposes only evidence-backed telemetry. It is not a WiCAN Pro target and is
not an OBD scanner, diagnostic requester, CAN bridge or vehicle-control device.

## Non-negotiable safety boundary

- TWAI is installed only as `TWAI_MODE_LISTEN_ONLY`.
- The application contains no CAN transmit call, transmit queue, OBD PID scan,
  diagnostic request, ISO-TP request, wake-up frame or remote command path.
- Only standard 11-bit receive frames `0x18D`, `0x48D` and `0x4AD` are consumed.
- `0x18D` and `0x48D` use the confirmed Pioneer/Gen1 interpretation.
- `0x4AD` remains explicitly provisional and is never presented as complete
  pack-cell telemetry.
- Software listen-only prevents intentional TWAI transmission but does not make
  the WiCAN transceiver physically receive-only. The populated ESP32 TX path to
  the transceiver remains an electrical path and is not a hardware safety
  barrier.

## Product scope

The single image provides WiFi plus two independently configurable services:

1. **MOT ABRP Lite** sends only values actually available from Standard CAN:
   display-correlated SOC, vehicle power and charging state. It never invents or
   sends speed or position; the smartphone application supplies those values.
2. **MOT Cloud** publishes only values actually decoded from Standard CAN:
   profile-specific SOC, pack voltage/current/power, vehicle power and flow,
   provisional cell extrema, plug/charge state, V1 internal SOC and V2 SoH,
   plus normal heartbeat/online state. It does not invent speed or location.

ABRP and MOT Cloud default off, retain separate credentials/settings and may be
enabled independently. One shared TLS arbiter permits at most one handshake or
HTTPS operation at a time; CAN reception remains cooperative during network
backoff. No productive AWS resource, policy, allowlist or deployment belongs to
this sprint without a separate explicit instruction.

## Confirmed upstream boundary

The official `meatpiHQ/wican-fw` revision inspected for this sprint is
`31803f9b26cf155f0ef91c2ee4197ef4316fc361`.

- Upstream identifies the original WiCAN as ESP32-C3 and configures 4 MB flash.
- Original WiCAN GPIOs are CAN TX GPIO0, CAN RX GPIO3 and transceiver standby
  GPIO6; the Pro branch uses a different chip/pin set and is excluded.
- The upstream 4 MB table retains two 1,740 KiB OTA application slots and a
  300 KiB filesystem. MOT Lite adopts the same flash geometry unless physical
  read-back of the target proves a different installed table.
- Upstream WiCAN firmware is GPL-3.0-or-later. MOT Lite does not copy its
  application sources. Hardware facts and published pin/partition information
  are recorded as compatibility evidence; MOT code remains in the repository's
  existing source line. Any future source reuse from WiCAN must trigger an
  explicit repository-level licensing decision before distribution.
- The currently published schematic in the upstream tree is for WiCAN Pro, not
  proof of the original WiCAN electrical receive-only topology. Exact original
  board revision therefore remains a physical gate.

## Porting strategy

Create `firmware/wican-lite/` as its own PlatformIO application and environment.
Do not add ESP32-C3 conditionals to `firmware/esp32-c6/` and do not reuse C6
board naming. Reuse only focused MOT components whose contracts already match:

- canonical telemetry structures;
- Pioneer Standard-CAN decoder and its plausibility limits;
- AWS IoT client and existing topic names;
- ABRP transport mechanics after adding a Lite payload policy;
- device identity/version helpers.

WiCAN-specific code owns the C3 pin map, single legacy TWAI controller, WiFi/NVS
settings, service arbitration and 4 MB partition table. The first slice is
serial-configured and intentionally omits the large C6 WebUI, GPS, Display CAN,
offline cache, journey counter and diagnostic tooling.

## Delivery sequence

1. Freeze this scope, source evidence, license boundary and physical gates.
2. Add the independent `wican-lite` PlatformIO environment and WiCAN-compatible
   two-slot partition table.
3. Add receive-only single-CAN startup plus the three-frame allowlist and shared
   Pioneer decoder.
4. Add persistent WiFi, ABRP Lite and MOT Cloud controls with secret-preserving
   serial configuration.
5. Add a common TLS-operation arbiter and prove ABRP/AWS cannot start competing
   handshakes.
6. Add source-contract tests that reject CAN TX/diagnostic/wake paths, non-Lite
   ABRP fields and accidental C6 integration.
7. Produce a clean build with exact firmware/slot/RAM numbers and retain a
   practical application-slot reserve.
8. Before any flash, identify the concrete adapter/hardware revision, read and
   save the complete original flash, verify its partition table and obtain the
   maintainer's explicit physical-flash approval.

## Acceptance gates

- only one `wican-lite` ESP32-C3/4-MB environment exists;
- both OTA slots remain present and the application has a documented reserve;
- build output records flash, static RAM and available heap evidence;
- TWAI starts only in listen-only mode with TX queue length zero;
- no application source contains `twai_transmit`, OBD/UDS/ISO-TP request logic or
  CAN wake-frame construction;
- decoder tests cover confirmed `0x18D`, confirmed `0x48D`, rejected implausible
  samples and provisional `0x4AD` labelling;
- ABRP payload tests prove the absence of `speed`, `lat` and `lon`;
- MOT Cloud publishes decoder-backed BMS values without speed, odometer,
  location or temperature topics;
- ABRP and AWS runtime toggles work independently and share the TLS gate;
- no productive AWS mutation occurs;
- original firmware backup and physical board identity are recorded before the
  first write; flashing requires a fresh explicit approval.

## Physical gate

Repository work may proceed without hardware. The sprint must stop before the
first erase or write and ask the maintainer for the concrete WiCAN device and the
hardware version printed on it. The complete original 4 MB flash must then be
read twice, hashes compared, and the backup stored outside the repository before
any MOT Lite image is written.

## Repository evidence — 2026-09-20

The final USB-CDC-enabled `wican-lite-esp32c3` build completed with pinned pioarduino
55.03.38-1 / Arduino ESP32 3.3.8 / ESP-IDF 5.5.4 tooling:

- application usage: 1,180,713 of 1,781,760 bytes (66.3%);
- application reserve: 601,047 bytes (33.7%);
- generated `firmware.bin`: 1,217,136 bytes, SHA-256
  `35f1ed841b5b241b27f8121aa9c8dfdc2f4b1b2cf369fa24afe1ec9ee2f9455f`;
- static RAM report: 38,932 of 327,680 bytes (11.9%);
- detailed linked DRAM footprint: 103,669 of 321,296 bytes (32.27%), including
  64,740 bytes of executable text placed in DRAM;
- both 1,740-KiB OTA slots and the 300-KiB LittleFS partition remain present;
- six focused source/partition/service contract tests pass; 37 related
  listen-only, decoder and C6-service regression contracts also pass;
- the existing `xiao-esp32c6` build still succeeds after the optional shared
  AWS-client minimal-Birth switch was added; existing clients retain full Birth
  metadata unless they explicitly opt in.

These figures alone are compile and source-contract evidence; the separate
physical record below establishes only the explicitly observed hardware facts.

## First physical flash and boot — 2026-09-20

The connected original WiCAN identified through Espressif ROM as ESP32-C3 QFN32
revision 0.4 with embedded 4 MB XMC flash, 40 MHz crystal and native
USB-Serial/JTAG. At the maintainer's explicit direction, the existing original
image and configuration were not backed up because an independent original image
already exists and the old configuration is no longer required. The complete
flash was erased before installation.

Bootloader, dual-OTA partition table, OTA selection data and the application were
written over native USB and each esptool write passed its hash verification. The
first image exposed only the ROM USB interface because Arduino USB CDC was not
enabled. The repository profile was corrected with `ARDUINO_USB_MODE=1` and
`ARDUINO_USB_CDC_ON_BOOT=1`, rebuilt and reflashed successfully.

After removing the download-mode bridge and cold reconnecting, the normal
application answered `status` over USB CDC as `MOT-LITE-WICAN-001-REV1` with
202,552 bytes free heap, WiFi disconnected, both optional services disabled and
CAN receive/errors at `0/0`. Zero received frames are expected without vehicle
CAN attached. This proves chip/flash compatibility, normal boot, serial recovery,
listen-only controller startup and clean disabled-service defaults. It does not
yet prove reception on the Microlino bus, TLS coexistence under live credentials
or OTA rollback. No productive AWS resource had been changed at this stage.

## First WiFi and MOT Cloud acceptance — 2026-09-20

The maintainer configured WiFi through the physical USB console and enabled MOT
Cloud. A first attempt used the wrong field separator and remained disconnected;
the documented literal `|` separator corrected the stored credentials. Runtime
then reported `wifi=connected`, about 197.5 KiB free heap and zero CAN errors.

With explicit productive-AWS authorization, the adapter received the new,
unassigned identities:

- Thing: `mot-esp32c3-d629c4`;
- vehicle namespace: `mot-lite-c429d6`;
- board attribute: `wican-lite`;
- region/account: `eu-north-1` / `002581114110`;
- one active, exclusive device certificate;
- one per-device policy limited to Connect as the exact Thing and telemetry under
  `mot/mot-lite-c429d6/*`.

The existing bootstrap and credential-upload tools now accept the explicit
`wican-lite` board/environment pair. Credential files remain ignored under the
existing protected local directories. The 300-KiB LittleFS image was written at
`0x383000` with esptool hash verification; application, NVS and OTA slots were
not rewritten by that step.

After reboot the adapter reported `wifi=connected`, `AWS: connected`,
`credentials=yes`, two successful publishes, no TLS error, 142,564 bytes free
heap and zero CAN errors. Server-side read-back confirmed the exclusive Thing
principal plus exactly `status/online` and `system/heartbeat` in VehicleState for
`mot-lite-c429d6`. There is no VehicleOwnership item and no existing onboarding
claim for this identity, so it is ready for the maintainer to issue and consume a
claim through the existing portal administration flow. No CAN-derived telemetry,
ABRP request or OTA rollback is yet physically accepted.

The maintainer completed the portal claim before the first vehicle-CAN check.
Subsequent privacy-safe read-back confirmed one canonical `ACTIVE` ownership item
and exactly one `ACTIVE` user access item with role `OWNER` for
`mot-lite-c429d6`; no user identifier was included in the evidence output.

The first generic bootstrap policy also contained the established C6 command,
configuration and Backfill-ACK Subscribe/Receive paths. MOT Lite neither uses nor
permits those paths. The provisioning tool now emits a dedicated publish-only
policy for `wican-lite`; effective policy version 2 contains exactly
`iot:Connect`, `iot:Publish` and `iot:RetainPublish`, and the superseded broader
version was deleted. The adapter remained connected after the restriction with
seven successful publishes, no TLS error, 142,644 bytes free heap and zero CAN
errors.

## First Microlino Standard-CAN acceptance — 2026-09-20

The WiCAN was connected to the Microlino Standard-CAN port and published the
allowlisted Pioneer decoder output through its restricted production identity.
Two consecutive server-side reads approximately ten seconds apart confirmed
continuing updates rather than a retained single sample. At 15:02 CEST the state
contained:

- `bms/soc_display=100` from confirmed Pioneer `0x48D data[7]`;
- `bms/vehicle_power_w=176` from confirmed `0x18D` current/voltage decoding;
- `charging/plugged=false` and `charging/is_charging=false`;
- `status/online=true` and a continuing `system/heartbeat`;
- WiFi RSSI `-66 dBm`, runtime free heap 142,708 bytes and no observed TLS error.

No speed, position, diagnostic request or CAN-originating control path was added
or published. The direct USB CAN error counter was not available while the unit
was powered in the vehicle; the last bench observation before installation was
zero. A future USB-assisted vehicle run should confirm the physical receive/error
counters directly. ABRP and OTA rollback remain untested.

## Passive road-test diagnostics and bounded AWS history — 2026-09-20

The maintainer explicitly authorized a diagnostic firmware update and productive
AWS history activation. The firmware now offers `can monitor on` / `off`; it is
off after boot, prints at most one received frame per allowlisted ID per second,
annotates `0x18D data[6]`, and retains `TWAI_MODE_LISTEN_ONLY` with a zero-length
transmit queue. The application write completed with esptool hash verification
and preserved NVS and LittleFS. Sixteen focused Lite/BMS contracts and the build
passed. A short road test completed with continued cloud connectivity. The plug
value remained false, so no decoder expansion was made without the requested raw
before/after evidence.

The first CloudFormation proposal was rejected before execution because review
showed unrelated Backfill removals and Cognito modification. Its replacement,
`mot-lite-history-20260920-v2`, explicitly preserved every other stack parameter.
The reviewed plan modified only `StateIngestFunction` environment configuration
and reapplied its dependent IoT rule without replacement. Stack `mot-aws-3-1`
reached `UPDATE_COMPLETE`. Effective configuration now:

- includes `mot-lite-c429d6` in the normal 31-day History allowlist;
- includes only that additional vehicle in diagnostic capture;
- bounds its diagnostic capture to epoch `1790085305`, 48 hours after activation;
- preserves expired per-vehicle deadlines for `pioneer` and `xrpioneer2`, so
  neither earlier capture was reactivated.

The Lambda is `Active` with `LastUpdateStatus=Successful`. No first row was
expected immediately: the adapter's last CAN telemetry preceded deployment and
the adapter was no longer publishing CAN values. Normal History will initially
retain the existing charging/plug signals; the 48-hour diagnostic table captures
the Lite-specific `bms/soc_display` and `bms/vehicle_power_w` values at incoming
cadence during the next powered run.

## REV2 structured V1 diagnostics

The Lite CAN path was re-audited against the shared Pioneer V1 decoder. It calls
the same `decoderStandardCanV1PioneerHandleFrame()` as the maintained firmware
line and contains no separate current scale, voltage rule or plug-state
interpretation. `0x18D`, `0x48D` and `0x4AD` therefore produce the full shared
local telemetry set; only four selected values cross the deliberately minimal
MOT Cloud contract.

`MOT-LITE-WICAN-001-REV2` adds the USB command `can diag`. Its bounded one-shot
output separates total reception, driver errors, invalid frame formats,
non-allowlisted traffic, per-ID counts/age/raw payload, validity and rejection
counters, every local V1 result and the local-versus-cloud topic boundary. The
existing monitor now annotates decoded results for all three allowlisted IDs at
the unchanged maximum of one line per ID per second. TWAI remains listen-only,
the transmit queue remains zero and neither diagnostic adds CAN transmission or
new AWS publication.

The REV2 release build succeeds with 39,012 bytes static RAM (11.9%) and
1,183,411 of 1,781,760 application bytes (66.4%). The generated 1,220,048-byte
application image has SHA-256
`2e2050b5846d9a8d6f85558189eb3a76d8373ae936eb992b1c5a3dd197b802e9` and
contains both the declared REV2 identity and the structured diagnostic command.
Twenty focused Lite, BMS and CAN listen-only contracts pass. Physical
installation and the structured vehicle-state sequence remain open.

REV2 was then written application-only at `0x10000` to the previously accepted
ESP32-C3 revision 0.4 / 4 MB XMC WiCAN. Esptool verified the written image hash
and reset the adapter. USB reported the embedded `MOT-LITE-WICAN-001-REV2`
identity, 189,440 bytes free heap, zero CAN receive/errors with no vehicle bus,
retained AWS credentials and a working `can diag` response. NVS, LittleFS and
the partition table were not written. The USB device subsequently re-enumerated;
the repeated boot banner again identified REV2. Physical flashing/boot and the
diagnostic command therefore pass; the controlled vehicle-state sequence remains
open.

## REV3 experimental V2 profile

The repository candidate `MOT-LITE-WICAN-001-REV3` adds a persistent,
restart-applied `can profile v1|v2` selection while retaining V1 as the default.
V2 directly reuses the shared decoder for `0x1B0` pack/cell values, `0x1B1`
SOC/SOH, `0x2BA` current/power and the field-confirmed `0x60D`/`0x610`
plug/charging states. ABRP Lite selects the display-correlated V1 SOC or V2 BMS
SOC accordingly; vehicle power and charging use the shared canonical telemetry.
Speed and location remain absent because the paired ABRP smartphone supplies
them. MOT Cloud keeps source identity by publishing `bms/soc_display` for V1 and
`bms/standard_soc` for V2. Diagnostics and the receive allowlist follow the
selected profile. Listen-only mode, zero TX queue and absence of diagnostic
requests remain unchanged. Physical V2 vehicle acceptance is open.

The REV3 build succeeds with 39,108 bytes static RAM (11.9%) and 1,185,995 of
1,781,760 application bytes (66.6%). The generated 1,222,816-byte application
image has SHA-256
`9e7a1deec711a0554096be571c41da2c2da910a1aacb0d05e92e87bf436b482f`,
contains the declared REV3 identity and both profile commands, and passes 23
focused Lite/BMS/listen-only contracts. The image was subsequently written
application-only at `0x10000` to the accepted ESP32-C3 revision 0.4 WiCAN;
esptool verified the written data hash and left NVS, LittleFS and the partition
table untouched. The retained AWS credentials remained present. USB boot and
`status` confirmed REV3, and `can profile v2` persisted across the commanded
restart. The off-vehicle `can diag` response reported profile V2, listen-only
mode, 500 kbit/s, zero reception/errors and all five V2 IDs. Physical V2 vehicle
and cloud acceptance remain open. The existing portal access for
`mot-lite-c429d6` was restored from `REVOKED` to `ACTIVE/OWNER` for its unchanged
canonical owner; the ownership record was already active.

## REV4 local administration and OTA

`MOT-LITE-WICAN-001-REV4` adds the deliberately bounded local-service slice.
The authenticated WebUI exposes status/JSON diagnostics, Home and optional Mobile
WiFi, MOT Cloud and ABRP settings, changeable local administration credentials,
and the single Standard-CAN decoder choice V1/Pioneer or V2. It does not expose a
second CAN channel, GPS, local history or local consumption calculations. SoH is
reported only while V2 is selected.

Before an administrator password exists, a generated one-time `setup` credential
protects both the device-specific fallback AP and setup page. The AP remains
active during setup; afterwards it stops following a stable station connection
and returns when neither configured profile has a usable association and IP.
Physical USB provides `setup status` and the configuration-preserving `admin
recover` path.

Local OTA is default-off, administrator-authenticated and same-origin protected.
The shared image-header guard now recognizes ESP32-C3 chip ID 5 and requires the
image-declared flash size to match the physical 4 MB device before `Update.begin`.
The existing dual-slot geometry is unchanged. USB remains recovery; image signing,
Secure Boot and guaranteed rollback are not claimed.

REV4 builds with 42,364 bytes static RAM (12.9%) and 1,284,509 of 1,781,760
application bytes (72.1%). The 1,330,976-byte application image has SHA-256
`a81ee1cf5b15fc852087d7af68bb02321bdf75050d241a79039c8059e8cbe990`.
Thirty-two focused Lite/BMS/listen-only/OTA contracts pass. The generated artifact
was written application-only at `0x10000`; esptool verified the written data hash
and preserved NVS, LittleFS and the partition table. A first boot exposed a
C3-specific AP short-ID byte-order error (`MOT-0000C4`), so that candidate was
rejected, corrected and replaced with the build/hash recorded above. The final
USB status reports REV4, retained V2 selection, Home WiFi, active setup AP, AWS
connected with credentials, ABRP enabled and zero off-vehicle CAN errors. The
device-specific AP suffix is now derived as `D629C4` from the displayed C3 MAC.
Authenticated browser setup, fallback transitions, OTA and on-vehicle V2 remain
open for physical acceptance.

## REV5 onboard status LEDs

`MOT-LITE-WICAN-001-REV5` adds status indication on the original installed LEDs:
blue GPIO7 is a mostly-on power/runtime signal with a 100-ms off heartbeat every
five seconds; active-low green GPIO8 is off without WiFi, blinks while an enabled
Internet service is unhealthy and stays on only when all enabled services are
healthy; active-low yellow GPIO9 blinks slowly for the setup/fallback AP, rapidly
for CAN startup/repeated-driver errors and emits one double pulse when an ABRP
request fails. CAN alert has priority over AP, and AP over the ABRP pulse.

ABRP is not represented as a persistent connection. Its health requires a real
HTTP 200 no more than 150 seconds ago. AWS requires the live MQTT connection.
GPIO8/9 are initialized only after bootloader strap sampling. REV5 builds with
42,396 bytes static RAM (12.9%) and 1,285,127 of 1,781,760 application bytes
(72.1%). The 1,331,792-byte image has SHA-256
`e3575913b382c81c476c1d3a08ca53bddc849c5c2c6ef3f5d28a53c5bca8798c`;
34 focused contracts pass. This exact image was flashed application-only with
verified data while preserving NVS and the web filesystem. The post-flash USB
status confirms REV5, connected Home WiFi, fallback AP off, V1/Pioneer selected,
AWS connected, ABRP enabled/not yet attempted without vehicle data and zero CAN
errors. Physical LED polarity/pattern acceptance is open.

## REV6 V1 SOC authority and serialized AWS/ABRP TLS

The on-vehicle REV5 evidence separated two values that the first shared generic
decoder had both labelled as SOC: Pioneer `0x18D data[7]` remained 100 while the
cockpit, Display-CAN and `0x48D data[7]` agreed at 64/65. REV6 therefore keeps
`0x18D data[7]` only as labelled diagnostic raw evidence and uses the confirmed
`0x48D` display-correlated value exclusively for V1 cloud and ABRP SOC. V1
diagnostics no longer print the unrelated V2 summary.

The same run showed that the persistent AWS MQTT TLS transport left about 31 kB
free heap, below the safe ABRP HTTPS boundary. REV6 now pauses AWS under the
shared TLS gate, performs one bounded ABRP request, then permits the normal AWS
loop to reconnect. The physical test produced ABRP HTTP 200 with `status: ok`,
then restored AWS with continuing publishes and no CAN errors. A read-only
VehicleState check independently confirmed `bms/soc_display=64`,
`bms/vehicle_power_w=164`, `plugged=false` and `is_charging=false`.

REV6 builds with 42,404 bytes static RAM (12.9%) and 1,285,361 of 1,781,760
application bytes (72.1%). The 1,332,064-byte image has SHA-256
`b60b9442a7febcbb3a54a866f5d6534562e6a4fbe374b2bc102789672e8ce0f2`;
35 focused contracts pass. This exact image was flashed application-only with
verified data while preserving NVS and the web filesystem.

## REV8 bounded ABRP task lifetime

The first repeated REV6/REV7 TLS run exposed a deterministic approximately
48-KiB heap loss per ABRP cycle. `HTTPClient` lived on the FreeRTOS task stack,
but direct `vTaskDelete()` prevented its C++ destructor from releasing the
dynamically created secure transport. REV8 gives the client an explicit inner
scope before task deletion and explicitly stops the AWS secure transport on
disconnect. ABRP status now records the exact last transmitted SOC and UTC.

Two consecutive physical V1 cycles sent `lastSoc=63.0` with distinct UTC values
and received HTTP 200/`status: ok`; AWS reconnected after each cycle at about
131 kB free heap instead of falling to 83/36 kB. AWS VehicleState independently
stored `bms/soc_display=63` with a fresh receive timestamp, continued power and
heartbeat updates, and CAN remained error-free. REV8 passes 36 focused contracts.
The 1,332,304-byte image has SHA-256
`9aa1e4323569b2cabd2cf9177a2d2f8b6f5fbf09000fefb44890ff2880996891`
and was flashed application-only with verified data.

## REV9 official ABRP v2 telemetry

REV9 replaces the legacy query-style ABRP sender with the official
`POST https://api.iternio.com/2/app/tlm` contract. The API key and vehicle
telemetry token are sent only as `X-API-KEY` and `X-TLM-TOKEN` headers. The body
is an `APP_OBD` input-point array containing ISO-8601 UTC timestamps, fractional
SOC, fresh vehicle power and charging state; speed and location remain delegated
to the smartphone.

The build uses 42,412 bytes static RAM (12.9%) and 1,296,579 of 1,781,760
application bytes (72.8%). The 1,343,248-byte application image has SHA-256
`9a305ac62459399439067989cd587df54f3bfe522386a5e47191d43e4ca11364` and passes
36 focused Lite/BMS/listen-only/OTA contracts. It was written application-only at
`0x10000`; esptool verified the data and preserved NVS and the web filesystem.
Two physical V1 cycles sent SOC 62 with distinct UTC timestamps, received HTTP
200/`{}`, restored AWS after each bounded TLS handover and retained about 131 kB
free heap with continuing CAN reception and zero errors.

The shared Pioneer V1 correction remains in the official common decoder, so the
regular firmware and WiCAN both reject `0x18D data[7]` as canonical SOC and use
the display-correlated `0x48D data[7]`. V2 remains isolated. Portal contract tests
confirmed the intended compatibility priority of `display/soc` before
`bms/soc_display`; the hosted edge case below required that resolver to be
hardened before release.

## Dashboard release for Lite SOC

Hosted evidence then exposed the remaining retained-source edge case: an empty
or older `display/soc` entry could block the large instrument even while fresh
`bms/soc_display` details were visible. The portal now resolves the newest valid
SOC from `display/soc`, `bms/soc_display` and `bms/standard_soc`; equal or missing
timestamps retain this order, preserving established Display-CAN behaviour. The
resolved source is shared by the large ring, range forecast, freshness/status and
browser-local History.

JavaScript syntax checks, 56 focused portal contracts and a local browser smoke
test of the production-configured package pass without console warnings. The
ignored FileZilla upload package is
`build/dashboard/packages/dashboard-mot-lite-rev9-20260924/`. Hosted production
acceptance confirms correct primary SOC for the existing adapter generations and
WiCAN Lite.

## REV10 adapter information

The portal's `MOT Adapter Informationen` card consumes six retained system
topics that the original Lite minimal-birth mode did not publish. REV10 adds
exactly those identity/configuration fields to the shared minimal birth contract:
`system/device_id`, `system/board`, `system/firmware_version`,
`system/can1_profile`, `system/can2_profile` and `system/ip_address`.

WiCAN reports board `MeatPi-WiCAN-ESP32C3`, CAN1 as
`standard_can_v1_pioneer` or `standard_can_v2`, and CAN2 as `disabled`. The
periodic Lite telemetry allowlist, receive-only CAN boundary and serialized
AWS/ABRP TLS behaviour are unchanged. REV10 passes 37 focused contracts and
builds at 72.8% application flash with 42,460 bytes static RAM. The
1,343,792-byte application image has SHA-256
`de9fda6dfe804f55ec3855a5fde66e0d9ff936c4bf44080baca04442f7502e08`.
Physical flash and AWS/portal confirmation remain open.

## REV11 decoder telemetry parity

The dedicated MOT Lite dashboard clarified that the earlier periodic cloud
allowlist was narrower than the values already produced by both shared Standard-
CAN decoders. REV11 publishes those existing values through the repository's
canonical BMS topics: pack voltage/current/power, vehicle power, flow flags,
cell min/max/delta, V1 internal/display SOC, V2 BMS SOC/SoH and plug/charge
state. The raw V1 `0x18D` byte 7 and unlabelled `0x4AD` A/B candidates remain
diagnostic-only. Speed, odometer, GPS, range and temperature remain absent.

The local authenticated JSON status mirrors the additional decoder fields. The
minimal retained birth fields, single receive-only CAN controller and serialized
AWS/ABRP TLS boundary are unchanged. Physical REV11 OTA and AWS read-back remain
open. REV11 passes the focused Lite/dashboard/BMS/authentication suite and builds
with 42,460 bytes static RAM (13.0%) and 1,298,757 of 1,781,760 application bytes
(72.9%). The 1,345,568-byte OTA image has SHA-256
`cc7f3b807475a69cae1f962e0f340c093bd0e208e768a4a13c877e7f42c14fb4`.

## REV14 V1 VCU software version

REV14 extends only the confirmed Pioneer V1 receive path. Standard 11-bit frame
`0x700` (DLC 8) is admitted to the existing TWAI listen-only pipeline and passed
unchanged to the shared Pioneer decoder. Bytes 1/0 and little-endian bytes 4..5
produce the confirmed `major.minor.build` VCU version. The value appears in
rate-limited CAN diagnostics, authenticated local JSON/status output and the
retained `telemetry/state/v1` envelope as
`vehicle/vcu_software_version`.

The V2 allowlist is unchanged. Display-CAN, MOT Display, IPC/BDU versions,
unconfirmed candidate IDs and all CAN transmission remain excluded. REV14 also
inherits the shared Pioneer rule that invalidates `0x18D` byte 7 as canonical
SOC and continues to use the display-correlated `0x48D` value.

The release build completed with 42,852 bytes static RAM (13.1%) and 1,319,787
of 1,781,760 application bytes (74.1%). The 1,368,624-byte OTA image has SHA-256
`7d194f799acb4bef2628b2ec04b60e5b56a89487c4f40b31dfe0951d62f124e9`;
the 1,434,160-byte combined factory image has SHA-256
`f1560a54d269a3ebf2773903862e2a7b1a4d14dadf4d80d5c4d1e59f65fae85b`.
All 29 focused Lite contract/cadence tests pass. Physical OTA and on-vehicle
`0x700` cloud read-back remain acceptance steps, not build evidence.
