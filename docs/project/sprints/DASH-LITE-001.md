# DASH-LITE-001 — MOT Lite Dashboard

> **Status:** Accepted
>
> **Last reviewed:** 2026-09-24

## Objective

Add a deliberately small **MOT Lite** page to the existing authenticated portal.
The first increment remains reachable from the main dashboard; a later product
surface may add its own settings and independent navigation.

## Telemetry boundary

The page follows the `MOT-LITE-WICAN-001-REV11` decoder/cloud contract and
renders only:

- Pioneer V1 `bms/soc_display` or V2 `bms/standard_soc`, selected by newest valid
  evidence without mixing the decoder identities;
- `bms/vehicle_power_w` with consumption, recuperation, charging and ready modes;
- `bms/pack_voltage`, `bms/pack_current`, `bms/pack_power_w`, V1
  `bms/soc_internal` and V2 `bms/soh_percent`;
- provisional `bms/cell_min_mv`, `bms/cell_max_mv` and `bms/cell_delta_mv`;
- `charging/plugged` and `charging/is_charging`;
- `status/online` and `system/heartbeat` for adapter reachability; and
- REV10 `system/device_id`, `system/board`, `system/firmware_version`,
  `system/can1_profile`, `system/can2_profile` and `system/ip_address`.

Speed, odometer, range, GPS, journey aggregation, temperature and History remain
absent because the WiCAN decoder does not provide them. Raw unlabelled cell A/B
candidates also remain diagnostic-only.

## Implementation

The responsive page lives at `build/dashboard/current/lite/`, reuses Cognito,
the authorized AWS provider, vehicle selection and the shared German, English,
French and Italian catalog, and adds a visible main-dashboard navigation entry.
REV11 expands only the WiCAN periodic publisher and its local JSON status; it
does not change backend APIs, authorization or the existing dashboard and Fahrt
data paths.

The accepted desktop detail layout remains unchanged. A separate
`build/dashboard/current/lite/drive/` view provides the compact in-vehicle
surface instead of making the detail dashboard conditional on screen size. Its
first smartphone viewport contains only live power/flow, decoder SOC,
plug/charge state, pack voltage/current and connection freshness. It reuses the
existing resilient Screen Wake Lock behavior, including explicit release/retry
and reacquisition after returning to the visible page. The planned 12-V board-
network voltage is deliberately outside this sprint and is not shown or inferred.

## Acceptance

- focused source-contract test passes;
- existing dashboard localization, authentication and WiCAN contracts remain
  green;
- JavaScript syntax and repository whitespace checks pass;
- desktop detail layout is accepted;
- hosted smartphone acceptance of the separate MOT Lite Fahrt view passed on
  2026-09-24; both desktop detail and smartphone Fahrt layouts are accepted.
