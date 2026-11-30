# CAN and Decoder Pipeline

> **Status:** Dual-CAN wiring and selected Pioneer Standard-CAN signals physically verified
>
> **Audience:** Firmware developer and hardware reviewer

MOT uses 500 kbit/s CAN inputs with accept-all filters. Native ESP32 CAN inputs
initialize in `TWAI_MODE_LISTEN_ONLY`; the LilyGO pilot's external MCP2515 CAN2
uses its corresponding controller listen-only mode. Application code only reads frames; no transmission or
vehicle-control workflow is implemented. Listen-only also prevents the controller
from contributing ACK or active error bits.

This is a firmware safety property, not a security boundary. Firmware that an
attacker can replace could reconfigure TWAI and drive any physically connected
transceiver TXD input. Pilot and production hardware should therefore implement
the independent receive-only interlock described in
[CAN receive-only hardware design](../hardware/can-receive-only-design.md).

## Board pin configuration

| Target | CAN RX | CAN TX | Source |
|---|---:|---:|---|
| ESP32-WROOM | GPIO27 | GPIO26 | `include/board_config.h`, PlatformIO flags |
| LilyGO T-A7670G | GPIO36 | GPIO13 | `include/board_config.h` |

LilyGO CAN2 is an Adafruit MCP2515 FeatherWing on SCK 14, MOSI 32, MISO 39,
CS 18 and INT 34. LilyGO follows the C6 logical assignment: native TWAI CAN1 is
Standard-CAN and MCP2515 CAN2 is Display-CAN. Each has an independent decoder profile. The FeatherWing's
`TERM` link must be open and `SLNT` tied to 3.3 V; see
[LG-CAN2-001](../project/sprints/LG-CAN2-001.md).
Standalone wiring must also tie the FeatherWing `RST` pad to 3.3 V.

On the dual-CAN C6 adapter, the local configuration and onboarding interfaces
restrict CAN1 to the Standard-CAN V1 and V2 decoders. Display-CAN is not a valid
CAN1 assignment; CAN2 remains fixed to Display-CAN during onboarding. The same
CAN1 constraint is enforced for submitted forms, restored backups and the
internal runtime profile setter.

Previous documentation incorrectly assigned GPIO32/13 to ESP32-WROOM. Physical
beta wiring must be checked against the actual board/transceiver before power-up.

## Pipeline

```mermaid
flowchart LR
    Bus["Vehicle CAN"] --> Transceiver --> TWAI --> Frame["MotCanFrame"]
    Frame --> Profile["Selected decoder profile"] --> Telemetry
    Telemetry --> MQTT
    Telemetry --> WebUI
```

## Implemented Display-CAN frames

Only standard frames with DLC at least 8 are decoded.

| CAN ID | Current decoded values |
|---:|---|
| `0x602` | SOC, speed, odometer and derived estimated range |
| `0x603` | compatibility power plus locally used, separately validated dashboard flags |
| `0x604` | no production telemetry; former plugged candidate is disproven and discarded |

Scaling and the charging threshold are present in code but must not be generalized
to other Microlino models without verified traces.

External reverse-engineering notes provide an expanded `0x602`/`0x603` map. They
are discovery evidence, not automatic authorization to expose every named field.
Only independently field-confirmed values may be treated as product values.
Gear selection, exterior-light state and Sport/Eco therefore remain explicit
validation candidates and must not yet drive safety-relevant behaviour or cloud
telemetry.

VCU software version is now independently confirmed on the tested Pioneer:
Standard-CAN `0x700` and Display-CAN `0x606` cyclically carried the byte-identical
payload `17 07 85 00 5D 07 00 00`, decoded as `7.23.1885`, matching the vehicle's
touch-display version page. This establishes software version only, not a hardware
revision. Production publication remains a separate implementation decision.

The same passive B.025 capture found Display-CAN `0x604` ending in the stable
sequence `01 03 00`, a strong IPC software-version `1.3.0` candidate, and
Display-CAN `0x0AC` carrying the complete payload `01 01 00`, a strong BDU
software-version `1.1.0` candidate. Both are planned for the next production C6
firmware increment with their source ID and raw evidence retained. This remains
receive-only and introduces no CAN request. See
[Pioneer Standard-CAN passive diagnostic candidates](pioneer-standard-can-candidates.md)
for capture details and remaining confirmation boundaries.

