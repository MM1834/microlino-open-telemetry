# AUTH-RECOVERY-001 — Pilot account recovery and verified email

Status: completed 2026-11-03

## Problem

MOT beta users were created with Cognito `AdminCreateUser`. The invitation used
the user's email address and the same address was configured as the login alias,
but the provisioning commands did not add `email_verified=true`. Cognito keeps
login aliases and verified recovery channels as separate attributes. A user
could therefore sign in successfully while `ForgotPassword` failed with
`Cannot reset password ... no registered/verified email or phone_number`.

The production user-pool audit found 18 enabled, confirmed pilot accounts, but
only one verified email recovery channel. No passwords, reset codes or tokens
were read or changed during the audit.

## Correction

- `admin_onboard_beta_user.py` and the controlled demo-account creation path now
  create invited users with both `email=<invited address>` and
  `email_verified=true`.
- `verify_confirmed_pilot_emails.py` provides a dry-run-first migration. It only
  selects enabled `CONFIRMED` users that already have an email attribute and
  does not change usernames, passwords, assignments or notification settings.
- The controlled migration updated 17 existing accounts. Read-back confirmed
  18 total, 18 confirmed and 18 email-verified accounts.
- The originally reported pilot account then accepted a normal Cognito
  `ForgotPassword` request and Cognito confirmed masked email delivery.

The administrative verification is limited to the existing invitation-based
beta process: the same address is the Cognito login identifier and the
destination of the administrator-issued invitation. Public self-registration
remains disabled. A later email-address change must use Cognito's normal
verification process and must not be silently marked verified by portal code.

## Validation

All 17 focused onboarding and demo-account tests pass. The migration plan
reported 17 eligible records before `--apply`, and the post-migration aggregate
read-back reported `Total=18`, `Confirmed=18`, `EmailVerified=18` without
printing personal addresses.
