# MOT Display

> **Status:** 1.28-inch BLE pilot accepted; 1.85-inch stable published; LILYGO Long PROD REV01 physically accepted
>
> **Audience:** Pilot user, product evaluator, provisioner and maintainer
>
> **Last reviewed:** 2026-11-03

MOT Display is the local instrument of Microlino Open Telemetry. It presents
selected vehicle and adapter values directly in the vehicle without requiring
the MOT Portal, WiFi or an active Internet connection. It is an accessory to a
compatible MOT adapter, not a replacement for the adapter or the Microlino
instrument cluster.

## Product boundary

The maintained product path uses a bonded, encrypted BLE connection between one
MOT Display and one compatible nanoESP32-C6-N16 adapter. The adapter continues to
read both CAN buses passively and remains the authoritative decoder. MOT Display
only renders the bounded local BLE records that its own firmware supports.

- no vehicle control or CAN transmission;
- no WiFi password, AWS certificate or private key on the display;
- no MOT Cloud or Internet dependency for live local values;
- one persisted adapter assignment, with an explicit local re-pairing action;
- stale, missing or incompatible records are shown as unavailable rather than
  estimated;
- adapter and display firmware retain a versioned compatibility contract.

## Current product variants

| Variant | Hardware | Status | Role |
|---|---|---|---|
| MOT Display 1.28 | Waveshare ESP32-C6-LCD-1.28-B, SKU 35451 | Controlled pilot release; factory and update WebFlash paths active | Compact local instrument and emergency display |
| MOT Display Touch 1.85 | Waveshare ESP32-S3-Touch-LCD-1.85C V2 | Prototype; physical interaction and road/audio acceptance open | Larger touch-operated product direction |
| MOT Display Long | LILYGO T-Display-S3 Long, 3.4-inch touch | PROD REV01 accepted on three physical samples; USB installation accepted, WebFlash and BLE OTA not yet qualified | Microlino-style wide local instrument with optional emergency view |
| Standalone Display-CAN | 1.28-inch board plus receive-only CAN harness | Prototype accepted and frozen | Engineering fallback study; not a maintained product path |

## Displayed information

The 1.28-inch BLE release provides a state-dependent set of local pages. Values
appear only when the paired adapter supplies fresh compatible evidence.

- driving view with SOC, speed, signed traction/recuperation power and range;
- left/right/hazard indication, parking brake and accepted local warning states;
- current journey, battery and charging information supported by the adapter;
- adapter status including active network profile, local IP and MOT Cloud state;
- optional vehicle-board information supplied by the adapter, including a
  qualified 12-V monitor's current/minimum/maximum voltage;
- automatic driving/charging home-page selection and bounded stale-data handling.

An additive candidate can return the portal's learned range profile to the
vehicle adapter. The adapter validates and persists that vehicle-scoped profile,
combines it with current SOC and sends only the resulting range/target/source in
a fresh optional BLE record. MOT Display never persists this cloud-derived
telemetry. A display moved to another adapter therefore receives the new
adapter's profile, while an expired or missing profile uses the established
local fixed-range fallback. On the Long candidate, a cloud-derived target label
is green; the fallback remains neutral.

Unlike the portal, MOT Display receives no retained AWS measurement timestamp.
It validates the live BLE stream using packet reception and source age: normal
telemetry expires after about 2.5 seconds and status records after about 3.5
seconds. An expired value becomes unavailable or a connection state; the display
does not retain it with a date or long-term age. A portal-style
`Stand: date · stale` line would require both an extended BLE contract and a
reliable display clock.

The additive vehicle-board record now carries four independently assigned
tyre-pressure positions. In the controlled B.025 pilot, real values from two
decoded BLE sensor families are accepted only when identity, protocol and wheel
assignment match. The 1.28-inch display has a compact tyre/12-V page; DualEye
and the 1.85-inch candidate use the same thresholds and stale/unavailable rules.
This remains a controlled pilot rather than a generally released TPMS product.

The 1.85-inch touch prototype additionally evaluates local language and unit
settings plus a manual optical/acoustic speed warning. Those functions are not
yet part of the released 1.28-inch product contract.

## Installation and updates

Authenticated and explicitly approved pilot users install MOT Display through
the controlled portal WebFlasher in Chrome or Edge on a desktop operating
system. Android, iOS, Safari and Firefox are not supported Web Serial targets.

The portal separates two safety modes:

1. **First installation** replaces the Waveshare factory demo with the complete,
   reviewed MOT layout at address `0x0`.
2. **Application update** writes only at `0x10000` after the browser has verified
   the MOT layout marker, target identity and partition-table hash.

Both paths use an expiring administrator grant, immutable private artifact,
target-specific manifest and SHA-256 verification. The portal does not accept an
arbitrary local firmware file or offset. See
[DISPLAY-WEBFLASH-001](../project/sprints/DISPLAY-WEBFLASH-001.md) for release
and audit evidence.

