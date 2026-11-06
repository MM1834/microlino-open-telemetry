# HIS-HOVER-002 — Zeitgenaue History-Tooltips

> **Status:** Complete — hosted desktop acceptance passed
>
> **Opened:** 2026-11-06
>
> **Completed:** 2026-11-06

## Objective

Do not present a historical value at a synchronized hover timestamp when the
corresponding signal has no real measurement in that History interval.

## Scope

- use the API resolution returned for the selected 24-hour, 7-day or 30-day
  range;
- snap the shared hover timestamp to the nearest real primary point of the
  diagram under the pointer;
- show numeric and binary tooltip rows only for a real point in the selected
  5-minute, 30-minute or 2-hour bucket;
- keep synthetic speed/power gap-closing points excluded;
- preserve synchronized guide lines, mouse/trackpad-only interaction and the
  unchanged touch presentation;
- add a cache-busted History asset and focused regression contract.

## Acceptance gates

- [x] Internal SOC is not taken from the nearest earlier or later bucket.
- [x] A missing secondary signal does not suppress the available primary value.
- [x] Binary states are not carried into an interval with no stored value.
- [x] JavaScript syntax validation passes.
- [x] Focused History contracts pass.
- [x] Hosted desktop verification passes with a known sparse internal-SOC range.

## Boundary

This is a portal-only correction. It changes no API response, sampling cadence,
retention, AWS resource, authorization rule, firmware or MOT Display behavior.

## Acceptance evidence

The maintainer verified the hosted 24-hour chart with sparse internal-SOC data.
The shared cursor now snaps visibly to a real primary measurement, the primary
SOC remains available and the internal SOC is omitted when that bucket has no
measurement. The less fluid cursor movement is accepted because it makes real
samples distinguishable from the straight line drawn between samples.
