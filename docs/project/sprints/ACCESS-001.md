# ACCESS-001 — Elektronischer Verriegelungsstatus

> **Status:** Complete
>
> **Accepted release:** `C6-001-REV27-AWS`
>
> **Completed:** 2026-09-16

## Objective

Identify an evidence-bounded central-lock and door-open signal, publish it through
the maintained telemetry transports and integrate it without overstating the
physical security of the vehicle.

## Accepted signal boundary

Controlled Pioneer tests identified Display-CAN frame `0x601`:

- `data[3] == 0x01`: electronically reported locked state;
- `data[3] == 0x02`: electronically reported unlocked state;
- `data[0] bit 7`: observed door-open state.

Repeated remote lock/unlock and the interior electronic opener produced the
expected transitions. Mechanical key operation did not reliably update `0x601`.
During charging the lock byte could remain at `0x01` even when the vehicle had
not been locked, and it remained stale after unplugging until a new electronic
unlock action. The decoder therefore publishes a separate validity flag, clears
validity in a plugged/charging context and requires a later electronic byte
transition before accepting the state again.

## Delivered

- shared Display-CAN decoder and local decoded-telemetry JSON;
- C6 AWS and secure local MQTT publication;
- maintained LilyGO AWS and legacy MQTT publication;
- additive `access/central_lock_valid`, `access/central_locked` and
  `access/door_open` topics;
- compact main-dashboard access row and journey-header chip;
- green confirmed-lock presentation, amber unlocked-at-standstill, door-open and
  charging-uncertain presentations;
- German, English, French and Italian runtime language switching without reload;
- decoder, transport, dashboard and documentation contracts.

## Acceptance evidence

- physical Pioneer lock/unlock, interior opener, charge and unplug sequences;
- user-confirmed firmware, AWS state and dashboard behaviour;
- user-confirmed live language switching after the final correction;
- C6 N16 and both maintained LilyGO AWS targets build successfully;
- relevant dashboard and access contract tests pass;
- `C6-001-REV27-AWS` is active in the controlled N16 WebFlash catalog.

The WebFlash artifact is 1,477,344 bytes with SHA-256
`993b32c65904db00eda65166c58cea9577355baebde693db89ef9e5dde0bee4c` and S3
version `TBtGb9yKfGEiNncJIfPETi4O9ibPsQ.w`. Change Set
`webflash-rev27-20260916` modified only the existing Lambda, integration and IAM
role without replacement. The three existing N16 grants for Maya Eisele,
Christian Reding and Elisabeth Hascouet were atomically renewed for REV27 while
retaining their previous expirations; all three audit writes succeeded.

## Explicit limitation

This telemetry is an electronic display report, not proof that the vehicle is
physically secured. Mechanical operation and absence of a fresh frame remain
outside the confirmed boundary.
