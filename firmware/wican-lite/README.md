# MOT Lite for WiCAN

The active firmware revision in this repository is `MOT-LITE-WICAN-001-REV14`.
Earlier revisions, including REV10, are documented below for release history.
Production promotion still requires the AWS compatibility and on-device checks.

This is the independent ESP32-C3/4-MB firmware target for an original MeatPi
WiCAN. It is not compatible with WiCAN Pro.

## Safety contract

MOT Lite receives Microlino Standard CAN at 500 kbit/s using the ESP32 TWAI
controller's listen-only mode. The application has no CAN transmit, OBD query,
diagnostic request or wake-frame feature. The selectable V1/Pioneer decoder
accepts `0x18D`, `0x48D` and `0x4AD`; V2 accepts `0x1B0`, `0x1B1`, `0x2BA`,
`0x60D` and `0x610`. The two values derived from V1 `0x4AD` remain provisional.

Listen-only is a software property. The original WiCAN has a populated transmit
connection between ESP32 and CAN transceiver, so MOT Lite does not claim a
physically receive-only adapter.

## Build

```sh
cd firmware/wican-lite
pio run
```

The environment is `wican-lite-esp32c3`. It uses the published original-WiCAN
pin mapping (TX GPIO0, RX GPIO3, standby GPIO6) and retains two 1,740-KiB OTA
application slots plus a 300-KiB LittleFS partition.

## Local setup and runtime configuration

REV4 provides a local authenticated WebUI. Before a local administrator password
exists, the protected `MOT-XXXXXX` access point remains active at
`http://192.168.4.1/`. Enter `setup status` over the 115200-baud physical USB
console to read the one-time `setup` credential. The setup page requires a new
12-63 character password; afterwards the same password protects the `admin`
WebUI login and the fallback AP. A lost password can be replaced over physical
USB with `admin recover` without changing WiFi, CAN, cloud or ABRP settings.

The WebUI configures Home WiFi, an optional Mobile/hotspot WiFi, Standard-CAN V1
or V2, MOT Cloud, ABRP credentials and local OTA. SoH is shown only for V2. The
AP stays active throughout initial setup. After setup it stops following a stable
station connection and returns whenever neither configured WiFi profile has a
usable association and IP address. Home is attempted before Mobile.

The physical console remains available:

```text
wifi set <ssid>|<password>
wifi clear
wifi2 set <ssid>|<password>
wifi2 clear
abrp set <api-key>|<token>
abrp enable
abrp disable
abrp clear
cloud enable
cloud disable
status
setup status
admin recover
can profile v1
can profile v2
can diag
can monitor on
can monitor off
```

The persistent CAN profile defaults to `v1`. Selecting either profile saves it
and immediately restarts the adapter so telemetry from two decoder generations
cannot be mixed in one runtime. `v2` is experimental and accepts only the
field-backed large-battery IDs `0x1B0`, `0x1B1`, `0x2BA`, `0x60D` and `0x610`.
Return to Pioneer with `can profile v1`.

`can diag` prints a one-shot structured snapshot. It separates total TWAI
reception, driver errors, rejected frame formats, non-allowlisted traffic and
per-ID reception for `0x18D`, `0x48D` and `0x4AD`. It then reports every local
Pioneer decoder result, plausibility-rejection counter and the deliberate split
between the four cloud topics and local-only decoded values. This makes it
possible to distinguish a missing frame from a rejected payload or a value that
is decoded locally but intentionally not published.

The CAN monitor is off after every boot. When explicitly enabled it prints at
most one received frame per second for each allowlisted ID and annotates the
current decoded result for all three IDs. It does not change listen-only mode or
add any CAN transmission path.

Changes to WiFi and service enablement take effect after restart. Blank updates
are rejected, and ABRP secrets are deleted only by `abrp clear`. AWS credentials
use the existing `/aws` LittleFS file layout and are never compiled into the
image.

Local OTA is disabled by default and requires administrator authentication plus
a same-origin request. The common image guard was extended for ESP32-C3 and
rejects an image for a different chip or declared flash size before opening the
inactive OTA partition. The existing dual 1,740-KiB application slots are used;
NVS and the credential-bearing LittleFS partition are not OTA targets. USB
remains the recovery path, and signed-image rollback is not claimed.

## Onboard status LEDs

REV5 and later initialize the original WiCAN LEDs only after the ESP32-C3 bootloader has
sampled its strapping pins. Blue GPIO7 is active-high; green GPIO8 and yellow
GPIO9 are active-low.

| LED | Meaning |
|---|---|
| Blue mostly on, 100-ms off every 5 seconds | Power, firmware runtime and main-loop heartbeat |
| Green off | No usable WiFi association/IP |
| Green slow blink | WiFi is online, but at least one enabled Internet service is not healthy |
| Green solid | Every enabled Internet service is healthy |
| Yellow slow blink | Setup/fallback AP is active |
| Yellow fast blink | CAN startup failed or at least three driver errors occurred within 30 seconds |
| Yellow double pulse | A completed ABRP request failed |

