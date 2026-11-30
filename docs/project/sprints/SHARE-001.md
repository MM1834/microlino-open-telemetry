# SHARE-001 — Controlled read-only vehicle sharing

> **Status:** Repository candidate
>
> **Date:** 2026-10-02

## Objective

Allow an existing portal user to see an additional vehicle without transferring
ownership or weakening the existing server-side authorization boundary.

## Contract

- Every vehicle retains exactly one `ACTIVE/OWNER` assignment.
- Zero or more existing users may receive `ACTIVE/VIEWER` assignments.
- Vehicle list, snapshot, History, current-journey and live WebSocket paths accept
  only the explicit roles `OWNER` and `VIEWER`; unknown roles fail closed.
- Claiming, ownership transfer and lifecycle operations do not treat a viewer as
  an owner.
- The controlled administrator operation uses the exact Cognito username, plans
  without mutation by default and atomically records grant/revoke plus audit.
- Revocation preserves the assignment as `REVOKED` and live authorization is
  rechecked by the existing heartbeat/fan-out paths.

## Validation

Focused foundation authorization and administrator-tool tests cover viewer REST
and WebSocket access, unknown-role denial, the single-owner invariant, mutation-
free planning, idempotency and audited atomic grant/revoke. Deployment and hosted
acceptance with the intended accounts remain separate operational steps.

On 2026-10-02 the guarded live workflow atomically granted the existing confirmed
`xruser` account `ACTIVE/VIEWER` access to `pioneer` and wrote its audit event. A
second mutation-free plan returned `already-active`. The stricter explicit-role
Lambda code is not yet deployed; hosted list/snapshot/WebSocket acceptance remains
open.

On 2026-10-17 the maintainer ended that sharing arrangement. The guarded workflow
atomically changed only the `xruser`/`pioneer` record to `REVOKED/VIEWER` and
wrote the corresponding audit event. Subject-scoped read-back retained
`xrpioneer2` as the user's sole `ACTIVE/OWNER` vehicle and showed the older
`xrpioneer` owner assignment still revoked. The `pioneer` owner was unchanged.
