# MOT-LITE-12V-001 — 12-V-Bordnetzspannung und Unterspannungswarnung

> **Status:** AWS deployed; firmware installation, calibration and physical acceptance open
>
> **Last reviewed:** 2026-09-25

## Objective

Use the original WiCAN's board-connected vehicle-supply ADC as a decoder-
independent local measurement. Publish the measured 12-V board-network voltage
to AWS, show it in the portal and optionally notify an authorized user when a
qualified undervoltage state begins.

This sprint is limited to the original WiCAN/MOT Lite hardware until another
adapter has an independently qualified supply-voltage input. It does not infer
the value from CAN and does not add temperature telemetry.

## Hardware and firmware boundary

The manufacturer pin statement assigns the original WiCAN's GPIO4 to the
vehicle-battery ADC. The repository does not yet contain a schematic, divider
ratio or accuracy evidence for that path. Implementation therefore starts with
a bounded bench qualification:

1. compare ADC readings with a calibrated external meter at several stable input
   voltages across the expected vehicle range;
2. determine the divider ratio, usable ADC range, offset and repeatability for
   the tested WiCAN hardware revision;
3. verify that USB-only operation cannot be presented as a valid vehicle-supply
   reading;
4. record the measurement interval, filtering and expected tolerance; and
5. select the undervoltage threshold, qualification duration, hysteresis and
   recovery threshold from the measured hardware evidence.

No fixed production threshold is assumed before this qualification. Short wake,
startup, charging and load transients must not create an alert. A candidate
implementation uses a median or bounded moving filter, requires a sustained low
state and requires a separately sustained recovery above a higher threshold.

The firmware contract is:

| Topic | Payload | Semantics |
|---|---|---|
| `system/supply_voltage` | finite voltage in volts | Calibrated local GPIO4 ADC measurement; independent of V1/V2 decoder |
| `system/supply_undervoltage` | JSON boolean | Qualified state after duration and hysteresis; `true` means active undervoltage |

Both topics use the existing `mot/<vehicleId>/...` namespace and AWS MQTT/TLS
path. `system/supply_voltage` is published periodically with bounded change or
heartbeat behavior. `system/supply_undervoltage` is retained and published on
state transitions; an initial valid `false` establishes a known healthy state.
Invalid, uncalibrated or USB-only evidence is omitted rather than published as
zero volts. Local status and diagnostics expose the raw ADC, calibrated voltage,
validity, active threshold profile and qualification state without making the
raw ADC a cloud topic.

An undervoltage notification is informational only. Firmware and cloud do not
switch vehicle power, wake the CAN bus or claim battery state of charge. The CAN
controller remains listen-only.

## AWS ingestion and event handling

The generic state-ingestion rule already accepts `mot/#`, so both `system`
topics remain backward-compatible and require no polling or state-table schema
migration.

The Notification IoT Rule is extended narrowly for
`system/supply_undervoltage` and, where needed for message context,
`system/supply_voltage`. MQTT publication invokes the existing Notification
Lambda directly. A `false -> true` transition creates one idempotent
`SUPPLY_UNDERVOLTAGE` event; repeated retained or periodic `true` messages do not
send another alert. A later qualified `false` rearms the next transition.

This event-driven path is the required implementation because it adds no
continuous Lambda or API polling. If the reviewed CloudFormation/IAM change
cannot stay bounded to the existing rule, Lambda, event/preference stores and
delivery paths, immediate alerts move to backlog while voltage ingestion,
dashboard presentation and daily-report context may proceed.

## Dashboard

Add the newest valid `system/supply_voltage` reading under
**Fahrzeug-Informationen** for the selected vehicle, including timestamp and
freshness semantics. While a fresh `system/supply_undervoltage=true` is present,
show a clear warning beside the value. Missing topics remain `--`, preserving
all existing adapters and older firmware.

The same backward-compatible voltage and status pair is also presented in the
main dashboard's **Fahrzeug** card and in the MOT Lite page's
**MOT Adapter Informationen** card. The dedicated smartphone-first
**MOT Lite Fahrt** view remains unchanged so its accepted first viewport still
contains only values needed while driving.

The label or help text states: **Wenn verfügbar, aktuell nur MOT Lite.** The
field is not added to the already accepted first smartphone viewport of
**MOT Lite Fahrt** in this sprint.

## Notifications

Add separate per-user/per-vehicle, default-off preferences for 12-V
undervoltage email and SMS. They do not inherit consent merely because another
notification type is enabled.

- Email reuses the confirmed notification-email path and its existing delivery
  safeguards.
- SMS reuses every SMS-001 gate: explicit user opt-in, confirmed number, exact
  administrator approval, country/sender allowlist, global kill switch, spend
  limit, alarm and rate/idempotency controls. This sprint creates no bypass.
