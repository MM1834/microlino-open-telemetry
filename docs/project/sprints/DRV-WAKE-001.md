# DRV-WAKE-001 — Bildschirm im Fahrt-Screen aktiv halten

**Status:** iPhone Safari accepted — Android acceptance pending

**Prepared:** 2026-09-16

## Objective

Keep the display awake while the dedicated journey screen is visibly in use on
supported mobile and desktop browsers, without changing the rest of the portal.

## Product contract

- Request the standard Screen Wake Lock only after the authenticated journey
  screen becomes visible.
- Show one compact control in the journey header with active, inactive, retry
  and unsupported states.
- Keep the adjacent access-state chip unambiguous by prefixing the selected
  vehicle ID before its translated lock state.
- Let the user release or retry the wake lock at any time.
- Re-request a wanted wake lock after returning to the visible tab because
  browsers release it while a tab or app is hidden.
- Release the held lock when leaving the page.
- Fail gracefully when the API is unavailable or rejected because of browser,
  operating-system, battery or power-saving policy. Journey data remains usable.
- Localize the control in German, English, French and Italian.
- Do not add a native app, background execution, backend, firmware or
  authorization dependency.

## Browser boundary

The implementation uses `navigator.wakeLock.request('screen')` under the
existing HTTPS portal. It cannot override manual locking, low-battery or
power-saving decisions and does not keep JavaScript running while the browser is
backgrounded. A failed automatic request can be repeated through the visible
button with a direct user gesture.

## Validation

- JavaScript syntax checks pass.
- Focused journey, localization and vehicle-access contract suites pass: 18
  tests.
- Contract coverage verifies feature detection, explicit control, visibility
  reacquisition and page-exit release.
- Hosted iPhone Safari testing passed, including automatic release when changing
  tabs. The header wording was then clarified to prefix the selected vehicle ID
  on the vehicle lock state and to label the wake-lock retry action
  `Bildschirmsperre verhindern`.
