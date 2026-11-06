# HIS-HOVER-001 — Gekoppelte History-Tooltips

> **Status:** Complete — hosted production desktop acceptance passed
>
> **Opened:** 2026-09-21
>
> **Completed:** 2026-09-21

## Objective

Make precise historical values available on mouse-operated dashboard devices
without changing the touch-first smartphone presentation.

## Scope

- enable hover interaction only for `hover: hover` and `pointer: fine` devices;
- select one shared timestamp from any of the four History diagrams;
- synchronize the guide line and tooltip across SoC, speed, net power and the
  combined charging/cable diagram;
- show localized date/time plus the nearest available numeric measurement;
- preserve power-flow wording for consumption, charging and regeneration;
- show binary charging and cable states explicitly as `Ein` or `Aus`;
- exclude synthetic gap-closing points from selectable numeric measurements;
- add cache-busted JavaScript and CSS assets without backend or API changes.

## Acceptance gates

- [x] Mouse/trackpad hover selects one timestamp across all History diagrams.
- [x] Numeric and binary tooltips show the applicable values and units.
- [x] Tooltips remain inside each chart and do not intercept pointer input.
- [x] Touch-only devices retain the existing presentation and interaction.
- [x] JavaScript syntax validation passes.
- [x] Existing and focused dashboard contracts pass.
- [x] Hosted production desktop acceptance passes.

## Boundary

This is a portal-only presentation change. It does not modify History sampling,
retention, storage, APIs, authorization, firmware or AWS resources.

## Validation evidence

JavaScript syntax validation passed. The existing chart/i18n/authentication
contracts plus the new synchronized-hover contract completed with 44 passing
tests, and the scoped diff is whitespace-clean. The maintainer uploaded the
assets to the production dashboard and accepted the mouse-operated behavior on
2026-09-21. HIS-HOVER-001 is complete.
