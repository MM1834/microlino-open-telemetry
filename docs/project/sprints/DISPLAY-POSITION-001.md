# DISPLAY-POSITION-001 — Position and elevation on MOT Display

**Status:** Accepted
**Started:** 2026-11-03

## Objective

Add one consistent `POSITION` page to the maintained MOT Display variants. Show
current GNSS altitude, journey ascent/descent, coordinates, fix validity and
bounded source age without enlarging or slowing the existing 5 Hz driving
records.

## Compatibility contract

- Keep `TelemetryV1`, `DrivingStatusV1` and `JourneyAltitudeV1` byte-identical.
- Retain the existing 16-byte journey-altitude record for older displays.
- Add an optional encrypted `LocationV1` characteristic advertised through a
  new capability bit. Older adapters omit it and newer displays fail closed;
  older displays ignore it.
- Publish the 20-byte location snapshot at the existing one-second optional
  cadence, independently of the 200 ms driving channel.
- Encode latitude and longitude as signed integer microdegrees; include flags,
  sequence, source age and CRC-16.

## Display scope

- LILYGO Long: dedicated menu tile and wide position page.
- Waveshare 1.85C: dedicated round position page.
- DualEye: dedicated right-hand page while the normal left home remains fixed.
- 1.28 non-touch: compact page in the existing rotation cycle.

Every page must distinguish no GPS, waiting for fix and stale data. Coordinates
must not be synthesized from AWS or retained after the local record expires.

## Acceptance

- focused protocol/compatibility tests and all four display builds;
- adapter build with no material change to the 5 Hz notification cadence;
- physical BLE read-back from a GPS-equipped adapter;
- layout acceptance on each display class.

## Implementation status

- `LocationV1` contract, capability bit and encrypted characteristic are
  implemented additively.
- The adapter publishes the GPS snapshot with the one-second optional records;
  the 5 Hz telemetry and driving records remain unchanged.
- Position pages are implemented for LILYGO Long, Waveshare 1.85C, DualEye and
  Waveshare 1.28 non-touch.
- Canonical adapter and all four display targets build successfully. The final
  adapter validation used a separate PlatformIO cache from LILYGO Long because
  those targets intentionally depend on different ESP32 platform generations.
- B.025 and LILYGO Long Display 2 were flashed without erasing their retained
  configuration. The adapter advertises capabilities `0x1fff`, the encrypted
  BLE session remains connected and its notification counters advance.
- The connected GNSS receiver is detected and NMEA input is active. The
  position page and displayed altitude were accepted with a real vehicle fix on
  2026-11-03.
- The altitude-valid flag remains quality-gated in the adapter by a current
  position/altitude sample, at least six satellites and HDOP at or below 5.0.

## Validation evidence

- Contract checks: 3/3 passed (`tools/tests/test_display_position_contract.py`).
- Builds passed: `lilygo-t-display-s3-long`,
  `waveshare-esp32-s3-touch-lcd-185c-v2`,
  `waveshare-esp32-s3-dualeye-touch-lcd-128`, and
  `waveshare-esp32-c6-lcd-128`.
- Canonical `nanoesp32c6-n16` passed from the same source state and embeds the
  newly rebuilt 1.85C OTA receiver image.
- The existing 5 Hz telemetry/driving records are unchanged; `LocationV1` is
  carried only by the optional one-second channel.

## Physical test procedure

1. Use one fixed adapter/display pair for the complete test run. The adapter
   intentionally retains only the most recently paired display; pairing a
   different display invalidates the former pairing and is not a position-link
   failure.
2. Confirm the normal driving and status pages first, then open `POSITION`.
3. Test outdoors with a valid GNSS fix. Verify coordinates, altitude, fix state
   and source age while stationary and while driving.
4. Interrupt GNSS reception and verify that the page changes to stale/no-fix
   instead of retaining apparently current coordinates.
5. Repeat the layout check on LILYGO Long, Waveshare 1.85C, DualEye and
   Waveshare 1.28 non-touch; re-pair deliberately when changing displays.
