# Local vehicle sensors

> **Status:** 12-V monitor pilot path validated; assignment-gated TPMS included in N16 production candidate
>
> **Audience:** Pilot user, product evaluator, installer and maintainer
>
> **Last reviewed:** 2026-11-06

MOT can extend passive CAN telemetry with locally assigned Bluetooth Low Energy
(BLE) sensors. The compatible MOT adapter remains the only component that owns
sensor assignments, validates measurements and distributes a bounded vehicle
snapshot to MOT Display and, when enabled, to the MOT Portal.

## Current scope

| Accessory | Local slots | Current status | Available information |
|---|---:|---|---|
| 12-V battery monitor | 1 | Controlled BM2/BM6-family pilot; real B.025 evidence | Current voltage, BM6 live temperature, bounded minimum/maximum and voltage trend |
| Tyre-pressure sensors | 4 | Two external BLE families decoded; assignment-gated N16 production candidate; drive qualification open | Fresh assigned wheel pressure and engineering temperature observations |

The four tyre positions are included in the canonical N16 production candidate
but remain unassigned and inactive by default. Identity, position assignment,
freshness, display semantics and pressure conversion are implemented;
vehicle-drive behaviour, accessory mechanics and long-term battery behaviour
remain qualification evidence.

## Assignment and trust boundary

Sensor ownership is configured only through the authenticated adapter WebUI:

1. the local administrator starts a bounded scan;
2. a discovered compatible identity is explicitly assigned to one stable slot;
3. the adapter persists the normalized identity and protocol locally;
4. normal acquisition accepts only the assigned identity and plausible data;
5. unassigning immediately invalidates that sensor's live, history and alarm state.

Cloud services and MOT Display cannot silently create or change an assignment.
The registry provides one board-battery slot and four stable wheel slots. The
N16 TPMS candidate enables all four wheel assignments locally and publishes
only fresh matching values to Display and cloud.

## 12-V battery monitor

The controlled pilot path supports a locally assigned BM2/BM6-family monitor.
The adapter reads and validates the separate 12-V battery voltage over BLE. The
latest qualified voltage and a bounded trend can be shown locally and in the
authenticated portal. MOT Display can receive the current, minimum and maximum
values through the encrypted vehicle-board snapshot.

REV69 additionally forwards the qualified current BM6 temperature through local
MQTT, AWS current state, portal and a separate additive encrypted display
packet. BM2 and BM2/BM6 history remain temperature-free: no temperature is
inferred from those frames.

The monitor is optional and disabled until explicitly assigned. It is not a
replacement for a qualified permanent-power installation, and a single voltage
sample is not a reliable battery state-of-charge measurement. See
[Vehicle board-network power and 12-V battery monitoring](vehicle-board-power.md)
for electrical, standby and alarm qualification.

BM6 protocol qualification on B.025 completed on 2026-11-06 using monitor
`3C:AB:72:EA:95:68`. The canonical decoder established an exclusive FFF3/FFF4
session after the smartphone app was closed, decoded live `13.36 V`, `10 C` and
`100%`, and read the official-app-sized 1,438-record window completely. The
records use a 30-minute cadence, are normalized oldest-to-newest and covered
43,140 minutes; the observed range was `12.33–13.37 V`, with newest value
`13.37 V` and no samples below `12.0 V`. The decoder accepts an embedded
terminator in the final decrypted notification and reserves AES block padding
outside the sample limit. Requests larger than the physical 1,438-record BM6
window are not used because the tested monitor echoes them but does not close
the transfer correctly.

The production data boundary remains accessory-neutral: current voltage,
freshness, bounds and the bounded display trend use the existing board-network
snapshot; local diagnostic status additionally identifies `protocol=bm6`, the
30-minute cadence and complete sample count. The stable external telemetry
source string `bm2_ble` denotes either an assigned BM2 or BM6-family BLE monitor.
Only BM2's separately qualified two-minute records enter the AWS history
backfill path; BM6 history remains local/display data until an independent
cloud-retention contract is accepted.

## Tyre-pressure sensors

The N16 production candidate implements the complete local ownership chain for four
wheel positions. An administrator starts a bounded two-minute scan, wakes one
sensor at a time and assigns the observed identity explicitly to front-left,
front-right, rear-left or rear-right. A candidate must have been observed during
that active scan; duplicate assignment of one identity is rejected. Search,
assignment and unassignment keep the same authenticated and same-origin boundary
as the 12-V monitor.

Two external BLE families are decoded. The adapter normalizes identity, protocol,
pressure and engineering temperature, persists only the assignment and publishes
only matching fresh values. Wider vehicle-drive behaviour, reference-gauge
accuracy, long-term sensor-battery behaviour and additional sensor families
remain open qualification evidence.

