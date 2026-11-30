# DASH-SCROLL-001 — Scrollbare Desktop-Navigation

> **Status:** Complete — hosted desktop and smartphone acceptance passed
>
> **Opened:** 2026-09-28
>
> **Completed:** 2026-09-28

## Objective

Keep every desktop sidebar entry and the lower information block reachable in
short Safari viewports without changing the established smartphone navigation.

## Scope

- retain the sticky desktop sidebar;
- give it an independent viewport-bounded vertical scroll region;
- prevent the brand, navigation and information block from shrinking;
- preserve the existing mobile breakpoint and hidden mobile sidebar content;
- cache-bust the dashboard stylesheet after the portal-only correction.

## Acceptance gates

- [x] Settings and Administration remain reachable in a short desktop viewport.
- [x] The lower connection/information block can be scrolled fully into view.
- [x] The main dashboard continues scrolling independently from the sidebar.
- [x] Smartphone layout and navigation remain unchanged.
- [x] Focused dashboard contract tests pass.
- [x] Hosted desktop and smartphone acceptance passes.

## Boundary

This is a CSS-only dashboard behavior correction plus its asset version and
contract coverage. It changes no authentication, authorization, backend,
firmware or AWS resource.

## Validation evidence

The maintainer accepted the hosted desktop and smartphone presentation on
2026-09-28. The four focused dashboard suites complete with 42 passing tests and
the scoped repository diff is whitespace-clean. DASH-SCROLL-001 is complete.
