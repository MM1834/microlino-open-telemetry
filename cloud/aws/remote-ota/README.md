# REMOTE-OTA-001 isolated control plane

This stack is the first, deliberately fail-closed implementation slice. It owns
one private versioned artifact bucket, one retained audit table, one manually
invoked job-creation Lambda and one error alarm. It does not modify the shared
foundation, ingestion, onboarding, WebFlash or portal stacks.

## Current controlled adapter release

`C6-001-REV74-BLE-SCAN-MEMORY-GUARD` is the current physically accepted MOT
N16 release. B.001 completed bounded BLE discovery and a subsequent S3 Long
display OTA without reset; three further preconfigured adapters booted the same
generic image after hash-verified USB installation. The immutable
2,091,344-byte AES256-encrypted artifact has SHA-256
`f3e2206331716e8956113b0fc3e8df052b159e87dabe351ba2b3f0f966e1a905`.
READY records bind it to the last observed exact predecessors of
`ml-pilot-025`, `ml-pilot-021`, `ml-pilot-023`, `ml-pilot-026` and
`ml-pilot-038`. Their prior REV71 adapter records are `SUPERSEDED`; display
records are unchanged. A direct deployed-Lambda OWNER-context read for
`ml-pilot-026` returned only its exact REV74 successor. Publication created no
OTA job and did not install firmware remotely.
When the OWNER browser nevertheless showed no release, direct live checks again
returned the exact REV74 offer and confirmed the backend contract. The portal
page had referenced `config.js` without a version marker; the prepared
`remote-ota/index.html` now uses a REV74 cache-busting query. WebPortal upload is
maintainer-owned.

`C6-001-REV72-DISPLAY-OTA-LIFECYCLE` was prepared for `pioneer` / B.001
from exact predecessor `C6-001-REV71-AWS-WIFI-SESSION-RESET-B035` and is now
`SUPERSEDED`. It waits
boundedly for a reconnecting display identity and cleans orphaned display OTA
artifacts and transports after boot or timeout. The immutable 2,089,184-byte
AES256-encrypted artifact has SHA-256
`fc2860b6a558c0dca1f744e541cb75cce454775de7d02bdd53b37f213e5b01e3`.
Publication created no OTA job.

`C6-001-REV71-AWS-WIFI-SESSION-RESET-B035` was prepared in the private MOT
Portal OTA catalog for `pioneer`, `ml-pilot-025`, `ml-pilot-021`,
`ml-pilot-023`, `ml-pilot-026`, `ml-pilot-033`, `ml-pilot-038` and
`ml-pilot-034`. All records reference the
same immutable 2,088,288-byte AES256-encrypted artifact with SHA-256
`a84a122b0320d972529d292630a3f77e59ea99b45404c247bb8a014e85daae10`.
Each record is bound to the vehicle's observed predecessor: REV67 for
`pioneer` and `ml-pilot-021`, REV69 for `ml-pilot-025`, REV70 for
`ml-pilot-026` and `ml-pilot-033`, REV52 for `ml-pilot-023`, REV44 for
`ml-pilot-038`, and REV29 for `ml-pilot-034`. All REV71 adapter entries are now
`SUPERSEDED` after REV74 acceptance or direct USB installation.
`ml-pilot-035` is included in the productive target allowlist but already
reports REV71 and therefore has no same-version release record. The
corresponding older adapter READY records are
`SUPERSEDED`. S3 Long `MOT-DISPLAY-S3-LONG-1.0.4` remains READY for
`ml-pilot-025`; the successfully installed Pioneer entry is `SUPERSEDED`.
Both were bound to predecessor `1.0.3`; its exact 2,109,568-byte
AES256-encrypted artifact has SHA-256
`38a9b11a64676a9251d685ed5219bef226f5b7f9fa84cc62045f4429d4011458`.
Other display releases are unchanged. Direct deployed-Lambda reads in
each applicable OWNER context returned the exact REV71 release with job creation
enabled. Publication did not create an OTA job or start a device update.

`EnableJobCreation` defaults to `false`. The Lambda also requires one exact
`AllowlistedThingName`, one object below `releases/`, and a job document that
matches the N16 release contract. PRE6 supports `probe` and `download-probe`.
The latter streams the exact HTTPS object through a 2 KiB buffer and verifies
content length plus complete SHA-256 without calling an OTA or flash-write API.
Adapter and display transfer operations remain rejected.

The stack attaches one additive IoT policy to the explicitly supplied existing
certificate ARN. It permits only the controlled Thing's reserved Jobs request,
notification and execution-update topics. It grants no telemetry, shadow,
arbitrary Thing or artifact permission. Deploy first with job creation disabled
and review the exact certificate/Thing association before enabling a probe.

