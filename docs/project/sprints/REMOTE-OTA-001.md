# REMOTE-OTA-001 — Portal-authorized adapter and display updates

> **Status:** Complete for controlled reference unit — production artifacts prepared; fleet rollout deferred
>
> **Created:** 2026-11-04
>
> **Initial target:** MOT nanoESP32-C6-N16 with bonded MOT Display 1.85C

## Objective

Let an authorized portal user request an exact released firmware update without
attaching the adapter or display to the browser. The adapter downloads an
immutable artifact over authenticated HTTPS and either installs it into its own
inactive application slot or relays a target-specific display artifact over the
already accepted encrypted BLE OTA transport.

The adapter must no longer carry the display application inside its own
firmware. Adapter and display releases become independently selectable while
remaining bound to one authoritative signed release catalog.

## Delivery boundary

This sprint deliberately separates cloud control-plane development from the
current production firmware path.

- AWS resources may be built in the productive account and region, but as a
  separate CloudFormation/SAM element with distinct names, IAM roles, logs,
  alarms and rollback.
- New resources are disabled by default and may address only explicitly
  allowlisted test Things and administrator-prepared test jobs.
- Existing telemetry ingestion, WebFlash catalogs, onboarding, portal APIs and
  productive IoT policies are not changed implicitly by this sprint.
- Adapter and display work uses dedicated experimental build identities,
  release manifests and a controlled reference device. It must not replace the
  canonical N16 or display build entry points during development.
- Production firmware remains free to receive smaller changes and bug fixes.
  The remote-OTA path must regularly integrate or rebase onto the then-current
  canonical source rather than freezing or forking a second C6 architecture.
- Promotion into the productive firmware and portal path requires a later,
  explicit integration decision after all acceptance gates pass.

Repository implementation, AWS deployment, portal deployment, job creation and
physical device flashing remain separate authorization and evidence steps.

## Implementation evidence — 2026-11-04

The first fail-closed increment is now implemented and physically exercised on
test adapter B.025 (`mot-esp32c6-4085d9`). It is deliberately a manifest and
AWS IoT Jobs transport probe, not an OTA flash implementation.

- Separate stack `mot-remote-ota-pilot` owns a private versioned AES256 artifact
  bucket, retained audit table, manually invoked job Lambda, exact-Thing IoT
  policy and error alarm. No shared ingestion, onboarding, WebFlash or portal
  resource was replaced or modified.
- Job creation was disabled for initial validation, enabled only for the bounded
  probe and returned to `false` after completion.
- Separate firmware environment
  `nanoesp32c6-n16-remote-ota-pre2-b025` contains no embedded display bundle.
  The canonical N16 environment remains unchanged and continues to carry its
  current production display bundle.
- PRE2 is 2,028,672 bytes with SHA-256
  `03e15909d407000cbc0dd6e00befc17d4e8a7100fe8fb311d7d8312f9dd36282`.
  It was written only to B.025's application region at `0x10000`; the ROM
  flasher verified the written hash. NVS, LittleFS, bootloader and partition
  table were not written.
- B.025 connected to AWS, atomically claimed the queued probe with Jobs
  `start-next`, validated target, board, partition schema, size, digest format,
  signature metadata and HTTPS URL, then reported `SUCCEEDED` with reason
  `manifest_probe_valid`. AWS records the job as `COMPLETED`.
- The flashed binary contains the PRE2 identity, but the pre-existing job's AWS
  `statusDetails.firmwareVersion` retained its PRE1 label. The probe therefore
  proves transport and bounded validation, not agreement of installed-version
  audit evidence. A fresh job and explicit running-image identity check are
  required before that acceptance gate can pass.
- Adapter and display update operations remain hard-rejected as
  `transfer_not_implemented_pre1` (the preserved first-increment reason code);
  the module contains no flash-write API and
  the probe did not download an artifact. The display was disconnected and no
  display acceptance is claimed.
- Signature fields are bounded metadata only in PRE2. Cryptographic verification,
  authorization through a portal user/vehicle boundary, final-result ingestion
  into the audit table, actual download, inactive-slot installation, rollback
  and display relay remain open gates.

PRE3 advances the same isolated path without enabling flash writes:

- the new `download-probe` operation disconnects MQTT to release TLS memory,
  downloads the short-lived private S3 URL through the stored Amazon root CA,
  streams through a 2 KiB buffer and checks exact length plus full SHA-256;
- the PRE3 image is 2,031,152 bytes with SHA-256
  `c30bc4f196a886c2cce68b397ff20eb5daac25ad5f68b0ce4f45120ed5460eba`;
- B.025 was application-only flashed and ROM-hash verified, then downloaded that
  exact private object without writing it to flash;
- fresh job `mot-remote-ota-c4ae1bc158ba489e9e03` reached `SUCCEEDED` with
  `download_sha256_valid` and the exact running identity
  `C6-001-REMOTE-OTA-001-PRE3-B025`, resolving the PRE1/PRE2 status discrepancy;
- job creation was returned to `false` immediately after the single job;
- the DynamoDB creation record remains `CREATED` although IoT Jobs is final.
  Automatic final-status ingestion remains an explicit audit gap.

PRE4 through PRE6 add and physically qualify cryptographic release authenticity:

- the isolated stack owns a retained, non-exportable AWS KMS P-256 signing key;
  only the job Lambda receives exact `kms:Sign` permission;
- one canonical binding covers schema, operation, target, board, partition
  schema, version, byte length and SHA-256. KMS signs it with ECDSA/SHA-256;
- the experimental firmware embeds only public key
  `mot-remote-ota-p256-v1` and verifies the DER signature with mbedTLS before
  any HTTPS request;
- valid signed job `mot-remote-ota-1b91e35dc598460dba04` passed on PRE4 and
  reported `SUCCEEDED` / `download_sha256_valid` with the exact PRE4 identity;
- a one-byte signature mutation was rejected by PRE6 before download. Job
  `mot-remote-ota-negative-pre6-bd18f620` reached terminal `FAILED` with reason
  `signature_verification_failed` and the exact PRE6 identity;
