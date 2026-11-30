# DRV-CHG-002 — Paired distance and energy since charging

> **Status:** Backend deployed — hosted presentation acceptance open
>
> **Started:** 2026-10-03

## Problem

The current-journey API derived distance from the latest odometer minus the
charge reference, but took energy from the independently accumulated completed
journeys. If one drive advanced the odometer without producing matching energy
evidence, the denominator included more distance than the numerator covered.
This understated `kWh/100 km` and consequently overstated reciprocal `mi/kWh`.

The confirmed `ml-pilot-026` example combined 33 km with 1.212 kWh even though
the energy belonged to one 18 km journey. That produced 3.67 kWh/100 km and
16.92 mi/kWh instead of the paired journey result of 6.73 kWh/100 km and
9.23 mi/kWh.

## Contract

- Distance, duration and energy are accumulated from the same finalized journey
  measurement.
- The API calculates consumption only from that paired aggregate.
- An active journey is included only when both its distance and energy evidence
  are available.
- A legacy aggregate without paired distance returns unavailable consumption;
  it must never fall back to a later odometer delta.
- A later journey cannot make an incomplete legacy aggregate appear complete.
- Canonical storage remains kilometres, kWh and kWh/100 km. The existing
  reciprocal UK conversion remains unchanged.

## Legacy migration

`tools/aws/backfill_drive_since_charge_distance.py` is dry-run by default. It
accepts a legacy row only when de-duplicated retained journey events reproduce
the aggregate's reference boundary, journey count, last journey, duration and
net energy. Application uses an optimistic version/reference condition. Rows
without sufficient evidence remain unavailable until a new charge period.

## Acceptance

- [x] Paired distance is part of new drive-since-charge aggregates.
- [x] Vehicle API no longer mixes aggregate energy with an odometer delta.
- [x] Legacy and active-journey incomplete evidence fail closed.
- [x] Focused state, API, migration and unit-conversion tests pass.
- [x] Review the dry-run migration plan for production rows.
- [x] Deploy the backward-compatible Notification and Vehicle API changes.
- [x] Apply only verified legacy migration rows.
- [x] Confirm the live API result for `ml-pilot-026`: 18 km, 1.212 kWh,
  6.73 kWh/100 km (about 9.23 mi/kWh).
- [ ] Confirm metric and UK presentation in the hosted portal.

## Deployment record

On 2026-10-03 the Notification and Vehicle API Lambda code was deployed from
their respective live ZIPs with only the DRV-CHG-002 changes applied. Encrypted,
versioned rollback ZIPs are stored below
`drv-chg-002/rollback/20261003/`. The guarded migration applied paired distance
to five fully verified aggregates (`pioneer`, `ml-pilot-023`, `xrpioneer2`,
`ml-pilot-026` and `ml-pilot-022`); all rows with incomplete retained evidence
were left unchanged.
