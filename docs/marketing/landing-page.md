# Public Landing Page

> **Status:** TPMS, 12-V and Display local-update refresh complete in the repository; hosted upload and acceptance pending
>
> **Owner:** WEB-002 (current refresh), WEB-001 (original delivery)

The previously hosted repository package was successfully tested by the
maintainer on desktop and smartphone on 2026-09-24. The 2026-10-15 repository
refresh adds MOT Display and is not considered hosted until the maintainer has
uploaded and smoke-tested the exact package.

The 2026-08-06 repository revision adds the bounded N16 dual-CAN pilot result,
new battery energy-flow fields and measured Pioneer road/charging evidence. Its
portal image contains real project-vehicle telemetry. The 2026-09-24 refresh adds
the MOT Platform and MOT Lite product lines, secure local MQTT and the bounded
local journey journal, and is hosted and maintainer-accepted. The 2026-10-15
refresh presents MOT Display as a third, local product: the maintained 1.28-inch
BLE pilot accessory is separated from the 1.85-inch touch prototype and the
frozen standalone Display-CAN study.

The 2026-10-28 repository refresh adds the controlled local-sensor path: one
assigned 12-V monitor and four wheel-specific TPMS assignments in the adapter,
fresh values on MOT Display/AWS/local MQTT, portal preferences and the daily
email-only pressure alarm pilot. It also presents display-initiated BLE updating
as an explicit 1.85-inch candidate, not as a released function of every display.

The public project landing page is maintained under `build/landing/current/`.
It is a static, dependency-free website intended for the root of
`https://www.microlino-open-telemetry.ch/`. The authenticated portal remains a
separate application at `/dashboard/`.

The current repository revision adds a persisted German, English, French and Italian
language selector and a dedicated interactive page at `/onboarding/`. The diagram
distinguishes vehicle-to-adapter OBD-II/CAN and optional USB-C power, local AP
access, direct access through the Home/Mobile-WiFi IP and normal user access to
the MOT Portal. Phase controls expose the relevant path without moving this
public explanation into the authenticated dashboard. The root page links to the
onboarding page through its navigation and a concise call-to-action.

The German and English onboarding pages additionally carry the accepted concrete
pilot sequence. It distinguishes the immediate restart after setting the local
admin/hotspot password from the single consolidated settings restart on the
wizard review page. French and Italian continue to show the translated overview
without the detailed sequence until those versions are prepared and reviewed.

## Content boundary

The landing page presents:

- the passive, local-first telemetry architecture;
- MOT Platform, MOT Lite and MOT Display as three distinct products;
- the local, bonded BLE path from a compatible MOT adapter to MOT Display;
- the controlled, locally assigned 12-V battery-monitor pilot and its bounded
  display/portal values;
- four locally assigned tyre-pressure sensors in the controlled B.025 pilot,
  including freshness, Display/portal presentation and notification settings;
- the build-qualified 1.85-inch local BLE update candidate, with physical
  successful/interrupted-transfer acceptance still open;
- the controlled browser-based first-install and update boundary for the
  supported 1.28-inch Waveshare board;
- secure direct local MQTT/TLS publishing;
- bounded local journey preservation and controlled replay after reconnect;
- the distinct MOT cloud, local WebUI and direct ABRP service paths;
- current portal capabilities;
- the controlled beta onboarding journey;
- the local and portal access paths across the three onboarding phases;
- a dated project-status summary derived from governance.

It does not contain Cognito configuration, API endpoints, credentials or runtime
telemetry. The dashboard call-to-action links to `/dashboard/`.

## Local preview

From the repository root:

```sh
python3 -m http.server 8080 --directory build/landing/current
```

Then open `http://localhost:8080/`.

## Publication boundary

Deployment to `/` is a manual operator action performed by the maintainer with
FileZilla over FTPS. The repository does not automate or store host credentials.
Before upload:

1. back up the current hosted root;
2. validate the exact repository revision locally;
3. confirm `/dashboard/` and `/motbeta/` are not included in the replacement set;
4. use FileZilla to upload only the contents of `build/landing/current/` to the
   hosted root;
5. smoke-test `/`, `/dashboard/` and `/motbeta/`;
6. record the deployed commit and rollback backup.

## Status maintenance

Update public status claims only after checking
`docs/governance/CURRENT_STATUS.md` and `docs/governance/WORK_ORDER.md`.
Until JNY-OFFLINE-001 completes its physical outage/restart acceptance, describe
the local journey journal as rolling out rather than generally available.
Describe the 1.28-inch MOT Display as a controlled pilot release, not a generally
available vehicle instrument. Keep the 1.85-inch touch display labelled as a
prototype and do not market the frozen standalone Display-CAN study as a product.
Likewise, describe the 12-V monitor and the assigned B.025 tyre-pressure path as
controlled pilots rather than general availability. Never present older
simulated TPMS engineering values as vehicle measurements. Display-initiated
BLE OTA must remain labelled as a 1.85-inch candidate until its successful and
interrupted physical-transfer gates pass.
