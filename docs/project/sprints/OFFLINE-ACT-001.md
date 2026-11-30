# OFFLINE-ACT-001 — Offline charging and driving reconciliation

> **Status:** AWS/dashboard deployed and REV38 smoke-tested — offline replay open
>
> **Started:** 2026-10-04

## Trigger

`ml-pilot-026` charged while telemetry was unavailable. SOC increased from 29%
to 98/100% with the odometer unchanged at about 8,829 km. AWS therefore retained
the preceding 2026-10-03 charge reference at 8,742.6 km and mixed that stale
odometer delta with newer paired journey energy. The portal showed 64 mi and an
implausible 450 mi projection. The old charge also had only 0.44% measured-power
coverage, yet 0.11 kWh remained prominent while the useful 5.36 kWh SOC estimate
was secondary.

## Contract

- Reconnect reconciliation is vehicle- and unit-independent.
- A SOC rise of at least five points across a telemetry gap of at least ten
  minutes establishes an inferred offline charge only when the odometer remains
  within 0.2 km.
- Odometer movement without paired journey evidence is marked as an incomplete
  offline drive. If SOC and odometer both rise, ordering is ambiguous and the
  backend fails closed.
- Firmware backfill supersedes inference by stable charge ID and may supply
  measured energy and coverage. Neither AWS nor the portal invents energy.
- Since-charge distance, energy and projections use the same paired journey
  aggregate. Raw current-odometer deltas are not mixed into the projection.
- Below 5% power coverage the portal suppresses the measured-energy headline
  and presents the SOC estimate plus provenance instead.

## Implementation

AWS reconciles complete state envelopes before their individual signals are
applied. A new `charge/backfill/v1` input is validated, idempotently marked in
the existing TTL event table and acknowledged on `charge/backfill/ack/v1`.

N16 firmware has a separate bounded LittleFS charge journal. It retains at most
16 compact records, writes only completed charging sessions that experienced a
connectivity gap, and deletes a record only after a matching AWS acknowledgement.
The existing `offlineCacheEnabled` switch and purge cover all three journals.
The approved N16 release identifies as `C6-001-REV38-AWS`; its application-only
image is active in the controlled AWS WebFlash catalog. Existing exact REV37
user grants were not migrated automatically.

Main and Fahrt views suppress insignificant measured charge energy below 5%
coverage, identify inferred offline charging and keep the SOC estimate visible.
Fahrt projections use paired `driveSinceCharge.distanceKm`.

The 2026-10-07 consistency follow-up also suppresses distance, consumption and
range whenever an unresolved offline drive, ambiguous charge-and-drive gap or
odometer reset occurred after the active charge reference. The API exposes the
reason and detected offline distance, while both portal views show a localized
explanation instead of a precise-looking value. A matching validated journey
journal record changes an `offline_drive` marker to the resolved
`offline_drive_backfill` state.

The 2026-10-11 follow-up covers a harder boundary: driving while the adapter is
unpowered cannot be journalled by firmware. The Vehicle API therefore compares
fresh odometer movement since the charge reference with the paired journey
aggregate. A difference above 1 km fails closed and exposes the mismatch for
diagnostics without using unmatched odometer distance in the efficiency ratio.
Delayed charge finalization now retains the peak/end-of-charge SOC and marks
the source as live measured.

## Controlled repair

Repair `ml-pilot-026` to an inferred reference at the first
post-charge snapshot (about 8,829 km and 98% SOC) and retain only journeys after
that boundary. Expected result before newer activity is 16 km, 1.553 kWh net,
about 9.71 kWh/100 km or 6.40 mi/kWh, and about 75 mi projected to zero SOC.

Mutation requires an optimistic version/reference condition and dry-run
read-back. If later activity superseded these values, reset only the stale charge
reference and aggregate; do not overwrite newer telemetry.

Applied on 2026-10-04 with the expected versions and references still intact.
The atomic transaction advanced the reference to 98% at 8,829 km and retained
the subsequent 16 km / 1.553 kWh journey. A read-back confirmed both version
increments and the new matching charge/aggregate reference.

## Acceptance

- [x] Pure-state tests cover offline charge, offline drive and firmware override.
- [x] Portal contract covers paired distance and low-coverage suppression.
- [x] Firmware contract covers bounded journal, payload and acknowledgement.
- [x] Notification and Vehicle API deployment; health, inert invocation, IoT
  routing, IAM permissions and post-deployment logs verified.
- [x] Hosted portal upload and general visual acceptance.
- [ ] Explicit metric/UK value acceptance.
- [x] N16 build.
- [x] REV38 N16 update, firmware text and general-function smoke test.
- [ ] Physical offline charge/reconnect replay.
- [x] Controlled `ml-pilot-026` repair and read-back.
- [x] Fail-closed offline-drive API/portal follow-up deployed; live
  `ml-pilot-026` read-back suppresses the incomplete value.
- [x] Unpowered-drive odometer cross-check deployed; guarded `ml-pilot-026`
  SOC-reference correction and live fail-closed read-back passed.
