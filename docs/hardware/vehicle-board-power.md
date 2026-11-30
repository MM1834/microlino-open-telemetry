# Vehicle board-network power and 12-V battery monitoring

> **Status:** Design option requiring hardware and firmware qualification
>
> **Audience:** Hardware designer, firmware maintainer and pilot installer

## Decision summary

Supplying the MOT adapter from permanent vehicle power can be a reasonable
alternative to the vehicle's switched USB port. It is also the useful supply
mode for monitoring the separate 12-V board-network battery while the vehicle is
parked. It is not approved merely by connecting a generic converter: unattended
operation requires a qualified automotive input stage, a complete-adapter
low-power mode and reliable wake behaviour.

The switched USB port remains the preferred low-risk pilot supply. It naturally
removes the adapter load after vehicle shutdown, but normally allows no useful
resting-voltage observation: while USB is powered, the vehicle may already be
supporting the 12-V network from the traction battery.

## Supply alternatives

| Alternative | Advantages | Limitations and conditions |
|---|---|---|
| Switched vehicle USB | Simple, bounded standby drain and current pilot baseline | No unattended parked telemetry; 12-V voltage observed only while the vehicle supply system may be active |
| Permanent vehicle supply | Parked-state observation, periodic reporting and meaningful 12-V trend monitoring | Requires measured low standby current, battery protection, automotive input protection and explicit sleep/wake firmware |

An OBD-II connector may expose permanent battery voltage and ground at commonly
standardized positions, but MOT does not yet approve a vehicle-side pin
assignment. Pin 16 and the intended use of pin 4 or pin 5 must be verified on the
exact Microlino variant, connector and adapter cable before connection. Chassis
ground and signal ground must not be treated as interchangeable without that
verification.

## Electrical requirements

- Feed the N16 `5V` input from an automotive-suitable 12-V-to-5-V stage; do not
  feed vehicle voltage or an external converter directly into `3V3`.
- Place a suitable input fuse close to the vehicle-power takeoff and provide
  reverse-polarity, surge/load-dump and conducted-transient protection.
- Specify input-voltage range, undervoltage behaviour, peak-current capability
  and converter quiescent current from measured vehicle conditions.
- Prevent backfeed between external 5 V and USB VBUS. USB data access during
  vehicle-power operation needs an approved VBUS blocker, disconnect or
  power-mux/ideal-diode design.
- Measure standby consumption at the vehicle input for the complete assembly,
  including converter, ESP32 board, LEDs, both CAN transceivers, GNSS and any
  other peripherals. ESP32 deep-sleep current alone is not acceptance evidence.
- Use controllable peripheral power or qualified standby modes where necessary.

For scale, a constant 1 mA load consumes about 0.72 Ah in 30 days; 10 mA consumes
about 7.2 Ah. A qualification target must therefore be expressed for the whole
adapter and checked against the capacity, age, self-discharge and permitted
parked duration of the vehicle's 12-V battery. A preliminary design goal is well
below 1 mA in true parked standby, preferably a few hundred microamperes, but the
final limit requires vehicle-specific validation.

## Sleep decision

`speed == 0` is not sufficient to enter standby. A stationary but awake vehicle,
missing frames and stale decoder state can all produce the same apparent value.
Likewise, `!plugged && !is_charging` is unsafe if either signal is unavailable,
profile-dependent or no longer fresh.

Use a debounced state machine based on fresh observations:

1. **Active:** remain fully operational while fresh CAN data indicates movement
   or other vehicle activity.
2. **Charging:** remain active, or use a deliberately defined higher duty cycle,
   while fresh authoritative signals indicate active charging.
3. **Standby pending:** begin a bounded delay only after movement and charging
   have ceased and overall relevant CAN activity has remained absent or idle.
4. **True parked standby:** finish pending telemetry, sample supply voltage, shut
   down radios and controllable peripherals, then enter the qualified low-power
   state.

The timeout is a qualification parameter; an initial 10-to-20-minute range is
suitable for field evaluation, not a final requirement. A plugged but inactive
charger must not necessarily keep the adapter awake indefinitely. It may instead
use periodic wake checks, provided an actual charging start is detected promptly.

Missing, stale or contradictory decoder signals must cause a bounded fail-safe
path rather than permanent full-power operation or immediate sleep. Decisions
after wake must use newly received observations, never retained RAM values alone.

## Wake sources

The design must combine wake sources rather than depend on one decoder value:

- CAN activity through a transceiver and ESP32 wake arrangement whose sleep and
  power-off behaviour has been verified;
- periodic timer wake for battery measurement, reporting and recovery;
- a documented local service/manual recovery path;
- active-charging detection where the selected CAN profile supports it.

CAN wake must preserve MOT's physical receive-only policy. Waking on an RX edge
must not require CAN transmission, and loss of the first frame after wake must be
tolerated. Light sleep, deep sleep and external transceiver standby/wake options
must be compared using complete-assembly measurements before selection.