- PRE5 made terminal reporting retryable after MQTT callback delivery. PRE6 uses
  AWS Jobs `FAILED` rather than `REJECTED`, because `start-next` has already
  atomically moved the execution to `IN_PROGRESS`;
- PRE6 is 2,033,440 bytes with SHA-256
  `1b12671387a930459eb1116aaa735e26aaf515cfa32a4ced96a973b913793415`.
  Its application-only flash was ROM-hash verified. No OTA slot write occurred.

## Target architecture

The portal is the authorization and observation surface; it never proxies
firmware bytes. The device receives a bounded job document and downloads the
artifact directly from private object storage through a short-lived URL.

```text
Portal -> authorized update request -> isolated OTA control plane
                                      -> device-scoped job
                                      -> signed manifest + short-lived URL

Adapter -> HTTPS download -> own inactive OTA slot
        \-> HTTPS stream -> encrypted BLE -> display inactive OTA slot
```

The initial implementation evaluates AWS IoT Jobs. An alternative is acceptable
only if it preserves equivalent device identity, least privilege, expiry,
idempotency, audit, cancellation, rollout and status semantics.

## Authoritative release contract

One immutable release record binds each artifact to:

- product and exact firmware target;
- chip family, board identity, flash size and partition-schema version;
- firmware and configuration-schema versions;
- byte length and SHA-256 digest;
- cryptographic signature and signing-key identity;
- minimum predecessor, allowed update path and rollback release;
- release notes and creation timestamp.

The private WebFlash artifacts may be reused, but WebFlash and remote OTA must
not maintain competing version or digest records. A short-lived download URL is
transport authorization, not release authenticity.

## Adapter self-update

The adapter must:

1. accept only a device-scoped, unexpired and exact-target job;
2. refuse update start while driving or with unsuitable supply evidence;
3. download over authenticated TLS directly into the inactive OTA slot;
4. verify size, target, partition schema, complete digest and release signature;
5. boot the new image as pending verification;
6. validate startup, NVS migration, credential filesystem, CAN initialization,
   network and configured AWS reconnect without requiring live CAN traffic;
7. confirm the image only after the bounded checks pass;
8. roll back after failure, reset loop or validation timeout; and
9. report exact progress, installed digest, result and failure reason.

Local authenticated OTA, controlled USB WebFlash and physical USB recovery stay
available throughout the sprint.

## Adapter-to-display update

The adapter uses the display target and running firmware already reported over
the bonded encrypted link. It offers only a strictly compatible successor.

- The display artifact is downloaded at update time; it is not compiled into
  the adapter application.
- Prefer bounded streaming through RAM. Persistent staging on adapter flash is
  permitted only after its partition, wear and cleanup behavior are reviewed.
- The existing v2 BLE records, per-record CRC, inactive-slot write, interruption
  safety and full-image SHA-256 checks remain the transport baseline.
- The display must independently verify the signed release contract before slot
  activation; trust in the portal, URL or adapter alone is insufficient.
- A network or BLE interruption leaves both running applications selected and
  supports a bounded restart or offset-based resume without stale partial-image
  activation.
- Adapter self-update and display update are separate jobs and state machines,
  even if the portal later presents them as one guided maintenance sequence.

The initial display target is the A/B-capable 1.85C. Display Long has now also
completed its independent qualification. DualEye still requires independent
qualification but is deliberately deferred until after portal management and
controlled production integration. The current 1.28-inch C6 partition layout
is excluded until a separately accepted A/B repartitioning path exists.

## Work packages

### A. Isolated AWS control plane

- define the signed release manifest and immutable artifact ownership;
- create a separate, default-disabled infrastructure stack;
- restrict job creation and artifact access to exact test Things and objects;
- add expiry, cancellation, idempotency, audit, logs, metrics and alarms;
- expose read-only job status and an administrator-prepared/user-confirmed
  request boundary without changing the existing productive update route;
- prove stack deletion or disablement leaves telemetry and WebFlash unchanged.

### B. Experimental adapter self-update

- create a dedicated N16 remote-OTA environment and firmware identity;
- implement job reception, guarded HTTPS download and signature verification;
- implement pending-image health confirmation and automatic rollback;
- retain configuration and credentials across success and rollback;
- exercise wrong-target, corrupt, unsigned, expired and replayed jobs.

### C. Downloaded display relay

- remove the generated embedded display bundle from the experimental adapter;
- resolve one compatible display release from the signed manifest;
- stream or bounded-stage the artifact and serve it through the accepted BLE
  OTA-v2 protocol;
- add display-side release-signature verification and resume semantics;
- report download, BLE transfer, verification, reboot and reconnect separately.

### D. Portal pilot surface

- show installed adapter and display identities plus compatible target releases;
- require explicit confirmation for each target;
- show scheduled, downloading, verified, installing, booted, validated, failed
  and rolled-back states without implying success early;
- keep the feature invisible for non-allowlisted users, vehicles and devices.

### E. Integration and promotion

- bring the experimental work onto the then-current canonical production source;
- inventory every intervening production firmware and BLE-contract change;
- rebuild and rerun canonical firmware, display and focused OTA tests;
- prove the remote-OTA build no longer embeds a display image;
- perform a fresh controlled physical acceptance on the integrated artifacts;
- make a separate decision for productive policy, portal exposure and rollout.

### PRE12 inactive-slot write evidence

- The experimental adapter streams the signed artifact through
  `esp_ota_begin` / `esp_ota_write` / `esp_ota_end` into the partition returned
  by `esp_ota_get_next_update_partition`; it rejects the running partition and
  never calls `esp_ota_set_boot_partition`.
- Success additionally requires a complete SHA-256 pass over bytes read back
  with `esp_partition_read`, not merely the HTTPS stream digest.
- B.025 running `C6-001-REMOTE-OTA-001-PRE12-B025` claimed job
  `mot-remote-ota-cd2d76482aea43018b15` for the exact 2,037,776-byte PRE8 target.
