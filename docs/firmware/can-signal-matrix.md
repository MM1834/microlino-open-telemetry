# CAN signal matrix — Display port, Standard-CAN V1/V2 and WiCAN Lite

> **Status:** Current implementation and evidence matrix
>
> **Last updated:** 2026-10-14
>
> **Audience:** Firmware developer, decoder reviewer and hardware tester

**Firmware scope:** maintained decoder/release evidence through C6 REV41 plus
unimplemented external Display-CAN discovery evidence received 2026-10-14.

## Reading the matrix

The three source columns describe physical buses and decoder profiles, not three
interchangeable vehicle generations. `Direct` means that a maintained firmware
decoder implements the value from received CAN bytes. It does not upgrade
provisional semantics to confirmed ones. The evidence column deliberately
distinguishes implemented, field-confirmed and still-limited interpretations.

WiCAN Lite is attached only to Pioneer Standard-CAN. In V1 mode it allows the
11-bit, eight-byte frames `0x18D`, `0x48D`, `0x4AD` and confirmed cyclic `0x700`.
It therefore inherits the V1 entries for those IDs and cannot see Display-CAN.

## Implemented value matrix

| MOT value | Display port / Display-CAN | Standard-CAN V1 Pioneer | Standard-CAN V2 large battery | WiCAN Lite direct | Evidence / limitation |
|---|---|---|---|---|---|
| Product/display SOC | `0x602[0] / 2` → `display/soc` | `0x48D[7]` → `bms/soc_display` | No Display-CAN equivalent; see BMS SOC | **Yes**, as `bms/soc_display`; portal fallback only | Display value confirmed on Display-CAN and V1; source identity remains explicit |
| Internal SOC-like value | — | `0x48D[6]` → `bms/soc_internal` | — | **Yes**, decoded; not in Lite minimal cloud set | V1 value changes independently; exact semantics provisional |
| BMS SOC | — | —; `0x18D[7]` is not SOC on Pioneer | `0x1B1[0..1]` big-endian `/100` → `bms/standard_soc` | **V2 only** | V1 road evidence showed `0x18D[7]=100` while cockpit and `0x48D[7]` showed 64/65; V2 value physically plausible |
| SOH | — | — | `0x1B1[2..3]` big-endian `/100` | No | Implemented for V2 only |
| Speed | `0x602[1] / 2` km/h | — | — | **No** | Requires Display-CAN or another independently decoded V1 source |
| Odometer | packed `0x602[4..7] / 1024` km | — | — | **No** | Requires Display-CAN |
| Estimated range | Derived from Display SOC | — | — | Portal may estimate from SOC; **not a direct CAN value** | Never describe as vehicle-transmitted range |
| Electronic central lock | `0x601[3]`: `0x01` locked, `0x02` unlocked, plus separate validity | — | — | **No** | Implemented in REV27. The byte can remain stale during/after charging; invalid until a later electronic transition. Mechanical-key operation is unconfirmed |
| Door open | `0x601[0] & 0x80` | — | — | **No** | Implemented and observed, but retained as limited field evidence rather than a universal door/closure guarantee |
| Pack voltage | — | `0x18D[3..4]` little-endian mV | `0x1B0[2..3]` big-endian mV | **Yes**, decoded; not in Lite minimal cloud set | Confirmed on V1; V2 layout independently implemented |
| Pack current | — | signed `0x18D[1..2]` little-endian `×0.3 A` | signed `0x2BA[0..1]` big-endian `/10 A` | **Yes** for V1, decoded; not in Lite minimal cloud set | V1 scale/sign confirmed; V2 dynamic sign validation still open |
| Pack power | — | voltage × current | voltage × current when both fresh | **Yes** for V1, derived | Battery convention: positive into pack |
| Vehicle power | External map identifies signed `0x603` bits `32..41`; existing byte-only compatibility decoding is not sufficient to confirm its physical scale | negative pack power | negative pack power | **Yes**, `bms/vehicle_power_w` | MOT convention: consumption positive, charge/regen negative. Display field unit and correspondence to AC/pack power remain unconfirmed |
| Regenerating | provisional `0x603` compatibility inference | current above confirmed positive threshold while unplugged | current above provisional positive threshold | **Yes** for V1, decoded; not in Lite minimal cloud set | V1 confirmed in road captures; V2 sign remains to validate |
| Discharging | — | current below confirmed negative threshold | current below provisional negative threshold | **Yes** for V1, decoded; not in Lite minimal cloud set | V1 confirmed in road captures |
| Plugged | **No valid Display-CAN signal**; former `0x604[4] & 0x10` candidate discarded | `0x18D[6] == 0x20`; `0x10` unplugged | `0x60D[1] & 0x08`; corroborated by `0x610[0] != 0x01` | **Expected yes** for V1, but current WiCAN run stayed false | V1 and V2 confirmed in controlled plug tests. WiCAN raw before/after evidence remains open |
| Active charging | `0x603[4]` threshold is compatibility-only and not authoritative | plugged and current `>2 A` | `0x610[0] == 0x02`; `0x05` plugged-idle, `0x01` unplugged | **Expected yes** when V1 plug state and current agree | V2 confirmed at 6 A/8 A, stop and unplug; at 100% SOC charging may correctly remain false |
| Cell candidate A/B | — | `0x4AD[0..1]` and `[2..3]`, little-endian mV | — | **Yes**, decoded; not in Lite minimal cloud set | V1 pair semantics remain provisional |
| Cell minimum/maximum/delta | — | Derived from the two `0x4AD` candidates | `0x1B0[4..5]` / `[6..7]`, big-endian mV | **Yes** for V1, derived | V1 is only a two-value candidate pair; V2 fields are explicit min/max |
| VCU software version | Display-CAN `0x606`: bytes 1, 0 and little-endian bytes 4..5 | Standard-CAN `0x700`: same confirmed layout | — | **Yes**, V1 as `vehicle/vcu_software_version` | Confirmed cyclic standard frame; no request/transmit required |
| Indicators/hazards | `0x603[3] & 0x20/0x40`; additive, local MOT Display value | — | — | **No** | Left/right and simultaneous hazard indication physically accepted on the MOT Display; intentionally not forwarded to cloud telemetry |
| Gear selection | External map: `0x602` bits `62..63`, enumerated N/D/R | — | — | **No** | Candidate only; confirm with stationary N/D/R transitions before product use |
| Exterior lights | External map: `0x603` bits `22`/`23` for position light / low beam | — | — | **No** | Candidate only; confirm with controlled light-switch transitions before product use |
| Sport/Eco | External map: `0x603` bits `47`/`55` | — | — | **No** | Candidates only; confirm independently in each mode before product use |
| Seat belt, handbrake and brake | Externally indicated bits in `0x603`, not promoted to general MOT telemetry | — | — | **No** | Local display use and evidence status remain separate from cloud telemetry |

