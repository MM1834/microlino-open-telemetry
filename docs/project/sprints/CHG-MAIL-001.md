# CHG-MAIL-001 — Ruhige Ladezusammenfassung bei oberen Nachladungen

**Status:** Backend deployed — natural field acceptance pending

**Prepared:** 2026-09-15

## Objective

Prevent repeated charging-summary emails while a plugged-in vehicle briefly
tops up near full charge because of standby consumption, temperature movement
or BMS recalibration.

## Product contract

- Suppress only the individual charging-summary email when either:
  - charging starts at 98 percent SOC or higher; or
  - charging starts above 96 percent SOC and adds less than 2 SOC points.
- Keep material charges visible. A charge from 97 to 99 percent is not
  suppressed because its gain is exactly 2 SOC points.
- Missing SOC or a decreasing SOC fails open: the email remains eligible rather
  than silently hiding uncertain evidence.
- Continue recording the charging event with energy, duration and quality data.
  Suppressed top-ups remain part of the daily summary and dashboard charge
  balance.
- Record `notificationSuppressedReason: MINIMAL_TOP_UP` on the event for an
  auditable explanation.
- Do not change firmware, telemetry, user preferences, SMS, infrastructure or
  stored state schemas.

## Validation

- Boundary tests cover 98-to-100 and 97-to-98 suppression.
- Non-suppression tests cover 96-to-97, 97-to-99, a normal 80-to-98 charge,
  missing SOC and decreasing SOC.
- All 127 Notification tests and Python syntax checks pass.

## Deployment boundary

The change requires only a reviewed code-only update of the existing
`mot-dev-notifications` Lambda. No CloudFormation or data migration is needed.

## Backend deployment — 2026-09-15

After explicit maintainer approval, only the existing
`mot-dev-notifications` function in AWS account `002581114110`, region
`eu-north-1`, received the tested code package. The function completed
`Active` with `LastUpdateStatus: Successful` and code hash
`YZXIWWazSj88PmRUFMgXKHYhII5h7gNaxOkWcobJ5do=`. A send-free invocation retained
the expected `invalid_topic` rejection. No infrastructure, preferences or
stored records were changed.