- The physical gate failed safely. ROM verification of `app1` against PRE8
  reported a full-image digest mismatch; an earlier read showed the first
  65,536 bytes were identical, locating the divergence later in the image.
- The target slot was not activated. PRE12 remains in `app0`; the job was
  canceled and `EnableJobCreation=false` was confirmed on the isolated stack.
- MQTT terminal-status delivery also disconnects before AWS records the
  readback failure. Slot integrity and result transport are therefore separate
  open defects, and neither may be represented as a successful remote update.

### PRE13 corrected write evidence

- Full readback located the PRE12 interruption at file offset 243,147; bytes
  after that point were predominantly erased `0xFF`, proving a truncated
  transfer rather than random flash corruption.
- PRE13 retains the current REV62/product additions, gives OTA work priority
  over telemetry/backfill publication and retries transient HTTPS interruption
  up to three complete attempts. Every retry starts with a fresh inactive-slot
  erase through `esp_ota_begin`; partial bytes are never mixed with a successor.
- Job `mot-remote-ota-33c5c8b6732543edba04` completed on B.025 with running
  identity `C6-001-REMOTE-OTA-001-PRE13-B025` and reason
  `inactive_slot_written_verified`. AWS records one succeeded Thing and no
  failed, rejected or timed-out Thing.
- The adapter downloaded, wrote and read back all 2,037,776 bytes. A separate
  ROM `verify-flash` over `app1` at `0x510000` matched the canonical PRE8 binary.
- `app0` remains selected and no activation API is present. Job creation was
  returned to `false` after the single controlled job.

### PRE14 controlled activation evidence

- The ESP32-C6 runtime has bootloader rollback enabled. The adapter persists the
  exact job and target version before selecting the already verified inactive
  partition; the AWS execution remains `IN_PROGRESS` across the reboot.
- On its first boot, PRE14 observes `ESP_OTA_IMG_PENDING_VERIFY`. It reconnects
  to AWS before calling `esp_ota_mark_app_valid_cancel_rollback`; PRE13 reports
  `boot_rollback_detected` if the target fails before confirmation.
- Signed `adapter-update` job `mot-remote-ota-f0be29cbfd26427f8c18` downloaded,
  wrote and read back all 2,022,112 bytes, selected `app1`, booted
  `C6-001-REMOTE-OTA-001-PRE14-TARGET-B025` and completed as `SUCCEEDED` /
  `activated_boot_confirmed` under that exact running identity.
- The canonical target SHA-256 is
  `eb28c075bd488fc5300467ffdd333302370694905505ec0c2aaa575b07149d24`.
  Independent ROM `verify-flash` over active `app1` matched the complete image.
  A subsequent controlled restart again reported PRE14 and an idle OTA state.
- The isolated stack was returned to `EnableJobCreation=false`. No shared
  production stack or canonical firmware entry point was enabled.

### PRE15/PRE16 rollback and recovery evidence

- PRE15 intentionally attempted a pre-confirmation reset, but the condition was
  too narrowly tied to one image-state branch and the image reached
  `activated_boot_confirmed`. This run is retained as negative evidence; it is
  not counted as a rollback pass. The normal path was tightened so only NEW or
  PENDING images enter validation and only an already VALID image may resume a
  previously interrupted success report.
- PRE16 made the failed health check explicit with
  `esp_ota_mark_app_invalid_rollback_and_reboot`. It booted in
  `ESP_OTA_IMG_PENDING_VERIFY` (`state=2`), rejected itself and the ESP-IDF
  bootloader returned to the prior confirmed PRE15 slot.
- Job `mot-remote-ota-05b0f232c9954f44a0bc` reached terminal `FAILED` with
  running fallback identity `C6-001-REMOTE-OTA-001-PRE15-ROLLBACK-TEST-B025`
  and reason `boot_rollback_detected`. The PRE16 target SHA-256 was
  `d8ac3825ef0015c45e0a3e1cdaccac5e1adf6597922a92da66a1af9a0203612c`.
- USB recovery then wrote only the active application region with the accepted
  PRE14 image. ROM write verification passed; PRE14 booted with the same home
  WLAN, AWS certificate, `ml-pilot-025`, CAN profiles and retained configuration.
  NVS, bootloader and partition table were not written.

### PRE17-PRE20 interruption evidence

- PRE17 added a one-shot reset after 262,598 staged bytes. Job
  `mot-remote-ota-ea74a47a0ebfc7e2f95e` resumed after reboot with a complete
  fresh attempt, erased the target slot again, wrote and verified the full
  2,022,112-byte PRE14 image and completed as `SUCCEEDED` /
  `activated_boot_confirmed`. No partial bytes were reused. This physically
  passes the adapter download/flash-write interruption gate.
- PRE18 and PRE19 were diagnostic confirmation-interruption attempts. PRE19
  proved that the selected target was `ESP_OTA_IMG_NEW` and that its first boot
  entered `ESP_OTA_IMG_PENDING_VERIFY`, but neither attempt retained evidence
  that the intended reset occurred before confirmation. They are not counted as
  confirmation-interruption passes.
- PRE20 was the final bounded attempt. Job
  `mot-remote-ota-517d9ee34a6e3dfeb032` used artifact SHA-256
  `fe2e3ded4e668c9880d6de4f0332c3bf47dc4e6f75ded1b0d2404d93a2fb8b4f`, but
  its explicit terminal reason was `confirmation_interruption_not_observed`.
  This is fail-closed test evidence, not a pass. A deterministic interruption
  between pending boot and image confirmation remains open.
- Application-only USB recovery restored the accepted PRE14 image in `app0`.
  Write verification passed and B.025 reported the exact PRE14 identity, home
  WLAN, retained AWS credentials and vehicle configuration, with remote OTA
  idle. The display remained disabled and disconnected.
- The isolated stack finished `UPDATE_COMPLETE`, `EnableJobCreation=false`, its
  Lambda error alarm was `OK`, and no remote-OTA job remained `IN_PROGRESS` or
  `SCHEDULED`. The reconciler retained PRE20's exact version, digest and reason.

