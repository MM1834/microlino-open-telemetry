# NAV-STATE-001 — Gemeinsamer Portalzustand

> **Status:** Repository candidate
>
> **Last reviewed:** 2026-10-01

## Objective

Keep the selected authorized vehicle consistent across the main Dashboard,
Fahrt, MOT Lite and MOT Lite Fahrt, and reopen only the last of those four
screens on the next browser session.

## Implementation

- One browser-local preference namespace is scoped by the authenticated Cognito
  subject so accounts sharing a browser do not inherit each other's vehicle,
  screen or layout preferences.
- Vehicle links carry the current vehicle as an explicit URL parameter. Every
  target validates it against the fresh server-authorized vehicle list before
  selecting it; the preference never grants access.
- Selection changes on any of the four screens update the shared preference and
  all visible navigation links.
- The main Dashboard performs at most one last-screen resume per browser session.
  An explicit navigation link wins and prevents a redirect loop.
- Settings and Administration are deliberately not eligible resume targets.
  Clearing browser site data resets these convenience preferences.

## Acceptance

- Repository contract tests cover user scoping, authorization validation,
  vehicle-bearing links, the four-screen allowlist and single-use resume guard.
- JavaScript syntax and whitespace checks pass.
- Hosted multi-vehicle and browser-session acceptance remains open.

