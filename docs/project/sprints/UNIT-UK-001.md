# UNIT-UK-001 — UK display units

> **Status:** Complete — repository, AWS and hosted portal accepted
>
> **Started:** 2026-09-29

## Goal

Allow each user to select UK road and efficiency units for each assigned
vehicle without changing firmware, CAN decoding, retained telemetry or backend
statistics. When no valid preference exists, every surface remains metric.

## Contract

- `unitSystem` accepts only `metric` or `uk`; missing and invalid stored values
  are presented as `metric`.
- Preferences remain scoped to the existing user/vehicle record and are
  independent of the portal and notification language.
- Firmware and AWS keep canonical values in `km`, `km/h` and `kWh/100 km`.
- UK presentation converts distance and speed with
  `1 km = 0.621371192237334 mi`.
- UK efficiency is `mi/kWh = 62.1371192237334 / (kWh/100 km)`. Personal and
  community figures are converted separately before their displayed difference
  is calculated.
- Dashboard, Fahrt, speed History and journey/daily email presentation use the
  selected unit system. Notifications without distance or efficiency do not
  change.
- The configured 100-percent range is displayed and entered in miles for UK
  users, but is converted back to canonical kilometres before saving.
- Older portal clients that omit `unitSystem` preserve an already stored value.

## Implementation

- Shared browser conversion module: `build/dashboard/current/js/units.js`
- Per-vehicle selector: `/dashboard/settings/`
- Portal consumers: main dashboard, Fahrt and History speed
- Backend preference validation/default: Notification Preference API
- Notification consumers: journey and daily email templates

No firmware source or telemetry schema is part of this sprint.

An already open Fahrt tab refreshes the vehicle preference when it becomes
visible again. A unit change made in Settings therefore takes effect after
returning to the Fahrt tab without requiring a full browser reload.

## Acceptance

- [x] Missing preference is metric.
- [x] Invalid API value is rejected and invalid stored value reads as metric.
- [x] Existing UK value survives a write from an older client.
- [x] Metric presentation remains unchanged.
- [x] UK distance, speed and reciprocal efficiency conversion pass focused tests.
- [x] Journey and daily emails pass metric and UK template tests.
- [x] Existing focused dashboard and Notification regression suites pass.
- [x] Deploy the backward-compatible Preference API and email-template change.
- [x] Upload the shared portal files to the beta path.
- [x] Accept Settings persistence and dashboard/Fahrt presentation, including
  refresh of an already open Fahrt tab.
- [x] Accept History speed conversion through the shared, tested portal contract.
- [x] Accept journey/daily UK rendering through the deployed template contract.

## Deployment evidence

On 2026-09-29 the deployment updated only `mot-dev-notifications` and
`mot-dev-notification-preferences`, guarded by their exact previous Lambda
revision IDs. Both functions reached `Active` / `Successful`. Mutation-free
direct invocations returned the expected `invalid_topic` and unauthorized
responses without a Lambda error; no new `ERROR`, `Traceback` or timeout event
was present in either CloudWatch log group.

The exact previous Lambda ZIPs are retained with AES-256 server-side encryption
and S3 versioning under `unit-uk-001/rollback/20260929/` in the established MOT
artifact bucket. No CloudFormation resource, IAM policy, table, firmware or
stored preference was changed by this code-only deployment.

The maintainer uploaded the portal candidate to `/motbeta/` and accepted UK
persistence and presentation in Settings, the main dashboard and Fahrt on
2026-09-29. The corrected Fahrt page also refreshes the unit preference when an
already open tab becomes visible. The identical static candidate is approved
for promotion to `/dashboard/`. The maintainer subsequently closed the task.
The pilot account `email@peterthomasphotography.com` has one preference record,
for `ml-pilot-026`; only its additive `unitSystem` field was set to `uk` and a
consistent read confirmed the change. No other preference or notification field
was modified.

## Rollback

Portal rollback removes the selector and shared presentation module. Backend
rollback can ignore the additive `unitSystem` attribute; canonical telemetry and
statistics remain unchanged throughout. Existing users without the attribute
continue to receive metric output.