### PRE21-PRE24 pending-confirmation interruption evidence

- PRE21 proved that coupling the reset to a continuous MQTT interval was not
  deterministic under B.025's repeated short AWS connections. PRE22 introduced
  a fail-closed pre-activation `armed22` marker; PRE23 proved that the marker is
  written before selecting the NEW target and that the target subsequently
  boots as PENDING_VERIFY.
- PRE24 used a serial hardware watcher rather than MQTT timing. It detected the
  exact log `activation record running=app0 stateResult=0 state=2` and asserted
  RTS immediately, before any stable AWS confirmation window. The watcher
  recorded `REMOTE_OTA_PENDING_RESET_TRIGGERED`. PRE24 booted again with the
  same exact firmware identity, retained WLAN, credentials and vehicle identity,
  and job `mot-remote-ota-95cca4e4642d0e455725` reached `SUCCEEDED`.
- The physical pending-confirmation interruption therefore passes. The device
  status reason nevertheless remained `confirmation_interruption_not_observed`;
  external reset classification is an open audit defect and prevents closing
  the combined acceptance gate. The audit item otherwise retained the exact
  PRE24 SHA-256
  `ee751fe830cacbb5650b101162b1b77488ce2dcea4917f7445a634ae34e47e07`.
- Application-only USB recovery restored exact PRE14 after the test. The final
  stack is `UPDATE_COMPLETE`, `EnableJobCreation=false`, the Lambda alarm is
  `OK`, and there are no active or scheduled remote-OTA jobs.

### PRE29 confirmation-interruption audit closure

- PRE29 repeated the external watcher test with the activation record retained
  across the pending boot. The watcher observed
  `activation record running=app0 stateResult=0 state=2` and recorded
  `REMOTE_OTA_PENDING_RESET_TRIGGERED` before confirmation.
- The second boot completed job `mot-remote-ota-79fdc3defe99ebb1e89e` as
  `SUCCEEDED` / `activated_boot_confirmed_after_interruption`, closing the
  PRE24 reason-mapping defect. The exact 2,023,776-byte artifact has SHA-256
  `1cb072a8e99e1da74c63becb6c4315c435d6496a3e051e0ce947df2db5b9af2f`.
- Application-only recovery restored exact PRE14 and ROM write verification
  passed. Home WLAN, AWS credentials, vehicle identity, NVS and the disabled
  display state were retained. The remaining combined interruption work is the
  controlled network-loss matrix.

### PRE30/PRE31 controlled network-loss evidence

- PRE30 services AWS Jobs responses for a bounded three-second window after
  `start-next`. On the iPhone hotspot it received empty and queued responses in
  102-208 ms. Non-writing job `mot-remote-ota-5d4264eee084e4dc3c02`
  completed `SUCCEEDED` / `manifest_probe_valid`.
- The first network-loss run exposed that all three HTTPS attempts were consumed
  immediately while offline. It stopped after 678,342 bytes, failed closed and
  did not activate the incomplete slot.
- PRE31 defers retryable transfers while offline. The accepted run stopped after
  1,235,398 bytes and emitted `network retry deferred`. No further attempt or
  activation occurred until the hotspot returned.
- After reconnection PRE31 began a fresh transfer rather than reusing partial
  bytes, received and verified all 2,022,112 PRE14 bytes, and only then selected
  the inactive slot. Job `mot-remote-ota-5c10da30f93b559ba032` completed
  `SUCCEEDED` / `activated_boot_confirmed` with exact PRE14 SHA-256
  `eb28c075bd488fc5300467ffdd333302370694905505ec0c2aaa575b07149d24`.

### Isolated portal authorization and final audit ingestion

- The same isolated stack now owns a separate HTTP API, Cognito JWT authorizer,
  release catalog and portal Lambda. It reads the authoritative
  `UserVehicleAccess` table and permits only the ACTIVE OWNER of
  `ml-pilot-025`, exact Thing `mot-esp32c6-4085d9`, explicit confirmation and an
  administrator-prepared READY release with a future expiry.
- Missing or invalid JWT returned HTTP 401. Wrong user, vehicle or Thing returned
  indistinguishable 404; missing confirmation returned 400; an expired prepared
  release returned 404. With all user gates valid, the closed administrative
  job gate returned alarm-neutral 409. No negative test created a queued job.
- Request IDs are bounded and map to deterministic job IDs, so a retry cannot
  create a second job for the same confirmed request. The job creator records
  requester, vehicle, Thing, version and digest in the audit item.
- A one-minute isolated reconciler reads AWS IoT Jobs and updates the retained
  audit item. It imported the real PRE14 `SUCCEEDED` /
  `activated_boot_confirmed` result and PRE16 `FAILED` /
  `boot_rollback_detected` result with exact firmware identities and hashes.
- Change Set `remote-ota-portal-audit-20261104` added only isolated resources and
  modified the existing job Lambda in place. No shared stack or resource was
  replaced. `EnableJobCreation=false` remains effective.

### PRE32 signed compatibility matrix

- Canonical schema V2 binds exact target, board, chip, 16 MB flash size,
  partition schema, predecessor, version, artifact size and SHA-256 under the
  existing KMS P-256 signature.
- Live job-Lambda tests rejected wrong target, board, chip, flash size and
  partition schema with their exact mismatch reasons before job creation.
- B.025 rejected correctly signed job `mot-remote-ota-a22e511445ed14d1f7cd`
  with a deliberately wrong predecessor as `FAILED` /
  `predecessor_mismatch`. Its 126 ms execution window and the absence of a
  transfer attempt confirm rejection before download or flash writing.
- PRE6 already provides the physical corrupt-signature rejection. Contract
  tests cover missing/invalid signatures, bounded artifact size/digest checks
  and schema rejection; deterministic request IDs reject conflicting replay,
  and the live portal test rejects expired prepared releases.
- PRE32 was removed application-only and exact PRE14 SHA-256
  `eb28c075bd488fc5300467ffdd333302370694905505ec0c2aaa575b07149d24`
  was restored in `app1`. Support status confirmed PRE14, retained WLAN and an
  idle OTA state. The isolated stack returned to `UPDATE_COMPLETE` with job
  creation disabled.