## What WiCAN Lite should currently expose

From its physical V1 Standard-CAN connection, WiCAN Lite should decode:

- `0x18D`: pack voltage, pack current, pack/vehicle power, regeneration,
  discharge, plugged and active charging; byte 7 remains diagnostic raw data;
- `0x48D`: internal SOC-like value and display-correlated SOC;
- `0x4AD`: two cell-voltage candidates plus derived min/max/delta.
- `0x700`: VCU software version as `major.minor.build`.

The first minimal cloud contract intentionally publishes only
`bms/soc_display`, `bms/vehicle_power_w`, `charging/plugged` and
`charging/is_charging`. A value can therefore be decoded locally yet absent from
AWS. The temporary diagnostic History captures the numeric/boolean `bms/*` and
`charging/*` topics that are actually published; it cannot capture values that
the Lite publisher omits.

WiCAN Lite cannot directly provide Display-CAN speed, odometer, dashboard flags
or access state, nor the V2-only `0x1B0`, `0x1B1`, `0x2BA`, `0x60D` and `0x610`
layout from its present bus and filter.

## Firmware evidence trail

| Firmware/release | CAN change reflected in this matrix |
|---|---|
| REV10 | Expanded V2 pack voltage, cell extrema, SOC, SOH, current and power decoding |
| REV19 / REV20 | Field-confirmed V2 plug and active-charge state from `0x60D` and `0x610` |
| REV27 | Added Display-CAN `0x601` electronic lock, validity and door-open telemetry with charging caveat |
| REV30 / REV31 | Discarded `0x604 data[4] bit 4` as a Display-CAN plugged source |

## Related detail

- [CAN and decoder pipeline](can.md)
- [Pioneer Standard-CAN decoder](pioneer-standard-can.md)
- [Original WiCAN expansion assessment](../hardware/wican-original-expansion.md)
- [Legacy formatted matrix snapshot](can-signal-matrix.pdf)