`ECU-SW-001` implements these three versions in the shared telemetry model and
publishes the additive string suffixes `vehicle/vcu_software_version`,
`vehicle/ipc_software_version` and `vehicle/bdu_software_version`. Display-CAN
`0x604` retains its earlier rejected plugged-bit interpretation; only bytes 5–7
are decoded as the IPC tuple.

The source uses DBC start-bit notation. Relevant candidates are:

| CAN field | Candidate meaning | MOT status |
|---|---|---|
| `0x602`, bits `62..63` | gear selection: N/D/R | **To confirm** against stationary N/D/R changes |
| `0x603`, bits `22..23` | position light / low beam | **To confirm** against controlled light changes |
| `0x603`, bit `47` | Sport mode | **To confirm** against controlled mode changes |
| `0x603`, bit `55` | Eco mode | **To confirm** against controlled mode changes |
| `0x603`, signed bits `32..41` | dashboard power-display field | Layout evidence only; physical unit/scale and relation to measured AC or pack power remain unconfirmed |

There is still no identified Display-CAN field for cable presence or an
authoritative active-charge state. Unknown fields must remain unknown until a
controlled trace establishes their semantics.

Earlier notes used one-based byte and bit descriptions. Their positions below
are retained as historical discovery candidates after conversion to zero-based
firmware indices and masks:

| Firmware position | Mask | Candidate meaning |
|---|---:|---|
| `data[1]` | `0x01` | seat-belt sensor/status |
| `data[2]` | `0x08` | handbrake |
| `data[2]` | `0x02` | parking/position light |
| `data[2]` | `0x04` | low beam |
| `data[3]` | `0x80` | D/R drive-interlock display message when brake was not pressed first |
| `data[3]` | `0x20`, `0x40` | left/right indicator state; locally confirmed on the MOT Display together with hazard indication |
| `data[4]` | full byte | dashboard power display |
| `data[5]` | `0x01` | sport mode |
| `data[6]` | `0x02` | brake pressed |

This evidence reinforces that `data[4]` is a bidirectional dashboard power-display
value, not by itself proof of active charging. The current threshold-derived
`charging.isCharging` and inferred sign logic remain provisional compatibility
behaviour and must be replaced or confirmed using controlled traces and an
independent plugged/charging signal.

Display-CAN `0x603` may provide provisional compatibility charging power/state
only on a display-only installation. Display-CAN `0x604 data[4] bit 4` is a
disproven plugged candidate: an unplugged vehicle can report it as set. The
production decoder therefore discards `0x604` and never maps it to
`charging.plugged`. If either configured input uses Standard-CAN V1 Pioneer or
V2, the dual-CAN input layer additionally suppresses `0x603`; Standard-CAN then
exclusively supplies canonical plug, charge and compatibility-power values.

## Standard-CAN profiles

### Vehicle-generation and profile-selection boundary

Field evidence now shows that battery capacity is not a reliable decoder-profile
selector. A second vehicle from the newer generation requires
`standard-can-v2` despite having the small battery. At the same time, there are
non-Pioneer vehicles with the medium battery whose Standard-CAN behaviour still
matches the first-generation/Pioneer V1 decoder. The current working hypothesis
is that the transition may correlate with model year 2023, but this is not yet
confirmed and must not be automated.

Until the manufacturer provides an authoritative discriminator, profile selection
remains an explicit commissioning decision verified against plausible live data.
AWS builds publish the configured stable decoder keys as retained
`system/can1_profile` and `system/can2_profile` birth state. This makes remote
diagnosis possible without adding the fields to the live dashboard; the generic
AWS State ingestion stores them alongside `system/firmware_version`.
The project must clarify whether the generation can be identified reliably from
one or more of:

- VIN/chassis-number ranges;
- type approval or type-certificate data;
- production/model year;
- motor-controller generation;
- BMS hardware or software generation;
- a stable identification frame on Standard CAN.

The preferred result is a deterministic vehicle identifier or passive CAN signal,
not inference from battery size, marketing range or the Pioneer badge.

`standard-can-v1-pioneer-gen1-midrange` decodes the physically confirmed `0x18D` pack voltage,
current scale, derived power and plug/charge states. It also exposes the observed
but still provisional `0x4AD` cell pair. Pioneer-only `0x48D data[6]` is exposed
as the internal SOC candidate `bms/soc_internal`; `data[7]` is exposed separately
as `bms/soc_display` after matching the visible SOC through controlled driving,
rest and charging. Pioneer `0x18D data[7]` is explicitly not canonical SOC: an
on-vehicle WiCAN comparison held it at 100 while cockpit, Display-CAN and
`0x48D data[7]` agreed at 64/65. Neither Standard-CAN value replaces the
canonical Display-CAN `display/soc`.
`standard-can-v2` is now an independent
new-generation decoder based on the recovered source workbook and a 16,675-frame
capture initially obtained from a large-battery vehicle. A second new-generation
small-battery vehicle has since confirmed that V2 is not specific to the large
battery. It does not reuse the Pioneer `0x18D` or `0x4AD` layout.

