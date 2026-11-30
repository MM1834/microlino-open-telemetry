# DASH-LAYOUT-001 — Persönliche Dashboard-Anordnung

> **Status:** Repository candidate
>
> **Last reviewed:** 2026-10-01

## Objective

Allow each authenticated user to reorder existing portal blocks without turning
normal scrolling into drag-and-drop and without introducing user-controlled
card resizing.

## Implementation

- Vendored SortableJS 1.15.7 is enabled only after the user selects
  `Anordnung bearbeiten`; normal page operation has no active drag manager.
- A visible drag handle prevents card interaction and touch scrolling from
  accidentally moving blocks. Arrow keys on the focused handle provide an
  alternative reorder path.
- `Speichern`, `Abbrechen` and `Standard wiederherstellen` form an explicit edit
  transaction.
- Layout JSON is browser-local, Cognito-subject scoped, versioned and separated
  by page plus desktop/mobile breakpoint.
- Main Dashboard keeps its existing semantic containers: primary overview cards,
  detail cards and History charts reorder only within their group. Fahrt reorders
  its existing top-level sections. MOT Lite and its Fahrt view keep their
  existing related groups intact and reorder those top-level blocks.
- No card resizing, backend API, AWS resource or cross-device synchronization is
  introduced. Unknown future block IDs fall back safely and new blocks are
  appended to the canonical default.

## Dependency

SortableJS 1.15.7 and its MIT license are stored locally under
`build/dashboard/current/vendor/`; the portal does not depend on a runtime CDN.

## Acceptance

- Focused contracts verify all four pages, edit-mode-only activation, handles,
  keyboard ordering, per-breakpoint persistence and reset behavior.
- JavaScript syntax and whitespace checks pass.
- Hosted desktop, smartphone and touch-scroll acceptance remains open.