## 12-V voltage measurement

Measure the vehicle supply upstream of the 12-V-to-5-V converter through a
protected and calibrated ADC front end. The design should include a high-value,
preferably switchable divider, input current limiting, filtering and voltage
clamping suitable for the chosen ESP32 ADC and the expected vehicle transients.
The divider's permanent current is part of the standby budget.

Useful reported values include:

- resting voltage after a defined quiet period;
- minimum voltage during vehicle wake or startup;
- overnight and multi-day trend;
- rate of decline and undervoltage events;
- measurement context: parked, vehicle active or charging.

Voltage is only an approximate state-of-charge indicator and depends on battery
chemistry, temperature, load and rest time. Values measured while the traction
battery or another converter is supporting the 12-V network must be labelled as
active/charging voltage and not presented as resting battery condition.

Battery-protection thresholds require hysteresis and a recovery policy. Below a
qualified cutoff, the adapter should stop normal connectivity and retain only the
minimum safe wake/check behaviour supported by the input hardware.

## Optional BLE battery monitor

An external BM2/BM6-family battery monitor is an optional alternative source,
not a baseline dependency. Bluetooth/BLE and monitor integration must remain
disabled by default and require an explicit local opt-in. Product firmware must
identify the exact protocol family rather than treating BM2 and BM6 as
interchangeable.

The N16-only `C6-001-REV36-BM2-BM6-AUTO-DIAG` experiment physically confirmed an AEG BM2
on service FFF0. Its advertising packet contains no live voltage. A GATT
subscription to FFF4 produced plausible 12-V readings, and an explicit encrypted
FFF3 history query returned two-minute records containing normal voltage, a
start-voltage field and a type nibble. The query does not alter monitor
configuration. The first 19-record sample covered 38 minutes at 12.06–12.08 V;
the repeated raw 2.73-V start value was an invalid placeholder and must not be
used as a crank event.

Physical coexistence testing also confirmed that the BM2 accepts only one BLE
client connection at a time: either MOT or the smartphone application can be
connected, not both. The dedicated N16 diagnostic image therefore reports this
requirement in its authenticated local Runtime Diagnostics, performs at most three
automatic connection attempts and releases the connection after a successful or
60-second bounded capture. This automatic behaviour belongs only to the diagnostic
image; production BLE remains disabled by default.

A later product design should use BM2 history primarily as a gap-recovery and
qualification source:

- report current voltage as context, not as a one-sample alarm trigger;
- distinguish resting, vehicle-active/charging and starting contexts whenever
  CAN evidence is available;
- qualify sustained low resting voltage over several two-minute samples and use
  hysteresis before warning;
- treat minimum-start voltage separately, accept only plausible values and
  require supporting type/sequence evidence;
- persist a bounded event fingerprint so re-reading overlapping monitor history
  cannot send the same warning repeatedly;
- upload compact events and summary windows by default, not the complete raw
  series; expose detailed history only through an explicit privacy/data-volume
  option.

The authenticated portal places the latest qualified 12-V state in its general
dashboard and provides a bounded voltage trend. `bm2_ble` identifies the
separate monitor; `adapter_adc` identifies MOT Lite's direct adapter input. The
BM2 path publishes after adapter start, at driving/off/charging transitions and
at least every five minutes while valid. REV51 additionally imports previously
unseen two-minute BM2 records through the existing acknowledged History-backfill
path. The newest record is anchored to a UTC two-minute bucket because the BM2
does not provide absolute timestamps; the portal labels these reconstructed
points separately as `bm2_ble_history`. A persistent cursor prevents overlapping
monitor reads and adapter restarts from repeatedly queueing the same window.
Weak-start classification remains separate qualification work.

## Qualification evidence

Before permanent-power pilot use, record:

- verified connector pinning and ground reference for the exact vehicle;
- complete input-current measurements in active, charging, pending and parked
  states;
- voltage accuracy across the expected input range and relevant temperatures;
- sleep entry, CAN wake, timer wake and charging-start tests;
- no CAN transmission during any transition;
- brownout, undervoltage, recovery and repeated power-cycle behaviour;
- USB-service behaviour with proof that neither source backfeeds the other;
- a multi-day parked drain test against the agreed battery-protection limit.

## Planning links

This option is governed by the linked backlog items
[ESP32-C6 operating power modes](../governance/ENGINEERING_BACKLOG.md#esp32-c6-operating-power-modes)
and
[Vehicle adapter power supply](../governance/ENGINEERING_BACKLOG.md#vehicle-adapter-power-supply).
The existing pilot wiring remains authoritative until this option is qualified:
[MOT ESP32-C6 Gen.2 pilot assembly](mot-esp32-c6-gen2-wiring.md).
