# JNY-REGEN-PEAK-001 — Rekuperationsleistung pro Fahrt und Fahrzeug

> **Status:** Hybrid backend and portal deployed — physical data acceptance open
>
> **Date:** 2026-10-01

## Objective

Measure the highest accepted recuperation power for every journey, retain the
latest journey value and the all-time vehicle maximum, and show both in the
authenticated Fahrt view. Existing adapters use the power samples already sent
to AWS; a later firmware counter improves resolution and offline completeness
without being a prerequisite. This supplies the missing peak-power evidence for
later V1/V2 and V2 MidRange/LongRange comparisons without adding a high-frequency
history stream.

## Measurement contract

The N16 C6 journey counter updates `regenPeakW` only when all of these conditions
hold:

- a journey is active and not sealed;
- confirmed Display-CAN speed is above 1 km/h;
- Standard-CAN vehicle power is valid, finite and no older than three seconds;
- the decoder identifies regeneration and vehicle power is negative; and
- the fresh Standard-CAN plugged/charging boundary is false.

The stored value is `max(-vehiclePowerW)` in whole watts. Decoder validity and
the existing V1/V2 power plausibility gates therefore remain authoritative.
Charging power cannot enter the value. Speed and altitude are intentionally not
used for normalization because current coverage is not sufficient for a robust
matched comparison.

## Persistence and transport

- `journey/regen_peak_w` is added to the existing version-1 state envelope and
  follows its start, 60-second checkpoint and final-boundary cadence.
- The existing 16-bit reserved field in the compact journey record now stores
  the peak, preserving the binary size and compatibility of old version-1
  records; older records read as zero.
- Offline backfill carries the optional `regenPeakW` field. Legacy payloads
  without it remain valid.
- Notification state accepts a monotonic value from 0 through 20,000 W. A
  decrease, overflow or counter-identity conflict invalidates the firmware
  counter set for that journey.
- Qualified journey events store optional `regenPeakW`. The isolated Journey
  session also retains `last_completed_regen_peak_w`, `max_regen_peak_w` and the
  journey ID that established the vehicle maximum. No new table, time series or
  per-sample database write is introduced.

## Hybrid source selection

For existing firmware, Notification updates an `aws_observed` peak from every
accepted `bms/vehicle_power_w` sample below -100 W while the Journey session is
active, not stopped or charge-sealed, and confirmed movement is no older than 30
seconds. Values above 20,000 W are ignored. Peak capture runs on every received
power sample and is independent of the intentionally slower energy-integration
support points.

When a complete, fresh and internally consistent firmware checkpoint contains
`journey/regen_peak_w`, that value and source `firmware_counter` replace the
AWS-observed value for the same journey. The vehicle maximum may originate from
either source and retains its source explicitly. Earlier raw samples are not
backfilled because MOT deliberately does not retain a complete high-frequency
history.

## Presentation

The current/last-journey API returns `regenPeakW`, `vehicleMaxRegenPeakW` and
their source fields. The Fahrt distance card presents both in kW, labels them as
AWS sample or locally measured and retains a legacy-safe `--` fallback with
localized DE/EN/FR/IT wording.

## Acceptance

- [x] focused journey-state, IoT-rule, envelope and firmware-contract tests;
- [x] Python compilation and Fahrt JavaScript syntax check;
- [x] REV37 N16 firmware build: 1,452,256 bytes flash (27.7%) and 60,168 bytes RAM (18.4%);
- [x] REV37 configuration-preserving WebFlash artifact activated and granted to
  the four existing N16 users;
- [x] narrow AWS code-only deployment with no CloudFormation resource, IAM,
  table or IoT-rule change;
- [ ] physical drive showing a non-zero peak and no increase while charging;
- [ ] offline journey replay preserving the same peak;
- [x] hosted hybrid Fahrt assets verified byte-for-byte with the reviewed package;
- [ ] authenticated visual Fahrt acceptance and first V1/V2 evidence review.

