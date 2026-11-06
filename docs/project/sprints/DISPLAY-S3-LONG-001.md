# DISPLAY-S3-LONG-001 — LILYGO T-Display-S3 Long

**Status:** Complete — PROD REV01 accepted on all three samples

**Release:** `MOT-DISPLAY-S3-LONG-PROD-REV01`
**Completed:** 2026-11-03

## Objective

Qualify the LILYGO T-Display-S3 Long as the rectangular MOT Display variant with
the established encrypted BLE adapter contract, Microlino-style touch menu,
driving and charging presentation, adapter status, manual speed warning and a
locally enabled emergency instrument view.

## Accepted behavior

- BLE pairing, reconnect and live adapter data operate with the current adapter.
- Driving, charging, vehicle, journey, status, settings, speed-warning and MOT
  presentation pages operate physically.
- Charging automatically becomes the home presentation while charging.
- Charging mode dims the backlight after two minutes; the first touch only wakes
  the panel, and return to driving restores normal brightness.
- A five-second hold on the left part of the driving home page enables or exits
  the persistent emergency view. Its accepted initial scope is speed, direction
  indicators and parking brake.
- The SY6970 status output and its 40-second register watchdog are disabled, so
  the bright green board LED remains off without affecting ESP32 supervision or
  charging.
- Fresh AXS15231B samples require chip select to stay asserted during hardware
  reset; the production board initialization includes that requirement.

## Release evidence

The identical 1,642,256-byte application image with SHA-256
`98e509243a43ba46b06c0ec638fbfef37412404e81efdf55abc644fc5b3b621e`
was installed as a complete USB image and cold-started successfully on all three
available physical samples. This includes the sample that previously required a
factory gallery recovery image; REV01 now initializes it directly without a
sample-specific prerequisite.

The following are deliberately not claimed by this closure and remain separate
qualification work:

- physical tyre-pressure values through the adapter;
- physical 12-V battery-monitor value and history through the adapter;
- first installation through the controlled WebFlasher;
- an adapter-bundled BLE OTA update to this target.
