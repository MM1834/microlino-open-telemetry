# FLEET-STAT-001 — Dauerhafte anonymisierte Nutzungsstatistik

> **Status:** Repository candidate — deployment and first monthly close open
>
> **Prepared:** 2026-09-29

## Objective

Preserve the statistical evidence needed for multi-month Microlino usage
presentations after individual journey events reach their 31-day TTL. Extend the
existing privacy-minimized `FLEET-EFF-001` monthly aggregate without retaining
vehicle identities, journey identities, routes or raw telemetry in the durable
record.

## Problem

The existing monthly aggregate keeps journey count, distance and energy totals.
It supports a weighted fleet consumption, but it cannot later reproduce:

- active vehicle-day count;
- typical distance per journey or active vehicle day;
- quartiles that show how strongly long journeys affect the arithmetic mean;
- energy-source and altitude-data coverage for interpreting comparisons.

The 31-day notification-event table currently supplies those distributions only
while its individual journey summaries still exist.

## Data model

### Durable monthly record

Schema version 2 adds only aggregate counters:

- fixed journey-distance histogram with upper bounds 2, 5, 10, 20, 40 and
  80 km;
- fixed journey-consumption histogram with upper bounds 4, 6, 8, 10, 12 and
  16 kWh/100 km;
- counts with and without usable net-energy evidence;
- existing firmware-counter and telemetry-estimate counts;
- count and total distance of journeys containing accepted altitude evidence;
- total filtered ascent and descent;
- active vehicle-day count;
- equivalent distance and consumption histograms for completed vehicle days;
- bounded P25, median and P75 bin-edge estimates calculated at month close.

The bin edges are part of the schema. Stored quantiles are explicitly bin-edge
estimates, not exact reconstructed values; the final open-ended bin reports its
lower edge.

Distribution collection starts with the first complete Zurich calendar month,
configured as `2026-10` for this repository candidate. Older and late-replayed
journeys continue to update the existing schema-1 distance and energy totals but
cannot create a partial schema-2 distribution.

### Temporary vehicle-day record

One encrypted on-demand DynamoDB table temporarily groups journeys by Zurich
calendar month and `SHA-256(vehicleId|localDate)`. A row contains only the hash,
journey count, distance, net energy, energy-coverage count, timestamps and TTL.
It contains no raw identifier, route, location sample, contact or user value.

The monthly finalizer queries the short-lived rows, writes only aggregate
vehicle-day histograms and bounded bin-edge quantiles to the durable monthly record, and
the temporary rows expire after 93 days. The row is updated only after the
existing logical `vehicleId + journeyId` idempotency transaction accepts a new
journey, so duplicate user-scoped notification events do not double count it.

## Interpretation boundary

- Monthly distance and energy totals remain exact sums of accepted journey
  summaries.
- Medians and quartiles are bounded histogram bin-edge estimates and must be labelled as
  such in exports or presentations.
- Energy coverage and measurement method must accompany consumption results.
- Altitude coverage supports descriptive analysis only. No causal claim about
  elevation and consumption is made without a separately reviewed analysis.
- The population remains the authorized journey-summary pilot, not every active
  adapter or every driven kilometre.

## Acceptance criteria

- one logical journey increments each journey histogram at most once;
- a vehicle with several journeys on the same Zurich date contributes one
  active vehicle day;
- month close stores active vehicle-day count and P25/median/P75 upper-bin
  bin edges for journey and vehicle-day distance and consumption;
- missing energy still contributes to distance distribution and increments the
  explicit energy-coverage gap;
- journeys without altitude do not contribute zero-valued altitude evidence;
- the durable monthly item contains no user, vehicle, adapter, journey, day hash
  or location identifier;
- temporary vehicle-day rows have TTL, encryption and least-privilege Lambda
  access;
- existing `FLEET-EFF-001` totals and personal community comparison remain
  backward-compatible;
- focused unit tests, template contracts, Python syntax and CloudFormation
  validation pass before deployment;
- deployment uses a reviewed additive Change Set and records the first natural
  journey plus the first completed monthly close.

## Implementation state

The repository candidate bumps the anonymous monthly schema to version 2,
adds journey histograms and coverage counters to the existing idempotent
aggregation transaction, and adds the short-lived vehicle-day table. The monthly
finalizer writes day histograms and bounded quantiles without changing the
personal comparison API. Deployment, backfill policy for already finalized
months and field validation remain open.
