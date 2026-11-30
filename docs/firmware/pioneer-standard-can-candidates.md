# Pioneer Standard-CAN passive diagnostic candidates

> **Status:** VCU software version physically confirmed across Standard-CAN,
> Display-CAN and cockpit display; temperature candidates remain unconfirmed
>
> **Safety boundary:** Passive reception only. No OBD, UDS, PID or other CAN
> request is part of this work package.

## Purpose

An external DBC-style Microlino forum record lists additional cyclic 11-bit
Standard-CAN frames. The record is useful discovery evidence but does not identify
its exact vehicle generation, software level or validation method. Names, byte
orders, scales and physical units therefore remain candidates until a controlled
MOT capture correlates them with an independent reference.

The first bounded B.025 investigation covers only `0x105` temperatures and the
VCU version on `0x700` Standard-CAN and `0x606` Display-CAN. All other fields
below are documented without being added to product decoding or cloud telemetry.

## Physically confirmed VCU software version

On 2026-10-23 the dedicated B.025 adapter passively received both version frames
without any diagnostic request or touch-display interaction. Each identifier was
observed 26 times at approximately one-second cadence with a stable, byte-identical
payload:

```text
Standard-CAN 0x700: 17 07 85 00 5D 07 00 00
Display-CAN  0x606: 17 07 85 00 5D 07 00 00
```

The candidate layout `major=data[1]`, `minor=data[0]` and little-endian
`build=data[4..5]` decodes this as `7.23.1885`. The maintainer compared that
value with the vehicle's touch-display version page and confirmed an exact match.
The field is therefore a confirmed **VCU software version** on the tested
Pioneer. No hardware-version meaning is established.

The two frames are cyclic broadcasts. Opening the version page is not required
to make either frame appear.

## Passive IPC and BDU version candidates

The same B.025 capture on 2026-10-23 found both requested version byte sequences
on Display-CAN without transmitting a CAN request:

```text
Display-CAN 0x604: 64 1C DB 6A 10 01 03 00
Display-CAN 0x0AC: 01 01 00
```

`0x604` was observed at about 20 Hz. Its first byte changed during the capture
(`0x64` to `0x7B`), while the trailing `01 03 00` remained present; this is a
strong candidate for **IPC software version 1.3.0** embedded in a mixed-purpose
frame. `0x0AC` was observed at about 1 Hz with the complete three-byte payload
`01 01 00`, making it a strong candidate for **BDU software version 1.1.0**.

Both assignments remain candidates until compared with the corresponding values
shown by the vehicle display or a second vehicle/software level. The byte
sequences themselves are physically confirmed on the tested Pioneer.

These two passive software-version fields are scheduled for the next production
C6 firmware increment. Publication must retain the raw payload and source ID,
must not imply a hardware version, and must not add any diagnostic CAN request.

## First B.025 validation set

| Bus and CAN ID | Candidate layout | Validation requirement |
|---|---|---|
| Standard-CAN `0x105` | bytes 0–1 little-endian: motor temperature, `raw × 0.0178 - 21.5 °C`; bytes 4–5 and 6–7 little-endian: two power-electronics temperatures, `raw × 0.016 - 14 °C` | Capture cold start, warmed drive, rest and charging. Confirm plausible ambient start, smooth thermal response and no counter-like behaviour. |
| Standard-CAN `0x700` | byte 1 major, byte 0 minor, bytes 4–5 little-endian build | **Confirmed** as VCU software version `7.23.1885` on the tested Pioneer |
| Display-CAN `0x606` | same field positions as `0x700` | **Confirmed** byte-identical with `0x700` and the touch-display value |

The source labels both version layouts as **VCU software version**, matching the
physical result. It provides no evidence that either frame contains a hardware
revision. The bounded MOT diagnostic output retains its candidate label and full
raw payload until the field is deliberately promoted into a production decoder.

## Charging and BMS candidates retained for later work

| CAN ID | External candidate | Current MOT treatment |
|---:|---|---|
| `0x014` | three-byte BMS status, present only with the charge cable connected | Document only |
| `0x120` | BMS frame present only during charging; bytes 0–1 candidate charge current at `0.001 A/bit` | Document only |
| `0x121`, `0x122` | two-byte BMS frames present only during charging | Document only |
| `0x103` | pack-voltage, current/torque and motor-speed candidates | Document only |
| `0x1FF` | two pack-voltage candidates plus a current/torque candidate | Document only |
| `0x4AD` | two coarse 48-V values at `0.013158 V/bit` | Conflicts with MOT's still-provisional cell-pair interpretation; retain raw values and do not change production semantics without controlled evidence |
| `0x57F` | heating-related byte | Document only |

The external record does not include the physically confirmed Pioneer `0x18D`
layout. This omission is further evidence that the record is incomplete or may
represent another software or vehicle generation.

## Power-state candidates retained for later work

`0x38D`, `0x58D`, `0x60D` and `0x70D` are described as appearing while the vehicle
goes to sleep. `0x0FF` contains a seconds candidate and `0x080` is labelled as a
10 ms synchronization frame. These descriptions are retained for future passive
power-state correlation only. In particular, the `0x60D` description must not be
generalized to Standard-CAN V2, where controlled MOT evidence already confirms a
plug-presence bit.

## B.025 diagnostic operation

The dedicated `nanoesp32c6-n16-soc-diagnostic` image enables the additional
RAM-only VCU recorder. Both CAN controllers remain in `TWAI_MODE_LISTEN_ONLY`,
have no transmit queue and use accept-all receive filters.

Serial commands:

```text
vcu reset
vcu dump
version search
```

`vcu reset` clears only the three in-memory observations. `vcu dump` prints frame
counts, first/last timestamps, complete first/last payloads, per-byte minima and
maxima, the changed-byte mask and candidate conversions. Nothing is written to
NVS or published to AWS. The optional adapter-to-display BLE server is disabled
in this RAM-heavy diagnostic image; it is not required to observe Display-CAN.
AWS IoT is likewise excluded so its TLS session cannot compete with the capture
for RAM. Existing credentials and configuration remain stored unchanged.
`version search` scans only the latest already-received 11-bit payload for every
CAN ID in RAM for the IPC `1.3.0` and BDU `1.1.0` layouts; it does not send a CAN
frame.

## Acceptance boundary

The candidates may be promoted only after:

1. `0x105` is seen on Standard-CAN with eight-byte payloads across multiple
   vehicle states;
2. all three converted temperatures remain physically plausible and correlate
   with warm-up and cool-down;
3. repeat temperature captures establish stability across adapter and vehicle
   restarts.

The VCU-version comparison has passed. Temperature promotion remains blocked by
the outstanding `0x105` evidence; no new temperature product value, MQTT topic,
AWS field or display field is defined.

On 2026-10-23 the `0x105` check was repeated after the maintainer switched the
vehicle on. A fresh RAM-only capture received more than 28,000 error-free
Standard-CAN frames in approximately 30 seconds but no `0x105` frame. The
candidate temperatures therefore remain absent on this Pioneer/software level
even in that powered state and are not part of the next firmware increment.
