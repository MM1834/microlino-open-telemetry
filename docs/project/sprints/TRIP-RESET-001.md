# TRIP-RESET-001 — Trip-counter based driving period

Status: implemented and deployed 2026-11-03

The C6 N16 publishes the already decoded Display-CAN Microlino Trip counter as
`display/trip_km`. A decrease of at least 0.5 km starts an independent AWS
period at the first observed lower value. The system does not reconstruct
distance driven before that observation.

AWS stores the reset reference and aggregates subsequent finalized journeys
separately from `driveSinceCharge`. The Vehicle API exposes
`driveSinceTripReset`; dashboard and Drive view place the new period before the
existing since-charge figures. Until a reset has been observed, fields remain
unavailable rather than presenting an invented reference.

During an AWS outage the adapter stores changing Trip values in the bounded
offline journal together with the existing SOC and motion samples. No full
Trip-period aggregate is retained on the adapter, and neither the display BLE
protocol nor MOT Display pages changed.

The follow-up on 2026-11-04 closes the reset gap observed on `pioneer`: the
Notification consumer now receives versioned History backfill batches and
evaluates their Trip samples chronologically. A decrease inside an older batch
can establish the reset reference even when a newer live Trip value has already
reached AWS. Replaying the same batch is idempotent. The common live and offline
journey minimum is also reduced from 3.0 km to an inclusive 2.0 km; SOC and
energy plausibility gates remain unchanged.

Deployment updated `mot-dev-state-ingest`, `mot-dev-history-backfill`,
`mot-dev-vehicle-api`, and `mot-dev-notifications`. Rollback packages are kept
under `s3://mot-dev-artifacts-002581114110-eu-north-1/trip-reset-001/20261103/`.
Adapter B.025 was flashed by USB with
`C6-001-REV62-AWS-BATMON-TPMS-B025`; serial acceptance confirmed AWS reconnect,
LittleFS cache availability, and the expected firmware identity.

The generic N16 production release was also compiled as
`C6-001-REV62-AWS-TPMS` for the next pilot user. Its update and factory images
are stored under `build/firmware/C6-001-REV62-AWS-TPMS/`; it contains no
B.025-specific BM2 migration address. Physical flashing remains limited to
B.025 until the additional pilot explicitly installs the release.

The 2026-11-04 `pioneer` road-test follow-up confirmed three Trip decreases in
the persisted AWS state, but the running Vehicle API still returned
`driveSinceTripReset: null`. The current repository handler correctly derives
the live Trip distance even before a qualifying journey has finalized; a new
regression test fixes that contract. Only `mot-dev-vehicle-api` was updated,
with the previous package retained at
`s3://mot-dev-artifacts-002581114110-eu-north-1/trip-reset-001/20261104/rollback/mot-dev-vehicle-api-before-trip-portal-fix.zip`.
Live read-back now returns the observed `0.5 km` since the latest reset.

The same field test exposed an unrelated local display-duration fault after an
adapter restart: a recovered active journey used UTC wall time and could count
the powered-off interval. The N16 candidate now checkpoints elapsed journey
seconds, resumes that bounded counter after reboot and excludes downtime.
Pauses shorter than the existing ten-minute journey boundary remain part of
elapsed journey time by design; trailing stop time is excluded when finalized.