| CAN ID | Standard-CAN V2 large-battery values | Evidence status |
|---:|---|---|
| `0x1B0` | bytes 2–3 pack mV, 4–5 minimum cell mV, 6–7 maximum cell mV; all big-endian | Source workbook plus plausible 47.317–47.326 V and 3,635–3,643 mV live values |
| `0x1B1` | bytes 0–1 SOC ×100 and 2–3 SOH ×100; big-endian | Source workbook plus 83 identical captured frames at 32.15% SOC and 97.01% SOH |
| `0x2BA` | bytes 0–1 signed big-endian battery current ×10 | Flespi source explicitly uses signed 16-bit big-endian; stationary sample -1.9 to -2.1 A supports `/10` |
| `0x60D` | byte 1 bit 3 (`0x08`) indicates physical cable presence | Confirmed by repeated unplugged and plugged-idle transitions with EVSE power both off and on |
| `0x610` | byte 0: `0x01` unplugged, `0x05` plugged-idle, `0x02` actively charging | Confirmed across plug, 6 A/8 A charging, charge stop and unplug transitions |
| `0x18D` | retained as raw discovery data only | Large-battery payload is incompatible with Pioneer scaling |
| `0x4AD` | not decoded | Absent from both available large-battery captures |

Pack power is derived from `0x2BA` current and fresh `0x1B0` voltage. Negative
current in the stationary capture is consistent with pack discharge, so vehicle
power retains the MOT convention `vehiclePower = -packPower`. Controlled 6 A and
8 A charging confirmed the positive pack-current direction and plausible derived
DC power; traction and regeneration still require a dedicated V2 road comparison.
The V2 decoder takes physical plug presence from `0x60D` and active charging from
the discrete `0x610` state, never from Display-CAN. Display-CAN `0x602` remains
the AWS `display/soc` source; the separately decoded BMS SOC never overwrites it.

The full measurement table, plausibility boundary and AWS topic contract are in
[Pioneer Standard-CAN decoder](pioneer-standard-can.md).

The supplied Teltonika Flexi configuration also identifies four ordered payload
slots containing candidate current, pack/cell voltage, SOH, SOC and unknown BMS
parameters. It does not associate those slots with CAN identifiers or provide all
required scaling, so those fields are deliberately not decoded.

A passive Pioneer capture on 2026-08-05 confirmed that both candidate identifiers
occur on Standard CAN. Repeated `0x18D` decoding produced approximately
53.020–53.059 V and 90% SOC; `0x4AD` produced 4,081/4,078 mV with a 3 mV delta.
These values are internally plausible and strongly support the proposed byte
order and units. They do not yet establish equality with Display-CAN SOC, accuracy
against an external measurement or applicability to another Microlino model.

A subsequent controlled Pioneer charging sequence separated wake, plug and active
charge states:

| State | `0x18D data[1..2]` signed LE | `data[6]` | Pack-voltage observation |
|---|---:|---:|---:|
| awake, unplugged | `FC FF` = -4 | `0x10` | approximately 53.0 V |
| plugged, not charging | `FC FF` = -4 | `0x20` | approximately 53.0 V |
| charging, 1,836 W measured AC input | about `70 00`–`76 00` = 112–118 | `0x20` | approximately 53.30–53.42 V |
| external AC removed, cable retained | `FC FF` = -4 | `0x20` | approximately 53.16 V then settling |

This strongly supports `data[6] & 0x20` as a plugged candidate and signed
little-endian `data[1..2]` as a charge-current or charge-power candidate. One
measured power level is insufficient to assign a physical scale. `data[0]`
covered nearly its full byte range during stable charging and is likely a rolling
counter or sequence value rather than the measurement itself.

During the same Pioneer capture, `0x101`, `0x107`, `0x1B0`, `0x1B1` and `0x2BA`
were not observed. `0x37F` was present but constant in the stationary test.

