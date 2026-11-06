# DISPLAY-RANGE-001 — vehicle-owned learned range on MOT Display

> **Status:** AWS publisher, B.001 policy/firmware and Long display deployed; learned target-SOC field test passed
>
> **Last reviewed:** 2026-11-04

## Goal

Return the optional learned AWS range forecast to the MOT adapter and display
without making the display an owner of retained telemetry. The operational
profile follows the adapter's configured `vehicleId`, so a different display
bonded later receives the same vehicle result.

## Contract

1. An authenticated OWNER request to
   `GET /api/vehicles/{vehicleId}/range-forecast` calculates the existing
   30-day forecast and publishes a retained version-1 profile to
   `mot/<vehicleId>/range/profile/v1`.
2. A VIEWER may read the endpoint but cannot publish a device profile.
3. The N16 policy grants subscribe/receive only for its own exact vehicle topic.
4. The adapter validates vehicle ID, version, monotonically non-decreasing
   revision, km/SOC bounds, target SOC, confidence and expiry. It persists only
   the last accepted profile in NVS.
5. The adapter combines the profile with current local SOC and exposes a new
   encrypted optional 16-byte `RangeEstimateV1` BLE characteristic.
6. Displays keep that packet only in RAM and expire it after 3.5 seconds. Fixed
   `TelemetryV1` is unchanged and remains the local fixed-range fallback.
7. Long PRE5 prefers a fresh cloud result. Its extended driving panel keeps the
   compact range summary on the left and renders `km bis N%` (or `mi to N%`) as
   a small green heading above the large numeric range on the right; a local
   fallback remains neutral.
8. The Long `Fahranzeige` uses the same cloud-first range selection. Its
   turn indicators, speed, power, SOC, gear and auxiliary state are rendered as
   individually positioned widgets across the available panel instead of one
   compact multiline label.

## Safety and compatibility

- no CAN or vehicle-control transmission;
- no AWS credential or profile stored on the display;
- invalid or expired cloud data cannot replace the local fallback;
- older adapters do not advertise the feature, and older displays ignore the
  additive characteristic;
- this bounded retained topic is not the general remote-configuration or OTA
  mechanism.

## Validation

- Vehicle API authorization, retained-publication, IoT bootstrap policy and
  display layout contracts: passed (54 focused tests).
- Bootstrap/presence shell syntax: passed.
- `lilygo-t-display-s3-long`: build passed, 1,652,509 bytes / 25.2% application
  flash and 112,040 bytes / 34.2% RAM.
- `nanoesp32c6-n16`: build passed, 3,490,968 bytes / 66.6% application flash and
  79,688 bytes / 24.3% RAM.
- The follow-up Long layout build passed at 1,653,221 bytes / 25.2% application
  flash and 112,072 bytes / 34.2% RAM. The N16 elapsed-time correction build
  passed at 3,491,012 bytes / 66.6% application flash and 79,696 bytes / 24.3%
  RAM.
- Foundation Change Set `display-range-001-20261104` reached `UPDATE_COMPLETE`;
  its follow-up `display-range-001-retain-20261104` added the AWS-required
  `iot:RetainPublish` action to the same exact range-profile topic.
- A live OWNER smoke test returned HTTP 200 and published a retained valid
  version-1 profile for `pioneer` with `adapterProfilePublished=true`.
- The 1,652,509-byte Long candidate was written to the connected ESP32-S3 and
  every flash segment passed esptool hash verification. The connected ESP32-C6
  adapter was identified separately and was not written.
- Field-test adapter B.001 is Thing `mot-esp32c6-daa280` mapped to `pioneer`.
  Its IoT policy version 5 is the active default and adds only exact
  Subscribe/Receive access to `mot/pioneer/range/profile/v1`; all existing
  History, Journey and Charge Backfill ACK paths remain present.

## Remaining acceptance

- interrupt AWS and verify adapter persistence, then verify expiry returns to
  the local fallback;
- bond a second display to the same adapter and confirm the profile follows the
  adapter rather than the first display.