For the 1.85C, the canonical first-install package must carry the same
application bytes as the current production release. The prepared
`MOT-DISPLAY-1.85-0.5.1` factory package combines the accepted 16-MB boot chain
and A/B partition table with the exact private OTA application (application
SHA-256 `c12ecceaa4cb798e800f61ff0a10e6981f87bbdac8db09c9bbf85d0bb6a77b83`).
Its full-install SHA-256 is
`8441dadf60722acf35b7d1d6e71b01851586ae5ee0c0a6b19211f1947496bc24`.
Change Set `webflash-display-185-0-5-1-20261106` activated the package in the
controlled WebFlash catalog without resource replacement. Grant activation
remains a separate controlled operation; existing grants were not migrated.

### Display-initiated BLE updates

The 1.85-inch candidate additionally contains a display-owned BLE update
receiver. First installation still requires the WebFlasher. Once installed, the
display can discover one immutable, target-specific successor image exposed by
its bonded adapter and start the update locally from the MOT Status page. The
transfer is allowed only on the encrypted GATT connection, writes the inactive
application partition, validates every BLE record and the complete SHA-256 hash,
and selects the image only after the full verification succeeds. AWS neither
starts nor transports this update.

This is deliberately a local service action, not an automatic background
update. On the 1.85-inch candidate, holding touch or the side key for ten seconds
on `MOT STATUS` starts an offered update; the existing three-second action keeps
its re-pairing meaning. The adapter build currently carries only the exact
1.85-inch target image to keep flash growth bounded.

The S3 Long status versions subpage shows the display and adapter firmware
alongside VCU, IPC and BDU. The 1.85C shows the adapter firmware with VCU, IPC
and BDU on its existing Software Versions page. The adapter firmware is read
once per BLE connection via an optional encrypted characteristic. Older adapter
firmware and disconnected displays show `--` for that field. Vehicle version
fields show `--` when their BLE record is unavailable or the corresponding
validity bit is clear.

The display also reports its actually running target and firmware version back
to the bonded adapter over an encrypted additive characteristic. The adapter
forwards a changed value, or a daily refresh, to AWS. The authenticated portal
shows the last confirmed display type and firmware in Adapter Information;
absence remains `--` for older pairs.

The common receiver also build-qualifies on DualEye and leaves enough A/B flash
space there, but a DualEye image is not yet bundled or offered. The 1.28-inch
non-touch target compiles with the receiver but its current partition layout has
only about 1.31 MB per application slot and is already about 82 percent full.
BLE OTA therefore remains disabled for that target until a separately accepted
factory repartitioning path exists.

The local OTA implementation is physically accepted on the 1.85-inch target.
The v1 path passed a deliberately interrupted transfer with verified rollback;
the faster v2 path then transferred PRE42 completely in about five minutes,
validated the complete image, rebooted and restored normal telemetry. This is a
qualified 1.85-inch capability, not an update route for DualEye or the 1.28-inch
target. Public WebFlash catalog activation remains a separate release action.

Stable `MOT-DISPLAY-1.85-0.4.1` is now published both as a full WebFlash
factory image and as the byte-identical local update embedded in N16 REV61.
The remaining physical product check is the installed PRE42 display's local
upgrade through REV61 and restoration of its normal telemetry link.

## Pairing and operation

Initial pairing should be performed near the intended adapter. A factory-reset
display opens a bounded pairing window and persists the first compatible bonded
adapter. Later scans ignore other nearby MOT devices. Re-pairing requires the
documented local service action; it is not triggered remotely by AWS or the
portal.

The display is powered through its USB-C input. The supported BLE product does
not require an OBD connection. Vehicle and adapter power design remain separate
from the display supply.

## Compatibility and safety

The display owns its rendering boundary. New adapter fields and screens are
additive and become visible only when display firmware declares support. Older
display releases keep their known pages and reject or ignore unsupported
extensions. A mixed adapter/display pair that changes a fixed BLE record layout
must be updated as a reviewed pair.

The direct Display-CAN prototype is documented separately for engineering
reference in [Standalone Display-CAN wiring](mot-display-standalone-can.md). It
is not a second supported customer installation path and must not be presented
as an alternative to the BLE product.

## Related documents

- [MOT Display firmware](../../firmware/mot-display-c6/README.md)
- [Controlled MOT Display WebFlash](../project/sprints/DISPLAY-WEBFLASH-001.md)
- [Display-initiated BLE OTA](../project/sprints/DISPLAY-BLE-OTA-001.md)
- [LILYGO T-Display-S3 Long PROD REV01](../project/sprints/DISPLAY-S3-LONG-001.md)
- [LILYGO T-Display-S3 Long PROD REV02](../project/sprints/DISPLAY-S3-LONG-002.md)
- [Display safety and warning states](../project/sprints/DISPLAY-SAFETY-001.md)
- [Manual speed-warning prototype](../project/sprints/DISPLAY-SPEED-001.md)
- [Hardware overview](overview.md)
- [Local 12-V battery and tyre-pressure sensors](local-vehicle-sensors.md)
- [Current validated project status](../governance/CURRENT_STATUS.md)
