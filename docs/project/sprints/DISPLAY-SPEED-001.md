# DISPLAY-SPEED-001 — Manual speed warning

> **Status:** Repository and USB candidate complete; road acceptance open
>
> **Started:** 2026-10-15

## Goal

Add a deliberately manual, display-local speed warning to the Waveshare
ESP32-S3-Touch-LCD-1.85C V2 prototype. The adapter, BLE protocol, AWS and
1.28-inch display remain unchanged.

## Contract

- The second page offers `30`, `50`, `60`, `80`, `OFF` and sound mute.
- Touch and the GPIO0 side key retain page navigation; selecting an option
  returns immediately to the driving page.
- Limits use the active presentation unit. Vehicle speed remains canonical
  km/h on BLE and is converted only by the display.
- Warning begins only after 1.5 seconds continuously above the selected limit
  plus 2 km/h at 30 or 3 km/h at higher limits. The tolerance is converted for
  UK presentation rather than reinterpreted as mph.
- The primary warning is a blinking orange/red ring around speed. A short
  repeated beep through the onboard ES8311/I2S audio path is secondary and can
  be muted.
- Limit and mute state persist in display NVS. They are intentionally not
  synchronized to the adapter or portal.
- Audio failure is fail-soft and must never suppress the optical warning.

## Implementation

- Candidate: `MOT-DISPLAY-1.85-0.4.1-PRE12`
- PRE7 also aligns the touch prototype with the current 1.28-inch journey,
  traction-battery and charging screens and its state-dependent charging home.
  The speed-control page remains second in normal driving order.
- Audio: 24 kHz, 16-bit mono; GPIO2 MCLK, GPIO48 BCLK, GPIO38 LRCK, GPIO47
  data out and GPIO15 amplifier enable.
- No adapter firmware, cloud resource or WebFlash target is part of this
  prototype sprint.

## Acceptance

- [x] S3 PlatformIO build passes.
- [x] PRE6 full USB flash and image verification pass on the prototype.
- [x] PRE6 display restarts and resumes BLE scanning.
- [x] Manual speed warning accepted physically.
- [x] PRE7 USB flash, image verification and BLE reconnection.
- [x] PRE8 build, USB flash, image verification and BLE reconnection.
- [x] PRE9 large arrow-symbol build, USB flash and image verification.
- [x] PRE9 full-image flash and verification on two additional 16 MB pilot
  displays (`b8:1f:3f:d1:e4:cc`, `b8:1f:3f:cf:86:a0`).
- [x] PRE10 build with separate green active-WiFi and connected-AWS labels.
- [x] PRE11 build with persistent adapter-owned last-charge presentation.
- [x] REV45 adapter and released 1.28-inch compatibility builds pass.
- [x] PRE12 journey altitude/ascent/descent and REV46 compatibility builds pass.
- [ ] PRE10 USB flash and physical status-colour acceptance.
- [ ] PRE11 USB flash and completed-charge persistence acceptance.
- [ ] PRE12 physical journey-altitude layout and road acceptance.
- [ ] PRE8 physical charging/status/settings/layout acceptance.
- [ ] Touch/key choice layout accepted on the physical display.
- [ ] 1.5-second optical warning and tolerance accepted in motion.
- [ ] Audible warning and mute accepted in the vehicle.