On 2026-10-28 the engineering tools decoded two external BLE sensor families.
The first uses FBB0 advertisements with manufacturer `0x00AC`, a reversed
three-byte identity and pressure/temperature/state fields. The second advertises
as `TPMS1_...` through `TPMS4_...`, uses manufacturer `0x0100` and carries a
factory position, identity and typed pressure or temperature record. All four
first-family sensors produced plausible loose-wheel values near 2 bar on the
MacBook capture path.

A B.025 diagnostic image first recognized both formats through the existing BLE
scan path. The subsequent provisioning and streaming candidate added persistent
wheel assignment plus Display, AWS and local-MQTT publication. The application-
only images were hash-verified and booted with CAN, WiFi, AWS, GNSS and Display
BLE services active. After moving the adapter closer and waking
the loose wheels by removing and reinstalling the valve sensors, B.025 decoded
all four first-family identities. The final observation contained 56 decoded
frames and no rejected frames: `5B1D12` at `195 kPa`, plus `5BDF73`, `5AAC6A`
and `5BF838` at `201 kPa`, all at `17 C`. For `5BF838`, the adapter also observed
the expected transition from `0 kPa` while removed to `201 kPa` after fitting.
Adapter-side reception, first-family decoding and persistent wheel assignment
therefore pass for all four sensors; mounted-wheel drive behaviour remains open.

The second-family path was subsequently confirmed on B.025 with physically
labelled sensor 1 advertising as `TPMS1_010433`, identity `010433` and factory
position 1. The first diagnostic conversion incorrectly treated its transmitted
0.1 kPa value as absolute pressure and subtracted 100 kPa. Comparison with the
vehicle tyre showed that the value is already gauge pressure. The MacBook tool,
tests and B.025 decoder were corrected and the application-only image was rebuilt,
digest-verified and reflashed. After refitting, repeated frames read `160–161 kPa`
at `25–26 C` without the erroneous atmospheric subtraction. On 2026-10-29 a
later stable frame of `138 kPa` was independently confirmed as `1.38 bar` with a
physical pressure gauge. The conversion therefore passes; the tested sensor's
short usable thread can nevertheless leak unless it is tightened firmly and its
mechanical quality is not accepted as a product recommendation.

REV53 closes the assigned telemetry path for the four persisted wheel slots.
Fresh matching pressure values are sent in the encrypted MOT Display
vehicle-board record and in the existing AWS/local-MQTT tyre topics. The shared
presentation profile is red at or below `1.70 bar`, normal from `1.71` through
`2.00 bar`, and subtly amber above `2.00 bar`. The 1.28-inch non-touch display
now has a compact tyre/12-V page without a history graph; DualEye, 1.85-inch
touch and the portal use the same pressure thresholds.

TPMS measurement lifetime is wheel-specific and deliberately not persisted.
After every adapter restart a wheel is unavailable (`--`) until that assigned
sensor is observed again. A qualified observation is current for ten minutes,
then remains visible as a marked last value until it is one hour old; after one
hour it becomes unavailable. AWS and local MQTT carry matching `valid`, `stale`
and `age_s` signals so a retained cloud number cannot appear current after an
adapter restart. Pressure alarm and warning colors remain visible while a value
is retained, with the stale marker independently communicating its age.

The optional cloud notification path is email-only by default for this pilot.
A fresh red observation (`<= 1.70 bar`) reserves at most one message per user,
vehicle and `Europe/Zurich` calendar day. The existing daily scheduler sends it
after the day ends; repeated packets cannot duplicate it. Values above `2.00 bar`
remain a subtle presentation warning and do not trigger this email. SMS retains
its separate explicit opt-in and is disabled for `ml-pilot-025`.

TPMS decoding is compiled into the canonical N16 production profile from REV56.
The B.025 profile inherits the same decoder and adds only its controlled 12-V
monitor migration address. Local assignments remain explicit NVS state; a new or
unassigned adapter does not select nearby sensors or publish tyre values.

## Data paths

```mermaid
flowchart LR
    Battery["Assigned 12-V monitor"] -->|validated BLE| Adapter["MOT adapter"]
    TPMS["Four assigned TPMS positions\npilot qualification"] -->|validated fresh BLE| Adapter
    Adapter -->|encrypted bounded snapshot| Display["MOT Display"]
    Adapter -->|optional MQTT/TLS| Portal["MOT Portal\nlive state and bounded history"]
    Admin["Local administrator"] -->|authenticated assignment| Adapter
```

Solid lines are active assignment-gated paths. The code is in the N16 production
candidate; accessory mechanics, mounted-wheel driving and long-term sensor
qualification remain release evidence rather than implicit acceptance.

## Related documents

- [Local device assignment](../webui/local-devices.md)
- [MOT Display](mot-display.md)
- [System architecture](../architecture/overview.md)
- [Vehicle and 12-V display sprint](../project/sprints/DISPLAY-VEHICLE-12V-001.md)
- [Current validated status](../governance/CURRENT_STATUS.md)