### PRE33 downloaded display staging foundation

- A separate `nanoesp32c6-n16-remote-display-ota-b025` build keeps the
  productive N16 path unchanged and contains no embedded display image or
  `_binary_data_mot_display_185c_ota_bin_*` symbol.
- The signed V2 release contract now selects an exact hardware profile by
  operation. `display-update` accepts only the 1.85C target, Waveshare board,
  ESP32-S3, 16 MB flash and `esp32-s3-default-16mb-v1` partition schema; the
  existing adapter operations retain their C6 contract.
- Before accepting a display release, the adapter requires the bonded display's
  reported target and exact predecessor version. It downloads the artifact over
  authenticated HTTPS into `/remote-ota/display.bin.tmp`, verifies exact size
  and SHA-256, then atomically publishes `/remote-ota/display.bin`.
- The existing encrypted BLE OTA-v1/v2 service now reads bounded chunks from
  that verified LittleFS file instead of a linked application symbol. The job
  remains in progress until the display reconnects and reports the requested
  running target and version; only then is the staged file removed and success
  reported.
- PRE33 builds successfully at 2,054,944 bytes with SHA-256
  `84d0f8e18c0792a5ea1309ada754ba8d81649e9d65b6c40301418d658f960148`.
  Twenty-one focused cloud/firmware contract tests pass. It is installed on
  B.025 and the isolated AWS package is deployed; the productive adapter path
  remains unchanged.
- The additive signed-manifest-v2 characteristic stays within the physically
  qualified 236-byte BLE boundary. PRE43 reconstructs the canonical
  `MOT-REMOTE-OTA-V2` release locally and verifies exact target, predecessor,
  successor, image size, SHA-256, signing-key identity and the KMS P-256 ECDSA
  signature before calling `Update.begin`. Missing or invalid signed metadata
  fails closed, and the full received artifact is hashed again against the
  signed digest before activation.
- The final USB receiver baseline `MOT-DISPLAY-1.85-REMOTE-OTA-PRE43` is
  1,597,792 bytes with SHA-256
  `1af7dc218f7f345a6104b7a46d42d7175a9e6f5781812818054e341a2e3efb18`.
  The physically transferred `MOT-DISPLAY-1.85-REMOTE-OTA-PRE44` artifact is
  1,597,792 bytes with SHA-256
  `2f05e7e6bbc01feb8f97d9ac4296d0555b4a6d391d5903e8c88ab204aad9f92b`.
  PRE43 initially exposed excessive temporary BLE and OTA task reservations;
  releasing scan state and reducing both bounded workers to 8 KiB removed the
  descriptor crash and OTA-task start failure.
- Job `mot-remote-ota-4df9988459dd582a1657` physically passed the signed
  PRE43-to-PRE44 display path. The display accepted the compact KMS manifest,
  transferred all 1,597,792 bytes over encrypted BLE-v2, completed both full
  artifact and ESP-image hash checks, activated the inactive slot, rebooted as
  exact PRE44 and restored the bonded characteristic path. The 224-byte
  request/read transport took tens of minutes and is retained only as a
  reference/fallback; the next transport increment uses BLE control with a
  temporary private adapter-to-display WiFi data channel. The display will not
  receive portal credentials or direct portal access.
- AWS recorded the same job prematurely as `FAILED` /
  `display_stage_commit_failed` even though the committed artifact remained
  available and the display completed it successfully. Device outcome and AWS
  audit therefore disagree; the atomic-stage result/reporting defect is the
  next fail-closed correction before interruption testing.
- PRE45 corrects that mismatch by checking the exact durable destination after
  `LittleFS.rename`; a false return is tolerated only when the final file exists
  at the already verified exact length. Its separate adapter build creates a
  one-client WPA2 AP on the station channel with random credentials, a random
  route token and a 15-minute lifetime. The encrypted bonded-BLE grant is 119
  bytes. During the lease, scans and WiFi-profile changes are suppressed so a
  lost Internet uplink does not tear down the adapter-local transfer.
- The separate 1.85C PRE45 receiver and PRE46 target use HTTP only against the
  adapter AP and receive no portal or AWS credentials. They validate the KMS
  signature before opening the inactive slot and recheck both the complete
  signed artifact and embedded ESP image before activation. A missing or invalid
  WiFi grant selects the encrypted BLE-v2 fallback. Adapter PRE45 is 2,059,312
  bytes with SHA-256
  `004b4d0abafe35788582aadd1b8f7dc4d38be34790e859d91956615324bb5837`;
  display PRE45/PRE46 are each 2,213,360 bytes with SHA-256
  `18b8c2eb917e28906af66272e23a8f20d47cf3da25e15430d3756e4e7af7f9cc`
  and `a106eaece102964a8a5b29c988899a3e99c66c56d5e57b5b3abb7a4fb05ab57f`.
  Builds and focused contracts pass; physical transfer and interruption gates
  remain open.
- The first PRE45 hardware run exposed an independent 1.85C internal-RAM limit
  while Bluedroid constructed notification descriptors. The display could
  assert in normal operation before an update was started. The private-WiFi
  receiver therefore avoids CCCD subscriptions and polls the existing encrypted
  read characteristics instead. The adapter exposes telemetry as encrypted
  read plus notify, and the display performs all polling in a dedicated
  PSRAM-backed worker so synchronous GATT reads never block LVGL, touch or the
  side key. A subsequent physical normal-mode run connected without the former
  descriptor assert; repeated touch, long holds, page changes and configuration
  writes remained responsive and stable.
- The 1.85C page-return deadline now measures inactivity from the latest touch
  down or side-key down while Settings is open. It no longer continues from the
  time the page was entered while the user changes values. Display Long already
  implements the same last-interaction rule for every touch and Settings
  selection. DualEye currently has neither a Settings page nor a general
  return-to-driving deadline; its bounded Fun page already records touch/page
  activity. Private-WiFi OTA was qualified in the order **1.85C, S3 Long**.
  DualEye remains a later independent target and must retain non-blocking UI
  input plus its own A/B, memory and interruption qualification rather than
  inheriting either accepted display's claim.
