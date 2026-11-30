# Project Poster

> **Status:** Current marketing summary
>
> **Last reviewed:** 2026-10-28

The project poster summarizes the current high-level MOT architecture and the
validated pilot status. It is deliberately less detailed than the engineering
architecture pages and must not be used as runtime or release evidence.

![Microlino Open Telemetry architecture and status poster](../assets/images/branding/poster-v2.0.0.svg)

![Microlino Open Telemetry portal and onboarding poster](../assets/images/branding/poster-v2.0.0-page-2.svg)

![MOT Platform, MOT Lite and MOT Display product sheet](../assets/images/branding/mot-product-sheet-2026-10.svg)

The first page explains the telemetry architecture and project status. The second
page presents the portal and the controlled beta onboarding journey from invitation
and single-use claim proof to authorized live telemetry.

## Website summary

### Hardware and vehicle integration

Passive Microlino CAN telemetry on ESP32-WROOM and LilyGO T-A7670G, plus a bounded
nanoESP32-C6-N16 pilot with two simultaneous CAN inputs. The targets share the
same telemetry and decoder core; optional GPS is supported, and LilyGO can fall
back from WiFi to LTE.

### Local-first operation

The device-local WebUI remains available for setup, diagnostics, recovery and
local OTA. Cloud or portal outages do not remove the local administration path.
The optional ABRP integration is a separate direct path from the firmware to the
ABRP telemetry API over WiFi; it does not pass through the MOT cloud or portal.
Secure local MQTT is another independent output, using MQTT/TLS, broker
authentication and device-specific credentials. The bounded local journey journal
preserves completed journeys during Internet outages for controlled replay after
reconnect; its field rollout remains tracked by JNY-OFFLINE-001.

### Products

**MOT Platform** is the extensible full platform for Dual-CAN variants, cloud and
local integrations, portal history, journeys and notifications. **MOT Lite** is a
separate reduced product line on finished original WiCAN hardware, intended as a
simple entry point with one passive Standard-CAN bus and the essential Microlino
values. **MOT Display** is the local companion instrument for a compatible MOT
adapter. Its maintained 1.28-inch path receives fresh values over bonded,
encrypted BLE and operates without WiFi or an active Internet connection. The
larger 1.85-inch touch display remains a prototype.

The compatible adapter can additionally own locally assigned vehicle sensors.
A BM2/BM6-family 12-V battery monitor has a controlled pilot path for current,
minimum/maximum and bounded history values. The controlled B.025 TPMS path now
scans two decoded BLE families, persists four explicit wheel assignments and
publishes fresh pressure with age semantics to MOT Display, AWS and local MQTT.
Portal preferences separately control the daily email and SMS channels; the
accepted pilot uses email only. Mounted-wheel drive, reference-gauge and wider
product acceptance remain open.

The dedicated product sheet is intentionally clearer than the architecture
poster: it compares customer-facing roles and product boundaries without turning
prototype functions into release claims. Its source of truth is
[MOT Display](../hardware/mot-display.md) together with the current governance
status.

### Secure portal and cloud

Each device connects to AWS IoT with its own X.509 identity. The hosted portal
uses Cognito sign-in, server-side vehicle authorization, authenticated REST and
WebSocket access, live telemetry and bounded history.

## Website status block

### Pilot live — next milestones in progress

- `v1.0.0-rc.1` is published and the reviewed pilot portal is deployed at
  `/dashboard/`.
- ESP32-WROOM over WiFi and LilyGO WiFi-to-LTE fallback have been physically
  validated with unique device identities.
- Controlled two-user vehicle isolation, device claiming, live telemetry and the
  bounded history path have passed hosted checks.
- MOT Display 1.28 has a controlled factory-install and application-update path;
  the 1.85-inch touch product remains in physical prototype testing and adds a
  build-qualified, display-initiated BLE update candidate with physical success
  and interruption acceptance still open.
- Next: complete the remaining field acceptance, extend LTE qualification and
  add ownership transfer/recovery before wider production use.

## Maintenance rule

Before publishing an updated poster or status block, compare it with
`docs/governance/CURRENT_STATUS.md` and `docs/governance/WORK_ORDER.md`. Avoid
future dates and capability claims that do not have current repository evidence.