- The message identifies the vehicle, measured voltage when fresh, event time
  and the product boundary: **Wenn verfügbar, aktuell nur MOT Lite.**
- Delivery failure in either channel never blocks telemetry ingestion or the
  other channel.

The daily report includes the newest available 12-V board-network voltage and
its measurement time. It is omitted when no valid value exists; it is never
rendered as `0 V` or inferred from another signal. The same MOT-Lite-only note is
included when the row is present. Daily-report delivery remains governed by the
existing daily-summary preference and does not itself enable an immediate alert.

## Compatibility and exclusions

- Existing V1/V2 decoders are unchanged; the value is a local board measurement.
- Existing adapters and vehicles that never publish the topics remain fully
  compatible.
- No temperature value is available from the current WiCAN decoder or qualified
  board contract; temperature remains absent.
- No 12-V battery SOC, remaining-time, health or resting-voltage claim is made.
- No power cutoff, deep-sleep strategy, CAN wake, remote threshold editor or
  history chart is added.
- Broader permanent-power and parked-drain qualification remains governed by
  `docs/hardware/vehicle-board-power.md`.

## Delivery slices

| Slice | Outcome | Status |
|---|---|---|
| MOT-LITE-12V-001.A | GPIO4 divider/calibration, USB-only behavior and threshold evidence | Reference formula implemented; external-meter acceptance open |
| MOT-LITE-12V-001.B | Firmware filtering, local diagnostics and the two AWS topics | Repository candidate REV12 |
| MOT-LITE-12V-001.C | Backward-compatible dashboard field and warning | Repository candidate |
| MOT-LITE-12V-001.D | Daily-report voltage row in four languages | Repository candidate |
| MOT-LITE-12V-001.E | Event-driven email and gated SMS undervoltage notification | AWS deployed; physical delivery open |
| MOT-LITE-12V-001.F | Bench, AWS, portal and controlled end-to-end acceptance | Open |

## Repository candidate

REV12 samples GPIO4 once per second using a nine-sample median and the original
WiCAN upstream firmware's 116:16 divider plus 0.2 V board correction. Values
outside 6–18 V are invalid. The candidate enters undervoltage below 11.8 V for
60 seconds and recovers only above 12.2 V for 60 seconds. These constants are
explicitly provisional until compared with an external meter on the target
adapter.

The generic state path receives both retained topics. The existing Notification
IoT Rule now selects only the two new `system` suffixes in addition to its prior
inputs; no polling resource is added. A transition creates one idempotent event,
uses separate default-off email/SMS preferences and reuses the complete SMS-001
dispatcher gates. The daily report includes a supply reading only when the latest
sample is plausible and no older than 24 hours. The Settings adapter-information
card shows voltage and warning while older adapters retain `--`.

The WiCAN-specific sleep-mode delivery object is separately recorded in the
engineering backlog. Sleep behavior is not enabled by REV12.

AWS Change Set `mot-lite-12v-001-20260925` reached `UPDATE_COMPLETE` on stack
`mot-dev-notifications`. It updated the Notification Lambda, Preference API
Lambda and Notification IoT Rule in place. No resource was deleted or replaced;
the conditionally evaluated Journey finalizer permission retained its existing
physical ID. Both Lambdas report `Active`/`Successful`, the enabled IoT SQL rule
selects only `system/supply_voltage` and `system/supply_undervoltage` in addition
to its prior inputs, an invalid-topic Lambda probe fails closed and the public
preference route still rejects anonymous access with HTTP 401. Dashboard upload
is maintainer-complete. Firmware installation, external-meter calibration,
transient qualification and controlled email/SMS acceptance remain open.

## Acceptance

- calibration evidence covers several input voltages and documents the tested
  WiCAN hardware revision and expected tolerance;
- invalid, unavailable and USB-only readings do not become plausible cloud
  voltage values;
- sustained undervoltage triggers exactly one state transition while short
  transients do not;
- recovery hysteresis rearms a later, independently qualified event;
- AWS stores both topics and the portal remains compatible with missing topics;
- the portal value and warning work in all four supported languages;
- a daily email includes a present voltage and omits an absent one;
- one controlled email alert is accepted end to end;
- SMS is accepted only after every existing SMS-001 gate passes, and its actual
  cost is reconciled;
- immediate notification uses the IoT event path without periodic polling;
- existing firmware, dashboard, notification and CloudFormation tests remain
  green, and the reviewed Change Set replaces no existing resource.

## References

- [MOT Lite WiCAN firmware sprint](MOT-LITE-WICAN-001.md)
- [MOT Lite dashboard sprint](DASH-LITE-001.md)
- [Original WiCAN expansion assessment](../../hardware/wican-original-expansion.md)
- [Vehicle board-network power and 12-V monitoring](../../hardware/vehicle-board-power.md)
- [Controlled SMS pilot](SMS-001.md)