The input artifact initially carries `bucket` and `key`; the Lambda replaces
them with a short-lived HTTPS URL before creating the AWS IoT Job. The stored
audit row deliberately excludes that URL and the signature value.
Before URL creation, the Lambda requires the S3 object length and its lowercase
`sha256` object metadata to match the requested release exactly.

The stack owns a retained, non-exportable KMS `ECC_NIST_P256` signing key. The
Lambda replaces caller-supplied signing fields and signs a canonical release
binding with `ECDSA_SHA_256`. PRE6 embeds only the matching public key and
verifies the DER signature before download. The binding covers schema,
operation, target, board, partition schema, version, size and SHA-256; the
expiring URL is deliberately excluded.

The isolated `mot-remote-ota-pilot` stack was deployed in `eu-north-1` for the
single allowlisted B.025 Thing. On 2026-11-04 the device atomically claimed an
existing probe through AWS IoT Jobs `start-next`, validated the bounded manifest
and reported `SUCCEEDED` / `manifest_probe_valid`. The job reached `COMPLETED`.
No artifact was downloaded or written by this probe. Job creation was returned
to `false` immediately afterward. The separately uploaded PRE2 artifact is
2,028,672 bytes with SHA-256
`03e15909d407000cbc0dd6e00befc17d4e8a7100fe8fb311d7d8312f9dd36282`.
Its binary strings contain the PRE2 identity and the flash write was ROM-hash
verified. The completed pre-existing job nevertheless retained PRE1 in its
`statusDetails.firmwareVersion`; resolving that version-report discrepancy is an
open audit gate before any update implementation or success claim.

PRE3 resolves that discrepancy with a fresh job. B.025 downloaded the private
2,031,152-byte PRE3 object, matched SHA-256
`c30bc4f196a886c2cce68b397ff20eb5daac25ad5f68b0ce4f45120ed5460eba`
and reported `SUCCEEDED` / `download_sha256_valid` with the exact PRE3 running
identity. AWS job execution and firmware status now agree. Job creation was
returned to `false`. The creation audit row deliberately remains `CREATED`;
automatic ingestion of the final IoT Jobs state is the next audit increment.

The signing gate is physically accepted on B.025. A valid KMS-signed PRE4 job
downloaded and digest-verified the private artifact, reporting `SUCCEEDED`.
PRE6 then rejected a one-byte-mutated signature before download and reported
terminal `FAILED` / `signature_verification_failed` with its exact running
identity. PRE5 also made status reporting retryable; PRE6 uses AWS Jobs `FAILED`
for validation failures after `start-next` has atomically entered `IN_PROGRESS`.
Job creation remains `false`.

PRE12 adds a deliberately non-activating adapter stage probe. It writes the
signed artifact only to the inactive slot and requires both the streamed digest
and a complete post-write `esp_partition_read` digest. The first physical PRE8
attempt on B.025 failed the independent full-slot ROM comparison after an
identical first 64 KiB, so the slot was not activated. Its job was canceled and
creation returned to `false`. Terminal MQTT status delivery also remains faulty;
the write mismatch and reporting path are separate open gates.

PRE13 resolves both observed causes while preserving the non-activation
boundary. The PRE12 slot dump showed a deterministic interrupted transfer at
offset 243,147 followed by erased bytes. PRE13 performs up to three complete
attempts for transient HTTPS failures and prioritizes OTA result handling ahead
of normal telemetry/backfill publication. B.025 then wrote and read back all
2,037,776 PRE8 bytes, reported `SUCCEEDED` /
`inactive_slot_written_verified`, and reached AWS job `COMPLETED`. Independent
ROM verification of `app1` at `0x510000` matched the release binary. No boot
partition was selected, and job creation is again `false`.

PRE14 passes the first controlled activation gate on B.025. The adapter stores
the activation job and expected version before selecting the fully verified
inactive slot. The ESP-IDF rollback-enabled bootloader starts the target as
pending; PRE14 reconnects to AWS before marking itself valid and completing job
`mot-remote-ota-f0be29cbfd26427f8c18` as `SUCCEEDED` /
`activated_boot_confirmed`. The exact 2,022,112-byte target has SHA-256
`eb28c075bd488fc5300467ffdd333302370694905505ec0c2aaa575b07149d24`.
Independent ROM verification of active `app1` matched, and a subsequent restart
again reported the PRE14 identity. Job creation is back to `false`. A deliberate
pre-confirmation failure and physical recovery were the next separate gates.