A second stable point was captured during charge taper at 98% Display-CAN SOC:
the charger measured 762 W gross AC input while signed `data[1..2]` ranged from
43 to 47 and pack voltage was approximately 53.2 V. Together with the earlier
1,836 W point at raw 112–118, both observations strongly support a provisional
scale of 0.3 A per raw unit:

- raw 115 × 0.3 A × 53.3 V ≈ 1,839 W DC;
- raw 45 × 0.3 A × 53.2 V ≈ 718 W DC versus 762 W measured AC input.

The remaining difference is plausible conversion loss and vehicle consumption.
Direct power at roughly 16 W per raw unit is numerically similar at this pack
voltage, but subsequent lower-SOC measurements at several charge settings matched
`raw × 0.3 A × pack voltage` to independent power references. The 0.3 A/unit
charging scale is therefore confirmed for Pioneer. During the 98% display reading, `0x18D data[7]` remained
90, proving that it is not Pioneer Display-CAN SOC even though an external V2
source identifies that byte as Display SOC on the other model.

At natural charge completion the displayed SOC reached 100%, measured AC input
fell to 0 W and the display switched off. Over the captured transition,
`data[1..2]` moved from `2D 00` (+45) to `FD FF` (-3) and remained stably -3 for
the following ten seconds. `data[6]` stayed `0x20` with the cable retained, while
`data[7]` stayed 90. This confirms that active charging can be distinguished from
plugged-idle using the signed current candidate and that a small negative idle
offset around -3/-4 must not be classified as discharge or charging.

A separate plug test with the mobile charger AC-side unpowered changed `data[6]`
from `0x10` unplugged to `0x20` plugged. The byte therefore reflects physical plug
presence without requiring an energized EVSE. Brief `0x04` transition values were
observed during connect/disconnect and must not be treated as stable states.

## External Standard-CAN V2 candidate map

Screenshots supplied from a separate V2 reverse-engineering effort identify the
following additional standard identifiers. Byte positions below are zero-based;
the source spreadsheet numbers them from one. They are discovery targets, not yet
active MOT decoder fields.

| CAN ID | Candidate bytes | Candidate meaning | Missing evidence |
|---:|---|---|---|
| `0x101` | byte 4 | positive power request | full label, unit and scaling |
| `0x1B0` | bytes 2–3 | pack voltage in mV | byte order |
| `0x1B0` | bytes 4–5 | minimum cell voltage in mV | byte order |
| `0x1B0` | bytes 6–7 | maximum cell voltage in mV | byte order |
| `0x1B1` | bytes 0–1 | SOC ×100 | byte order and live comparison |
| `0x1B1` | bytes 2–3 | SOH ×100 | byte order and live comparison |
| `0x2BA` | bytes 0–1 | battery current, likely scaled by 10 | signedness, byte order and exact unit |
| `0x37F` | bytes 2–3 | accelerator/power-pedal value | signedness, byte order, unit and scaling |

The accompanying Teltonika screen shows example converted values including
49,770 mV pack voltage, 3,819/3,847 mV cell extrema, raw SOC 5,254 and raw SOH
9,703. Those examples support `/100` interpretation for SOC/SOH, but the visible
Flexi conversion block orders its three `manual.can.hex.2` values as max cell,
min cell and pack voltage while the spreadsheet orders the `0x1B0` payload as
pack, min and max after two leading zero bytes. The missing Teltonika manual-CAN
slot configuration is therefore required before equating `hex.0..3` directly
with these CAN identifiers.

## Hardware decision

The bounded C6-001 result selects the nanoESP32-C6-N16 with two external
transceivers as the dual-CAN WiFi pilot path. WROOM and LilyGO remain supported
single-CAN alternatives. A second CAN bus on the classic-ESP32 LilyGO would require
an SPI controller such as MCP2515 and a new, physically verified pin plan; it is
not part of the current firmware capability.

## Related documents

- [Current CAN signal matrix — Display port, Standard-CAN V1/V2 and WiCAN Lite](can-signal-matrix.md)
- [Pioneer Standard-CAN passive diagnostic candidates](pioneer-standard-can-candidates.md)
- [CAN signal matrix — formatted PDF](can-signal-matrix.pdf)
- [CAN signal matrix — editable RTF source](can-signal-matrix.rtf)
- [Pioneer Standard-CAN decoder and charge evidence](pioneer-standard-can.md)
- [Firmware architecture](architecture.md)
- [Hardware comparison](../hardware/comparison.md)
- [Engineering backlog](../governance/ENGINEERING_BACKLOG.md)