- The first complete private-WiFi hardware run transferred the exact signed
  2,211,136-byte PRE46 artifact from B.025 to the 1.85C in seconds. The display
  validated the KMS release, full artifact and embedded ESP image, activated its
  inactive slot, rebooted as exact PRE46 and restored bonded telemetry. Direct
  WiFi transfer is therefore physically proven; BLE remains the fallback.
- Completion initially left the private AP/cloud pause active. A maintenance
  flash then restarted the adapter while the job was still `IN_PROGRESS`; AWS
  immutably recorded job `mot-remote-ota-49b91aed94e8130aea4a` as `FAILED` /
  `predecessor_mismatch`, despite the proven PRE46 device outcome. The adapter
  candidate now defers AP teardown from the BLE callback to its main loop and
  releases the cloud worker on valid peer reconnection. Reboot recovery accepts
  an exact already-running target as idempotent success only after the signed
  job and hardware contract validate. The adapter build and 12 focused
  contracts pass.
- Corrected job `mot-remote-ota-ec9ebe429da8bdd0af20` physically interrupted
  the PRE47-to-PRE48 private-WiFi write. PRE47 remained bootable and restored
  bonded telemetry; the incomplete slot was not activated. A second explicit
  start streamed all 2,215,392 bytes, passed display-side signature, artifact
  and embedded-image verification, booted exact PRE48 and released the private
  AP/cloud pause on peer reconnection. AWS records `SUCCEEDED` /
  `display_booted_reported_target_version`, and `EnableJobCreation=false`.
- The 1.85C receiver target is therefore transport-qualified for this sprint.
  The normal application releases BLE resources before the private-WiFi write,
  pauses telemetry/cloud work and has sufficient memory for the complete signed
  A/B update. A separate OTA-only micro-firmware is neither required nor part of
  the accepted architecture. Production labels, portal management and rollout
  approval remain separate gates.

### S3 Long implementation start

- S3 Long is the second display target and uses the existing exact runtime
  target `lilygo-t-display-s3-long` plus the separate signed hardware contract
  `lilygo-s3-long-default-16mb-v1`. The 1.85C defaults remain unchanged.
- Separate private-WiFi PRE1 through PRE6 environments use the same Arduino 3.3.8 OTA
  implementation as the accepted 1.85C path. The normal Long product
  environment remains on its existing platform and is not replaced.
- The physically transferred corrected PRE2 image is 2,106,832 bytes with
  SHA-256
  `ed04ab5b04b1e5685bd117158fb97f777cc30cc5ace94fbc7ed6f70a00e9a691`.
  PRE3 is 2,106,976 bytes with SHA-256
  `5fe6c17c21d0907a1a570620b7588454e681e84320b5d61eed3d71164e4293a7`.
  The accepted PRE6 image is 2,107,328 bytes with SHA-256
  `81b2427971dfbc45b2881d77de7cf610a1e85eb4553e98a22040a5192bad7a96`;
  the Long candidate builds at 36.0% static RAM and 32.1% of a 6,553,600-byte
  application slot.
- The Long UI offers an update only when a compatible successor is present.
  A release-triggered hold proved unreliable on the Long touch controller, so
  the accepted receiver starts automatically when the deliberate ten-second
  hold threshold is reached. `NICHT AUSSCHALTEN` and `DATENFUNK PAUSIERT` are
  shown as two amber lines above progress.
- PRE2, PRE3 and PRE5 all activated and reported their exact target identity,
  restored BLE and completed their AWS jobs, but left the lit AXS15231B panel
  black until a power cycle. This proved that the failure was controller
  reinitialization, not firmware boot or GPIO1/PWM. PRE6 sends an AXS15231B
  software reset only after QSPI is initialized, then performs sleep-out and
  display-on without replaying the cold-boot sleep-in sequence.
- The separate B.025 adapter target for Long builds at 24.6% static RAM and
  37.6% of its application slot. It is build-qualified only and has not yet
  replaced the installed 1.85C adapter candidate.
- PRE1 was USB-installed on the connected ESP32-S3 Long at
  `/dev/cu.usbmodem1101`; esptool confirmed 16 MB flash and 8 MB PSRAM and
  verified every write. Serial read-back reported the exact PRE1 identity,
  restored the existing B.025 bond and telemetry, and began OTA-manifest
  polling. The allowlisted Long adapter/cloud path then staged the corrected
  PRE2 artifact and job `mot-remote-ota-9a666297011c4f192b59` completed the
  physical PRE1-to-PRE2 private-WiFi transfer. The display wrote all 2,106,832
  bytes, rebooted from `RTC_SW_CPU_RST`, reported the exact PRE2 identity and
  restored its bonded BLE telemetry. The adapter released the private AP and
  cloud pause after peer reconnection. PRE5-to-PRE6 job
  `mot-remote-ota-dc404f63c5a7715eeea7` then transferred all 2,107,328 bytes,
  booted exact PRE6, restored BLE and the cloud/telemetry transports, and ended
  `SUCCEEDED`. The maintainer confirmed that the panel returned by itself and
  remained operational without a power cycle. Normal transfer, activation and
  warm panel recovery therefore pass.
- The first PRE7 interruption run did not reach a writable percentage. Direct
  traces proved a deterministic private-WiFi deadlock after exactly 4,080
  bytes: the adapter's stream emitted three 1,360-byte chunks while the S3
  receiver synchronously waited for a full 4,096-byte block. The receiver now
  consumes available TCP data in bounded 1,024-byte reads and applies the
  ten-second limit only to true data inactivity. Display builds also assert at
  compile time that their identity fits the 48-byte BLE field (47 characters
  plus terminator), preventing the silent truncation found in the first USB
  diagnostic label.