PRE16 closes those two adapter gates. PRE15 first exposed that a reset test tied
to only one observed image-state branch could still be confirmed; the normal
state handling was tightened. PRE16 then rejected its running pending image via
`esp_ota_mark_app_invalid_rollback_and_reboot`, and the bootloader returned to
the prior confirmed slot. AWS recorded job
`mot-remote-ota-05b0f232c9954f44a0bc` as `FAILED` /
`boot_rollback_detected`. Application-only USB recovery restored PRE14 while
retaining NVS, WLAN, AWS credentials and vehicle configuration.

The stack now also owns two additive pilot elements. A Cognito-JWT portal API
reuses the authoritative ACTIVE OWNER assignment and binds confirmation to exact
vehicle, Thing and an administrator-prepared expiring release. A scheduled
reconciler copies final IoT Jobs status, firmware identity and reason into the
retained audit item. Live negative tests reject missing/invalid identity, wrong
owner/vehicle/Thing, missing confirmation and expired release without a queued
job. The reconciler imported both the PRE14 success and PRE16 rollback failure.
Job creation remains `false`; no portal UI is enabled by this stack.

The repository additionally contains the default-disabled portal-management
candidate. Cognito-protected read routes expose only compatible prepared release
summaries and the authorized vehicle's retained audit history; they do not
return a job document, artifact URL or signature. The portal page requires an
exact vehicle-to-Thing mapping and keeps its start action locked until both the
server-side administrative gate and explicit user confirmation are present.
The replacement-free isolated change set is deployed with job creation still
disabled. Its OWNER smoke test returned the prepared release and bounded audit
history, while a confirmed create request failed closed with HTTP 409. The page
candidate is configured only for `/motbeta/`; hosted upload and browser
acceptance remain separate maintainer steps.

PRE17 passes the physical transfer/write interruption case. B.025 restarted
after 262,598 staged bytes; the same job began a complete new attempt with a
fresh inactive-slot erase and then wrote, verified and activated the exact
PRE14 artifact. PRE19 observed the target `NEW` and first boot
`PENDING_VERIFY`. PRE20 did not execute the intended pre-confirmation reset and
was deliberately reported as `SUCCEEDED` /
`confirmation_interruption_not_observed`; this result is retained in the audit
table and is not a confirmation-interruption pass. Application-only USB
recovery restored exact PRE14. The final control-plane state is
`UPDATE_COMPLETE`, `EnableJobCreation=false`, Lambda error alarm `OK`, with no
remote-OTA job `IN_PROGRESS` or `SCHEDULED`.

PRE24 passes the physical pending-confirmation interruption under an external
serial controller. The controller matched the running target's PENDING_VERIFY
state and asserted RTS before a stable AWS confirmation interval; PRE24 booted
again and job `mot-remote-ota-95cca4e4642d0e455725` completed successfully.
The reconciled item contains exact SHA-256
`ee751fe830cacbb5650b101162b1b77488ce2dcea4917f7445a634ae34e47e07`, but its
reason remained `confirmation_interruption_not_observed`. Treat the physical
test as passed and the reason mapping as an open audit defect. B.025 was restored
to exact PRE14. The stack is `UPDATE_COMPLETE`, job creation is `false`, the
alarm is `OK`, and no matching job is active or scheduled.

PRE29 closes that audit defect. The serial watcher again asserted RTS on the
PENDING_VERIFY boot, after which the retained activation record was observed on
the second boot. Job `mot-remote-ota-79fdc3defe99ebb1e89e` completed as
`SUCCEEDED` / `activated_boot_confirmed_after_interruption`. Its exact
2,023,776-byte artifact has SHA-256
`1cb072a8e99e1da74c63becb6c4315c435d6496a3e051e0ce947df2db5b9af2f`.
B.025 was restored application-only to exact PRE14 with its configuration and
credentials retained. PRE30 then fixes the bounded AWS Jobs response window
exposed on an iPhone hotspot; its non-writing probe completed as
`manifest_probe_valid`. PRE31 interrupted an adapter download after 1,235,398
bytes and deferred without activating the incomplete slot. When the hotspot
returned it started a fresh full transfer, verified exact PRE14 and completed
job `mot-remote-ota-5c10da30f93b559ba032` as `SUCCEEDED` /
`activated_boot_confirmed`. Job creation returned to `false`, the alarm is `OK`,
and no job remains active or queued.

PRE32 changes the canonical binding to `MOT-REMOTE-OTA-V2` and signs exact
`chip`, `flashSize` and `predecessor` fields in addition to the existing target,
board, partition, version, size and digest. Live Lambda invocations rejected
wrong target, board, chip, flash size and partition schema without creating an
IoT job. A correctly signed wrong-predecessor job reached B.025 and terminated
as `FAILED` / `predecessor_mismatch` before download. The adapter was restored
to exact PRE14 and `EnableJobCreation=false` was restored immediately.