## Backend deployment record — 2026-10-01

The deployment used the exact live Lambda packages as its comparison and
rollback baseline. Notification differed only in the peak state/event/backfill
implementation; State Ingest differed by the single additive envelope allowlist
entry. Vehicle API was deliberately patched from its deployed package with only
the three peak response fields, excluding another unrelated repository-only
change.

| Lambda | Deployed code SHA-256 | Immutable rollback version |
|---|---|---:|
| `mot-dev-notifications` | `bipMxdnXdlXddG01rZa/HGbblC1g7DLsWT+urbBqZas=` | 1 |
| `mot-dev-state-ingest` | `e6WMrjZq/RZLYHTaLmKZTQ+HDp7YkiyyZdVf9Iszo7w=` | 1 |
| `mot-dev-vehicle-api` | `hTX9dmB1v06wlXK+rcPSr0J92Fl23Rx3rqoW5HEKEQs=` | 1 |

All three functions reached `Active` / `Successful`. Mutation-free direct
invocations returned `invalid_topic`, `invalid_topic` and HTTP `401 unauthorized`
respectively, without a Lambda function error. Their post-deployment log windows
contained no `ERROR`, timeout or runtime-exit entry. The existing version-1
state-envelope IoT rule already covers the new key, so no rule update was needed.

The portal was intentionally not uploaded by the agent. The maintainer retained
manual control of FileZilla/FTPS and uploaded the current repository assets on
2026-10-01. A public read-back verified `drive/index.html`, `js/drive.js` and
`js/i18n.js` byte-for-byte against the reviewed package. The new cache-busted
script reference, both peak fields and all three non-German translations are
present. Authenticated visual acceptance remains part of the physical rollout.

### Hybrid follow-up deployment

The no-firmware AWS fallback was deployed code-only on 2026-10-01. Notification
is `Active`/`Successful` at code SHA-256
`OnEfaKr2mKUxf+kOLZrDgLcByYlcIq031ZY0n4EG8WE=` and Vehicle API at
`9bugTOJ5QDY643OqhpQsyis4WjD0K/vCsBEjAP6DEK0=`. The immediately preceding
firmware-only backend state is preserved as immutable Lambda version 2 for both
functions. Mutation-free smoke calls pass and the post-deployment error-log
windows are clean. State Ingest required no follow-up because phase one had
already accepted the optional firmware envelope key.

The maintainer uploaded the hybrid Fahrt assets on 2026-10-01. Public read-back
matches the reviewed package byte-for-byte: `drive/index.html` uses cache version
`20261001-regen-peak2`, both API source fields are rendered, and the AWS/local
source wording is present in DE/EN/FR/IT. No agent access to FileZilla or the
hosting account occurred.

## REV37 WebFlash rollout — 2026-10-01

The release identity was advanced to `C6-001-REV37-AWS` and rebuilt on the N16
target at 1,452,256 bytes of application flash accounting (27.7%) and 60,168
bytes static RAM (18.4%). The packaged application-only image is 1,516,064 bytes
and writes at `0x10000`; it preserves NVS, OTA metadata, LittleFS and AWS
credentials. SHA-256 is
`53e50d2aabf4c6c93467e73814641ec0be3e313a856a3f2b1dd59737da7eca0d`.

Change Set `webflash-rev37-20261001` activated only the N16 secondary catalog
entry and completed without replacement. XIAO remains REV36. Four exact active
REV36 N16 grants were migrated atomically to REV37 with unchanged expiry times
and four `FIRMWARE_GRANT_RELEASE_MIGRATED` audit events. The admin inventory and
all four user access checks return REV37; anonymous access remains HTTP 401 and
the Lambda error window is clean.

## Rollback

Firmware rollback stops publishing the optional field. Backend and portal
remain compatible with missing values. Backend rollback ignores the additive
field; the durable session attributes and event attribute are inert. No table
migration or cleanup is required.
