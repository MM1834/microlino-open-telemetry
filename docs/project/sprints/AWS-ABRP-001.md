# AWS-ABRP-001 — vehicle-scoped AWS-to-ABRP SOC bridge

> **Status:** Complete — manual SOC portal and ABRP path accepted
>
> **Target:** `ml-pilot-027`
>
> **Owner account:** `be07@microlino-open-telemetry.ch`

## Objective

Relay only the freshest canonical SOC already accepted by MOT Cloud to the
vehicle's ABRP account. The bridge must not place ABRP secrets on the adapter,
change firmware, alter the shared State-Ingest path or affect another vehicle.

The accepted follow-up also relays the authoritative charging and plugged state
from MOT Cloud without adding speed, position, power or another telemetry field.

After the VCU incident, the owner decided to keep the MOT adapter inactive for
this vehicle. The accepted safety-preserving follow-up therefore permits a
periodic manual SOC entry in the authenticated portal, controlled by a
vehicle-scoped deployment flag.

## Design

- one isolated SAM/CloudFormation stack under `cloud/aws/abrp-bridge`;
- an EventBridge invocation at most once per minute;
- consistent reads of only `ml-pilot-027` SOC rows in the existing VehicleState
  table;
- ABRP v2 `POST /2/app/tlm`, with the app key and vehicle telemetry token in
  headers and `APP_OBD.soc` plus `APP_OBD.chargingState` in the body;
- credentials read at invocation time from one explicit Secrets Manager ARN;
- a retained per-stack checkpoint prevents unchanged sample replay;
- samples older than five minutes fail closed;
- schedule disabled by default until a manual live invocation passes.

The canonical source resolution uses the freshest valid value from
`display/soc`, `bms/soc_display` and `bms/standard_soc`. Source priority breaks
equal-timestamp ties in that order.

## Acceptance gates

- [x] Focused unit tests cover source selection, SOC-only v2 payload and
  stale/unchanged suppression.
- [x] Python compilation and whitespace validation pass.
- [x] Create the dedicated Secrets Manager value without exposing it in logs,
  shell history, CloudFormation parameters or the repository.
- [x] Deploy with the schedule disabled and confirm stack/IAM review.
- [x] Manually invoke on a fresh `ml-pilot-027` SOC sample and receive ABRP 2xx.
- [x] Confirm the correct vehicle/SOC in ABRP and clean CloudWatch logs.
- [x] Enable the schedule and observe at least three fresh cycles.
- [ ] Disable the adapter's direct ABRP sender if it is configured, preventing
  duplicate sources for the same ABRP vehicle.

## Rollback

Set `EnableSchedule=false`. AWS ingestion, portal access and adapter operation
continue unchanged. Rotate or delete the dedicated secret only after the
schedule is confirmed disabled.

## First live transfer

On 2026-10-21 stack `mot-abrp-ml-pilot-027` reached `UPDATE_COMPLETE` in
`eu-north-1`. Its explicit EventBridge rule remained `DISABLED`. The first
manual invocation exposed and safely rejected a repository-only DynamoDB type
assumption: numeric attributes arrive as `Decimal`, so no ABRP request was made.
The handler and focused test were corrected accordingly and deployed through a
reviewed update Change Set.

The next manual invocation selected fresh `display/soc=39`, received ABRP HTTP
200 and stored the corresponding source timestamp and success checkpoint. The
schedule remains disabled pending visual confirmation in the intended ABRP
vehicle and an explicit activation decision.

The maintainer confirmed the manual value in the intended ABRP vehicle and
authorized definitive activation. A reviewed CloudFormation update changed only
the bridge EventBridge rule and its invocation permission. The live rule is
`ENABLED` at `rate(1 minute)`. The first three scheduled invocations completed
without Lambda errors; the checkpoint advanced to fresh `display/soc=40` with
ABRP HTTP 200. The earlier corrected pre-send Decimal exception remains visible
as historical evidence and is not a post-activation error.

## Charging-state extension

The maintainer observed that the first SOC-only bridge did not show cable or
charging state in ABRP. The deployed follow-up requires fresh
`charging/is_charging` and `charging/plugged` rows and maps them to the confirmed
ABRP v2 states `CHARGING_UNKNOWN`, `PLUGGED_IN` and `NOT_CHARGING`. Missing or
stale input fails closed. Five focused tests cover all mappings, completeness,
SOC selection, stale suppression and the exact header/body contract.

The reviewed deployment retained the active one-minute rule and changed no
existing MOT resource. A controlled invocation sent `display/soc=41` with
`chargingState=CHARGING_UNKNOWN`, received HTTP 200 and stored both values in the
checkpoint. Current Lambda error metrics are empty.

ABRP did not visibly materialize the charging state from SOC plus
`chargingState` alone. The bridge was therefore aligned with the already
accepted MOT ABRP v2 sender and now also includes fresh signed vehicle power.
It prefers `bms/vehicle_power_w` and uses the documented
`charging/power_signed * 100 W` compatibility fallback. Six focused tests pass.
A controlled live point sent `CHARGING_UNKNOWN` with `-2216 W` and received HTTP
200. The maintainer then confirmed that ABRP visibly showed the active charging
case and accepted that path. The later charging-stop transition to `PLUGGED_IN`
and unplug transition to `NOT_CHARGING` remain field observation only.

## Manual SOC extension

On 2026-10-25 the isolated stack was updated with
`EnableManualSocEntry=true` for `ml-pilot-027`. A new Cognito-JWT-protected API
checks the existing `UserVehicleAccess` table and permits writes only to the
vehicle's active `OWNER`. The existing shared Vehicle API, Cognito resources,
state ingestion, firmware and all other vehicles were unchanged.

The accepted dashboard refinement replaces the timed dialog with a dedicated
`ABRP: SOC Eingabe` menu entry. It is shown on desktop and smartphone only after
the selected vehicle reports the feature enabled. The protected page keeps its
validated 0–100% form available after every save so a newly read Microlino-display
value can be entered repeatedly. A value expires after 24 hours. In manual mode
the scheduled bridge sends SOC only and never
combines it with stale charging, plugged or power state from the inactive
adapter. Twelve focused backend tests and JavaScript syntax checks pass. Live
checks confirm an unauthenticated request receives HTTP 401, the one-minute rule
remains enabled, and an invocation with no manual value fails closed with
`manual_soc_missing`.

The maintainer uploaded the portal files and accepted the complete special-case
workflow on desktop and smartphone: the menu entry appears only for the enabled
vehicle, opens the dedicated protected page, and allows repeated SOC readings to
be stored and transferred without leaving the page. The former timed popup is
absent. The manual SOC extension and AWS-ABRP-001 are complete.

A final repeat check confirmed that each new manual entry reaches ABRP once as
designed. The already open ABRP browser view continued to show an older
`Zuletzt gesehen` age until that page was refreshed; after refresh it displayed
the correct current timestamp and value. This was an ABRP Web UI refresh effect,
not a delay, replay or defect in the MOT bridge or portal.