AWS is healthy only while MQTT is connected. ABRP is healthy only after an HTTP
200 response no more than 150 seconds ago; it is an interval-based HTTP service,
not a persistent connection. CAN error indication has priority over AP state,
which has priority over the one-shot ABRP failure pulse.

MOT ABRP Lite uses the official `POST /2/app/tlm` telemetry API with the API key
and vehicle telemetry token in headers. It sends `provider=APP_OBD`, timestamped
SoC as a fraction, fresh vehicle power and charging state. There is no speed or
position source on this single Standard-CAN adapter, so those fields are absent.
MOT Cloud publishes the Standard-CAN decoder values through the existing
canonical BMS topics: profile-specific SOC, pack voltage/current/power, vehicle
power, power-flow flags, cell-voltage candidates, plug/charge state, V1 internal
SOC and V2 SoH. Speed, odometer, location and temperatures remain absent.

REV10 added the six retained adapter-information topics in the minimal
AWS birth message so the portal settings page identifies WiCAN consistently with
the regular adapters: device ID, board, firmware, CAN1 profile, disabled CAN2 and
the current station IP address. REV11 extends only periodic decoder telemetry;
the minimal birth contract remains unchanged.

REV12 adds the original WiCAN's local OBD supply measurement. GPIO4 is sampled
independently of either CAN decoder, using a nine-sample median, the original
WiCAN upstream 116:16 divider factor and its documented +0.2 V board correction.
Only plausible 6–18 V results are exposed. The retained AWS topics are
`system/supply_voltage` and `system/supply_undervoltage`; the latter enters below
11.8 V for 60 seconds and clears only above 12.2 V for 60 seconds. These are
repository-candidate values pending comparison with an external meter on this
exact hardware revision. Raw ADC millivolts and qualification state remain local
diagnostics. This feature does not depend on V1/V2 and does not provide a
temperature value or 12-V battery SOC.

REV13 is an unreleased repository candidate. It bundles periodic AWS telemetry
into `telemetry/state/v1` and applies one power/charging/parked scheduler to AWS
and MOT ABRP Lite. Because the production backend must first accept the two
12-V keys inside an envelope, do not flash REV13 until the corresponding
backend rollout and smoke test are complete.

REV14 adds the confirmed Pioneer V1 `0x700` VCU software version to the passive
allowlist. The shared V1 decoder maps the eight-byte cyclic frame to
`major.minor.build`; MOT Lite exposes it in local console/Web diagnostics and as
`vehicle/vcu_software_version` inside `telemetry/state/v1`. This is V1-only.
Display-CAN, MOT Display, IPC/BDU software versions and unconfirmed Standard-CAN
candidates remain outside the Lite image.

## V1 decoder parity

WiCAN Lite does not contain a separate Pioneer decoder. Every allowlisted frame
is converted to `MotCanFrame` and passed directly to the shared
`decoderStandardCanV1PioneerHandleFrame()` used by the maintained firmware line.
The resulting local values are:

| Frame | Locally decoded values | MOT Cloud Lite |
|---|---|---|
| V1 `0x18D` | pack voltage/current/power, vehicle power, raw byte 7, status, plugged, charging, regeneration and discharge | all except diagnostic raw byte 7 |
| `0x48D` | internal SOC-like value and display-correlated SOC | both SOC values |
| `0x4AD` | cell candidates A/B plus min/max/delta | min/max/delta; raw A/B remain local |
| V1 `0x700` | VCU software version (`major.minor.build`) | `vehicle/vcu_software_version` |
| V2 `0x1B0` | pack voltage and explicit cell min/max/delta | pack voltage and min/max/delta |
| V2 `0x1B1` | BMS SOC and SOH | BMS SOC and SOH |
| V2 `0x2BA` | pack current/power, vehicle power, regeneration and discharge | all decoded values |
| V2 `0x60D` / `0x610` | cable presence and unplugged/idle/charging state | plugged, charging |

The only decoded values intentionally kept local are the raw Pioneer byte-7
diagnostic and the two unlabelled `0x4AD` A/B candidates. Their derived
min/max/delta topics remain explicitly provisional in the portal.

For ABRP Lite both profiles provide the required vehicle-side values. V1 sends
the display-correlated `0x48D` SOC; V2 sends the independent `0x1B1` BMS SOC.
Both use derived vehicle power and their profile-specific charging state. Speed
and GPS remain intentionally absent because the ABRP smartphone app supplies
them.

On the ESP32-C3, a persistent AWS MQTT TLS session does not leave enough heap
for a second ABRP HTTPS handshake. REV6 therefore closes AWS only for the bounded
ABRP send, retains exclusive ownership of the TLS gate, and lets the normal AWS
loop reconnect immediately afterward. CAN reception remains listen-only and
continues throughout the network handover.

## Flash gate

Do not flash from this repository record alone. First record the printed WiCAN
hardware version, read the complete original flash twice, compare hashes and
store the verified backup outside the repository. Inspect the device's actual
partition table before writing. A physical erase or write requires explicit
maintainer approval after those steps.
