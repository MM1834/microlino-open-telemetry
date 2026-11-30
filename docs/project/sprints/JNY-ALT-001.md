# JNY-ALT-001 — Höhenmeter in Fahrten und Zusammenfassungen

> **Status:** Complete — backend deployed; portal and journey presentation accepted
>
> **Started:** 2026-09-15

## Objective

Add useful ascent/descent information to journey email, daily summary and the
compact journey screen without presenting raw GPS noise as real elevation gain.

## Processing contract

The Notification journey state consumes `location/altitude_m` at most every
30 seconds. It uses a 5 m hysteresis before adding ascent or descent and rejects
implausible jumps above the bounded vertical-rate rule. Net altitude difference,
positive ascent and negative descent are nullable: older firmware and journeys
without enough valid samples continue unchanged.

Completed journey events retain all three values. Daily summaries aggregate only
journeys that contain altitude evidence. All four notification languages show
`+ ascent / - descent` only when available.

## Portal presentation

The authenticated current/last-journey API returns the filtered values from the
existing isolated journey item. The journey page places one compact secondary
line below `Gefahrene Strecke`: `Höhenmeter: +N / -N m`. No new page, chart or
navigation element is introduced.

Live altitude is rendered from `location/altitude_m` beside the main dashboard's
location heading and as a dedicated line in the journey power card. On the
journey screen it uses prominent eyebrow typography, stronger weight and the
high-contrast primary text color so it remains readable in daylight and under
screen reflections. The element is hidden when no altitude exists.

## Validation

- 129 Notification tests pass, including throttling, deadband, jump rejection,
  event aggregation and localized templates.
- 36 Vehicle API/authorization tests pass, including active-journey elevation.
- Dashboard JavaScript syntax and focused altitude/localization contracts pass.
- AWS deployment and smoke checks pass.

## Deployment evidence

On 2026-09-15 CloudFormation Change Set
`jny-alt-001-rule-20260915` modified only the existing `NotificationRule`
property with `Replacement: False`, adding the exact
`location/altitude_m` filter. Stack `mot-dev-notifications` reached
`UPDATE_COMPLETE`. The existing `mot-dev-notifications` and
`mot-dev-vehicle-api` functions were then updated in place from the tested
repository sources and both report `Active` / `Successful`.

The first post-deployment log check exposed pre-existing optimistic-lock
contention under simultaneous five-second telemetry. The production correction
limits charging-state evaluation to its actual charging/display signal set and
uses the Journey path's bounded 12-attempt jittered retry pattern for both shared
charging states. All 129 Notification tests still pass. A following live
telemetry window contained no Lambda `ERROR`, the send-free invalid-topic probe
returned `accepted: false` without a function error, and the unauthenticated
current-journey route remained `401` protected.

## Acceptance

The shared portal source was uploaded and the live altitude presentation was
accepted on the journey screen on 2026-09-18. The final adjustment gives the
altitude label the same visual class as the power-mode heading and uses bold
primary-white text for outdoor readability. Missing altitude remains
layout-neutral and older firmware remains compatible. With backend processing,
localized summaries, current/last-journey values and the hosted presentation
accepted, JNY-ALT-001 is complete.