- The corrected predecessor `MOT-S3-LONG-PRE7-USB-WIFI-FIX` then advanced over
  private WiFi and was physically power-interrupted at 33%. On reconnect it
  booted unchanged, the panel and normal functions were available, and B.025
  read back the exact predecessor identity; the partial PRE8 slot was not
  activated. The interrupted execution was explicitly canceled with reason
  `physical_write_interruption_33_percent`.
- The clean completion retry reused the immutable 2,107,424-byte PRE8 artifact,
  SHA-256
  `9d5a120bae13da4ae2f0bd4638dc30a370cf417f33afbcf82912d0fa7a378b7e`.
  Exact PRE8 booted and reconnected; AWS job
  `mot-remote-ota-49ecd94278cd11f917c9` ended `SUCCEEDED` /
  `display_booted_reported_target_version`. The isolated job-creation gate is
  `false`. S3 Long normal transfer, warm panel recovery, physical interruption
  safety and clean retry all pass; this display target is transport-qualified.
- Maintainer sequencing now explicitly defers DualEye. The next sprint slice is
  portal management for prepared releases, explicit user confirmation, status
  and audit visibility. After that, the experimental adapter/display work is
  reconciled with intervening productive firmware changes and integrated
  through a controlled production path. Neither step implies rollout approval.
- The portal-management candidate is repository-complete and default-disabled.
  Owner-authorized read routes expose only compatible prepared release summaries
  and the 20 newest matching audit summaries; neither exposes the signed job
  document, artifact URL or signature. The separate Software-Updates page reuses
  Cognito and the authorized vehicle list, requires an exact vehicle-to-Thing
  mapping, displays target, predecessor, version, size, SHA-256 and expiry, and
  renders retained status/reason.
- Starting remains impossible unless AWS reports its administrative gate open
  and the user checks the explicit confirmation. The candidate enables the page
  only under `/motbeta/`; production `/dashboard/` stays disabled and the stack
  remains at `EnableJobCreation=false`. Eighteen focused release/portal
  contracts plus Python and JavaScript syntax validation pass. The replacement-
  free AWS Change Set was deployed. OWNER catalog/history reads returned 200
  with one release and 20 bounded audit entries; a confirmed start returned 409
  `remote_ota_job_creation_disabled`, and the alarm is `OK`. Hosted beta upload/
  browser acceptance initially remained open. The maintainer subsequently
  uploaded the candidate to `/motbeta/` and confirmed that the management page
  and retained update history are both visible. The closed-gate interaction
  check and one later explicitly confirmed B.025 pilot run remain the next
  gates; this is not rollout approval.
- The hosted closed-gate interaction check passed. Before the live portal run,
  current AWS telemetry proved B.025 was exact PRE45, so the stale PRE14 READY
  entry was superseded rather than allowing a downgrade. The replacement was a
  two-hour schema-V2 `probe` bound to exact
  `C6-001-REMOTE-OTA-001-PRE45-DISPLAY-WIFI-B025`. It validates target,
  hardware contract, predecessor and KMS signature but deliberately performs no
  artifact download, flash write or reboot.
- The maintainer explicitly confirmed and started the probe from `/motbeta/`.
  Portal-created job `mot-remote-ota-529f472dbd960ae2e06a` completed
  `SUCCEEDED` / `manifest_probe_valid` and reported exact PRE45. The job gate was
  closed immediately after creation and is again `false`; the stack is
  `UPDATE_COMPLETE` and the alarm is `OK`.
- Final ingestion exposed a DynamoDB pagination defect: `Limit=25` was applied
  before the status filter, so older audit rows could hide the new CREATED item.
  The reconciler now paginates filtered scans and caps the collected work set at
  25. Eighteen focused contracts pass, its replacement-free change set is
  deployed, and the retained portal entry now agrees with IoT Jobs on terminal
  status, `manifest_probe_valid`, exact PRE45 identity and SHA-256. The portal-
  management gate is closed; production reconciliation is next.
- Reconciliation added the separate
  `nanoesp32c6-n16-remote-ota-integrated-s3-long-b025` RC path without changing
  the existing production entry point. It uses the REV62 source set and B.025
  TPMS/BM2 configuration plus the qualified S3 Long OTA contract, but no
  embedded display bundle. RC1 is 2,061,552 bytes with SHA-256
  `57c8c8d0647edca17d159119a0afe4996c744cd71e6f54bc1d9e5a308c00997e`;
  the unchanged productive B.025 bundle rebuilds at 4,100,016 bytes. Binary
  inspection finds TPMS, journey-energy and remote-OTA symbols in RC1 and the
  embedded 1.85C symbol only in the legacy bundle build.
- The maintainer started exact PRE45-to-RC1 from `/motbeta/`. Portal-created job
  `mot-remote-ota-b8f710e5ef7c204af463` completed `SUCCEEDED` /
  `activated_boot_confirmed`, reporting exact RC1 and the accepted digest. Live
  AWS state also reports unchanged S3 Long PRE8. Audit, IoT Jobs and device
  state agree; the job gate is `false`, stack `UPDATE_COMPLETE` and alarm `OK`.
- The hosted portal distinguishes targets: adapter releases use
  `Adapter-Update starten`; display releases use `Update auf dem MOT Adapter
  starten` and explain the subsequent local ten-second touch/button hold. The
  `portal2` HTML and JavaScript read back byte-identically from `/motbeta/`. An
  adapter-only update correctly offers no display update afterward.
- The accepted implementation is promoted into explicit production build
  profiles without removing the historical PRE/RC evidence. B.025 now builds
  through `nanoesp32c6-n16-b025-prod` as
  `C6-001-REV63-AWS-BATMON-TPMS-OTA-S3-LONG-B025`. The 2,061,568-byte image
  has SHA-256
  `44dd241787c8a55989935ffc3ff7fab8c00e215877da989e78c8f5216ac1e5e3`,
  uses the production-neutral OTA compile boundary and contains no embedded
  display application. The qualified display profiles are
  `MOT-DISPLAY-1.85-0.5.0` and `MOT-DISPLAY-S3-LONG-1.0.0`; both build
  successfully and retain independent downloaded-artifact validation.
- All three production artifacts are private, versioned and AES256-encrypted in
  the isolated artifact bucket. REV63 is the sole READY B.025 catalog entry,
  bound to exact RC1 as predecessor and expiring 2027-02-03. The catalog size
  and digest match S3 metadata. `EnableJobCreation=false`, the stack is
  `UPDATE_COMPLETE` and its error alarm is `OK`; preparation did not create a
  job or update a device.
- The production portal delta is prepared as eight scoped files under
  `build/dashboard/packages/remote-ota-production-2026-11-05/`. It enables the
  page only for the exact `ml-pilot-025` to B.025 mapping while AWS remains the
  independent start gate. Per maintainer operating procedure, the maintainer
  uploads these files to `/dashboard/`; automation must not operate FileZilla.
- The maintainer uploaded the scoped delta to `/dashboard/` on 2026-11-05. The
  new production function was visible from at least two MOT accounts. Complete
  hosted verification is deferred while the web host is affected by a reported
  DDoS incident; this is external availability evidence, not a portal failure.
  The independent AWS job-creation gate remains closed until stable verification.

## B.001 production follow-up

- Generic, display-independent adapter REV65 was installed on B.001 through the
  portal. Job `mot-remote-ota-0338709ce0085f812a32` ended `SUCCEEDED` /
  `activated_boot_confirmed`; retained state reports the exact REV65 identity.
- The job gate was returned to `false`, the used REV65 adapter release was set
  to `SUPERSEDED`, no job remains active, the stack is `UPDATE_COMPLETE` and the
  error alarm is `OK`.
- The paired display reports target `lilygo-t-display-s3-long` and predecessor
  `MOT-DISPLAY-S3-LONG-1.0.0`. The private AES256-encrypted 2,107,456-byte
  `MOT-DISPLAY-S3-LONG-1.0.1` artifact has SHA-256
  `e7889aaafc5eb76694f78176da908671330683d58f5c029882bc8197363c5410`.
  Job `mot-remote-ota-ef18a44b3a1e645cc2bf` transferred and activated it;
  retained state reports exact 1.0.1 and AWS records `SUCCEEDED` /
  `display_booted_reported_target_version`. The used display release is
  `SUPERSEDED`, the gate is closed and no job remains active.
- The amber adapter LED is active only during its blocking artifact download.
  It is inactive during the later adapter-to-display transfer, for which the
  display presents percentage progress. No firmware change is required.
- S3 Long 1.0.2 adds a 500-pixel LVGL progress bar below the retained percentage
  and status text. Its production build and 18 focused contracts pass. The
  exact 2,107,664-byte private artifact has SHA-256
  `7387411b52f957bcafe16211cc340de94008548595fcb69136e6300ef6466dbc` and is
  prepared as `READY` from exact 1.0.1. Physical visual acceptance is deferred
  by maintainer decision; the gate remains closed and no job is active.

## Acceptance gates

- [x] Isolated AWS stack review proves no replacement or mutation of shared
  ingestion, onboarding, WebFlash or portal resources.
- [x] Unauthorized user, wrong vehicle, wrong Thing and expired request fail
  closed before a job or artifact grant is issued.
- [x] Exact artifact, manifest, signature and device-side verification pass.
- [x] Wrong chip, board, flash size, partition schema and predecessor are rejected.
- [x] Corrupt, unsigned, truncated, replayed and expired releases are rejected.
- [x] Network loss and power interruption are exercised during adapter download,
  flash write, pending boot and confirmation. PRE17 passes a forced interruption
  during download/write with a clean full retry; PRE19 proves the pending boot
  state. PRE24 passes the physical pending-confirmation reset under an external
  serial watcher, and PRE29 closes its audit classification with
  `activated_boot_confirmed_after_interruption`. PRE31 additionally passes the
  controlled adapter network-loss case with a deferred, clean full retry.
- [x] Adapter rollback and local/USB recovery pass physically with configuration
  and credentials retained.
- [x] The 1.85C artifact is absent from the adapter image and is obtained only
  through the authorized HTTPS path.
- [x] Network, BLE and power interruption leave the old 1.85C image bootable;
  retry completes the exact artifact without mixed bytes. The earlier BLE-v2
  interruption retained PRE39, and the private-WiFi PRE47-to-PRE48 power
  interruption retained PRE47 before a clean complete retry activated PRE48.
  The S3 Long 33%-write interruption likewise retained its exact USB-fix
  predecessor before the unchanged PRE8 artifact completed successfully.
- [x] The display independently validates target, digest and release signature,
  activates its inactive slot and restores bonded telemetry.
- [x] Job progress, final versions, digests and failure reasons are auditable and
  agree across device, AWS and portal.
- [x] The experimental branch is reconciled with all intervening production fixes
  and promoted into explicit adapter and display production profiles.
- [ ] Canary limits and automatic rollout pause are proven before expansion
  beyond the single controlled reference unit.

## Explicit exclusions

- silent or compulsory fleet updates;
- arbitrary URLs, local firmware files, offsets or generic flashing controls;
- OTA for legacy WROOM, XIAO C6 or older 4 MB LilyGO hardware;
- remote configuration, certificate rotation or ownership transfer;
- 1.28-inch display BLE OTA before a separately accepted partition migration;
- removal of WebFlash, local OTA or physical recovery paths.

## Rollback

Disable the isolated job-creation boundary and expire outstanding jobs and
download grants. The adapter and display retain their last confirmed slots.
Because the new AWS element has distinct resources and policies, disabling or
deleting it must not affect telemetry, onboarding, WebFlash or normal portal
operation. Experimental firmware is recovered through its confirmed OTA slot or
the existing local/USB paths.

## Related documents

- [Remote device management and product firmware targets](../../architecture/remote-device-management.md)
- [Firmware OTA](../../firmware/ota.md)
- [Display BLE OTA](DISPLAY-BLE-OTA-001.md)
- [Controlled WebFlash](WEBFLASH-001.md)
- [MOT Display WebFlash](DISPLAY-WEBFLASH-001.md)

