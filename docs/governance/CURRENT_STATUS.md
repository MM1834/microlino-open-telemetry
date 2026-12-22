# Current Status

**Project:** Microlino Open Telemetry (MOT)

**Status:** `v1.0.0-rc.1` published; REL-001 pilot deployed at `/dashboard/`

**Audience:** Maintainer and contributor

**Governance Version:** 1.0

**Last reviewed:** 2026-12-15

On 2026-12-16 sprint
[IP-AWS-001](../project/sprints/IP-AWS-001.md) started REV81 after a controlled
Pioneer investigation. AWS failed repeatedly on Home WiFi and at -40 dBm on a
mobile hotspot, including after one restart, while AWS registry, certificate,
endpoint and policy checks were clean. A later Home-WiFi restart connected on
its first attempt in 2,824 ms and replayed all 162 cached records. REV81 now
invalidates the cached AWS endpoint on profile/IP/BSSID changes and after three
failed connects, exposes the resolved endpoint IP and gives the isolated
display-build handshake seven seconds. The productive environment builds as
`C6-001-REV81-IP-AWS-FIX`; its 2,095,152-byte application has SHA-256
`ef6c6f16f0e1e009b54c1f4321833ccc03f102fad1f9041137f1a7478ee85577`, and
74 focused contracts pass. Physical qualification of REV81 and reconciliation,
build and qualification of the parallel recorder firmware remain pending.
The first physical REV81 startup on Pioneer subsequently self-recovered after
four AWS failures and connected on attempt five without another restart. Its
successful TLS/MQTT handshake took 4,290 ms, Runtime Diagnostics exposed
endpoint IP `16.171.217.237`, all eight queued records were acknowledged and
CAN, GPS and the paired display remained healthy. The maintainer accepted this
startup/recovery slice and subsequently confirmed the Home/mobile/Home WiFi
transition on a stable WiFi connection. The earlier failure has not been
observed again; automatic recovery cannot be ruled out. The standard N16
firmware is accepted for this scope. The recorder remains a separate target
and its integration is not a PROD release gate.

The maintainer accepted the S3 Long charging summary and the deployed portal
OBD 12-V display and 12-V History. This records acceptance of the deployed
scope, not activation of any additional WebFlash or OTA offer.

On 2026-12-05 the maintainer confirmed a successful Chrome USB WebFlash on
the LILYGO T-Display-S3 Long using the 1.0.6 factory image after adding default
SPI_ATTACH before the ROM JEDEC read. Previously the browser identified the
ESP32-S3 but failed at the flash-ID check; read-only esptool confirmed 16 MB in
both ROM and stub modes on the same unit. This is now an explicit
[WebFlash qualification requirement](../development/release-process.md#webflash-qualification-for-new-chips-and-boards).

On 2026-12-04 the maintainer accepted copying the local Runtime Diagnostics
snapshot on iPhone with C6 N16 `C6-001-REV78-DIAGNOSTICS-COPY`. The
application-only installation on B.025 was flash-verified and the running
version was confirmed over USB and in AWS.

On 2026-12-04 the N16 WebFlash production catalog was updated to the exact
2,093,712-byte REV78 application (SHA-256
`17e720825bca638d4a2afaecef53a013dece4b66e222d432da2f6d1fd754ac59`).
Change Set `webflash-rev78-20261204` completed without replacement. The active
N16 grant was migrated with its expiry preserved. MOT OTA has eight exact
REV78 successors for the existing pilot targets; B.025 already reports REV78.
The exact S3 Long `1.0.7-PRE1` application is available via MOT OTA for
`ml-pilot-033`, `ml-pilot-034` and `ml-pilot-040`. B.025 already reports PRE1.
S3 Long WebFlash stays on 1.0.6 because its production version parameter
only accepts stable numeric versions. No OTA job was started.

The intermittent AWS reconnect investigation is closed for now with its
cause unresolved. The same approximately 18-second `rc=-2` / TLS `-1`
failure was observed on Pioneer with REV74 and REV77 and on B.025 with REV77.
It persisted in some runs after display disconnect and a WLAN change. In
other runs B.025 successfully started and switched between both iPhone
hotspots with the S3 Long connected. Targeted AWS IoT logging for B.025
did not return a broker event even for a confirmed successful connection.
If the issue recurs, capture Runtime Diagnostics before restarting or
opening the serial monitor.

On 2026-12-03 the maintainer physically accepted automatic charging-page
navigation on S3 Long `MOT-DISPLAY-S3-LONG-1.0.6` in both normal and emergency
mode. Charging starts the charging page and charging end restores the selected
driving view. The accepted application is 2,114,240 bytes, SHA-256
`9867e1c249e20d901bc55c0536dca1041d51fef9a2547b8770a9a94e45654caa`.
The 2,179,776-byte WebFlash factory image embeds the identical application at
`0x10000` and has SHA-256
`f57bb10d62e450d5366d7be62604163f9a13728fca985fce4217fec50ef89363`.
Both are private, versioned and AES256 encrypted.

Change Set `display-long-webflash-106-20261203` activated that factory image
without replacement. The grant for `ml-pilot-025` was migrated with expiry
preserved, and the planned first-install grant for `ml-pilot-023` was created.
At publication, `/motbeta/` exposed the Long target selector; the currently
hosted `/dashboard/` did not yet include that selector. The OTA catalog has
exact successor offers from 1.0.3 for `ml-pilot-033` and from 1.0.4 for
`ml-pilot-034` and `ml-pilot-040`. B.025 reports 1.0.6 and its older offer
is superseded. Release publication created no OTA job. The previous factory
and OTA images remain available as rollback references. The accepted USB
application and the new catalog metadata are verified; physical first-install
and OTA acceptance of these exact delivery artifacts remain open.

On 2026-12-03 the maintainer accepted the 1.85C `MOT-DISPLAY-1.85-0.5.6`
production build with the revised normal driving layout. The large figure is
instantaneous power in kW, speed moves to the smaller line, and SOC is hidden
on that page. The emergency layout retains the large speed and SOC. The
maintainer confirmed the layout on hardware and reported successful automatic
BLE reconnection on repeated display power cycles with B.025 left powered on.
The earlier intermittent reconnect issue was not reproduced in that setup.

The PROD-approved application is **2,225,712 bytes** with SHA-256
`a783d4f8e6f79a5aea590d4907940722e826c60258e1be1f3d1eed7fbc741a74`.
This digest identifies the accepted build among local images carrying the same
version string. The 2,291,248-byte factory image embeds the identical
application at `0x10000` with the built bootloader and partition table and has
SHA-256 `26a260be938976145c1ec90db830fc7dad7f63ecb327d02c354fdbce04d44ac9`.
The application-only USB write was hash-verified. N16, S3 Long and 1.85C
build validation and the focused BLE/OTA contracts passed across this work.
The 0.5.6 factory image is active in WebFlash through replacement-free Change
Set `display185-webflash-056-20261203`. The deployed Lambda reports the exact
factory digest. No active 1.85C WebFlash grants existed to migrate. MOT OTA
offers the matching application to `ml-pilot-021` from its reported 0.5.0.
Pioneer and `ml-pilot-025` already report 0.5.6. Their older offers and the
replaced `ml-pilot-021` offer are superseded. No OTA job was started by
publication. Previous artifacts remain available for rollback.

On 2026-11-11 the B.036 dual-CAN simulator exposed a production contract drift
while physically exercising REV74 on B.025. Both CAN inputs decoded V1 and
Display-CAN without errors and REV74 retained a complete
`telemetry/state/v1` envelope, but the deployed State-Ingest Lambda rejected the
whole envelope because its allowlist predated the additive BM6
`system/supply_temperature_*` fields. Heartbeats continued independently, so
the portal correctly showed the adapter connected but no fresh vehicle data.
The central Lambda now accepts the five optional temperature fields; no firmware
or per-device change was required. Its previous code is retained as an
AES256-encrypted versioned rollback object. The next live B.025 envelope wrote
fresh Display SOC, speed, odometer, Pioneer SOC, charging state and the false
temperature-valid marker into vehicle state. Nine focused envelope/BM2 contracts
pass. The correction is backward compatible and applies to every release and
vehicle using the shared State-Ingest path.

REV74 is the official MOT N16 production release and physically accepted as the
B.001 successor to REV73 after a local
software reset exposed a shared BLE discovery allocation failure. The matching
ELF resolved the abort through `BLEAdvertisedDevice` copy construction and its
service-UUID vector in `Bm2AdvertisedDeviceCallbacks::onResult`; CAN, AWS and
the earlier regional Lambda throttle were not involved. BM2/BM6 and TPMS scans
now use five-second result-clearing slices, omit BLEScan's by-value completion
callback, stop or defer for OTA priority and enforce free-heap plus contiguous
block guards. The bounded scan completed physically without deferral or reset,
and a subsequent S3 Long `1.0.3` to `1.0.4` display OTA completed while the
REV74 adapter, AWS link and restored display bond remained stable. Three further
preconfigured N16 adapters booted the same 2,091,344-byte image successfully
after hash-verified USB installation. Its private AES256-encrypted OTA artifact
has SHA-256 `f3e2206331716e8956113b0fc3e8df052b159e87dabe351ba2b3f0f966e1a905`.
READY Portal OTA records now replace the corresponding REV71 adapter offers for
`ml-pilot-025`, `ml-pilot-021`, `ml-pilot-023`, `ml-pilot-026` and
`ml-pilot-038`, each bound to its last observed exact predecessor. Direct
OWNER-context smoke testing returned the exact REV74 offer for `ml-pilot-026`.
Publication created no OTA job and did not install firmware remotely.
The maintainer subsequently reported that the same OWNER session showed no
update. Live checks confirmed the access row, REV70 predecessor, READY REV74
record, target allowlist, open gate and deployed Lambda response were all
correct. The portal page was loading `config.js` without a version marker and
could therefore retain an older target map in the browser cache. Its prepared
HTML now cache-busts the REV74 configuration; the maintainer-owned WebPortal
upload and browser verification remain open.
The controlled N16 WebFlasher catalog also resolves to the same byte-identical
application through replacement-free Change Set
`n16-webflash-rev74-prod-20261109`; stack and Lambda read-back match the exact
version, size, digest and private object key. Existing REV71 grants were not
migrated and therefore fail closed until explicitly renewed for REV74. The
previous REV71 application remains the immutable rollback artifact.
The matching private full-layout recovery image is 2,156,880 bytes with
SHA-256 `2d357c3f6a2b34d73e5521f07068d08de718330166a4d005c754904594c539b6`;
full-object read-back passed and its metadata binds the embedded application
digest to the production REV74 artifact.

REV73 is physically accepted on Pioneer/B.001 for the complete S3 Long display
OTA path. A controlled `1.0.3` to `1.0.4` run first lost the iPhone-hotspot
station connection after 103,878 of 2,109,568 bytes. The adapter preserved the
job, reconnected automatically and completed a fresh signed download with exact
size and digest verification. The private adapter AP then streamed all
2,109,568 bytes to the display; the display rebooted, restored its existing BLE
bond and reported `MOT-DISPLAY-S3-LONG-1.0.4`. AWS IoT closed the execution as
`SUCCEEDED` with `display_booted_reported_target_version`. No display hardware,
BLE pairing, artifact, AWS policy or portal-contract defect remained in this
run. REV73 and REV72 are retained as immutable predecessor/audit artifacts;
REV74 is the current physically accepted B.001 and prepared MOT N16 release.

REV72 was repository-qualified for the controlled Pioneer/B.001 adapter from
exact REV71 and is now `SUPERSEDED`. It closes the display-OTA lifecycle defect exposed by
repeated S3 Long updates: a freshly restarted adapter now stages the signed
artifact and waits up to 60 seconds for the bonded display identity instead of
terminally rejecting the job, while orphaned staged files are removed at boot
and display offers, private AP state, cloud pause and staged data are cleared on
a bounded local timeout. The canonical N16 build and 43 focused production/OTA
contracts pass. Its 2,089,184-byte AES256-encrypted application has SHA-256
`fc2860b6a558c0dca1f744e541cb75cce454775de7d02bdd53b37f213e5b01e3`.
Publication created no job and did not install the image.

DISPLAY-DEMO-001 is complete. Two independent ESP32-S3-CAM N16R8 demo hubs now
drive all four maintained display variants without a productive adapter, CAN or
cloud service. A cold-start acceptance restored DualEye 1.28, non-touch 1.28
and 1.85C concurrently on one three-peer hub; the second hub restored S3 Long.
The endless simulation includes drive, charge, GNSS, altitude, TPMS, 12-V/BM6,
warnings and software versions. S3 Long `1.0.4` additionally fixes its local
three-second re-pair action by acting while touch remains held. The source and
hardware behavior are physically accepted for the exhibition setup. Its exact
2,109,568-byte OTA application with SHA-256
`38a9b11a64676a9251d685ed5219bef226f5b7f9fa84cc62045f4429d4011458`
is AES256-encrypted in the private release bucket and remains READY for
`ml-pilot-025`; the successfully installed Pioneer entry is `SUPERSEDED`. Each
record was bound to its exact Thing and predecessor
`MOT-DISPLAY-S3-LONG-1.0.3`. The Pioneer/B.001 display reports exact `1.0.3`
after controlled USB installation. Publication created no OTA job and did not
install the `1.0.4` image.

The C6 AWS IoT Jobs policy migration is complete. All 23 registered
`boardType=esp32-c6` Things now have the shared Remote OTA policy attached; its
six resources are dynamically restricted to the authenticated connection Thing
through `${iot:Connection.Thing.ThingName}`. This avoids the 2-KB hard limit of
the existing per-device policies. B.025 and B.033 remained stable after the
migration. The canonical N16 firmware additionally disables Remote OTA after
two consecutive immediate post-`start-next` broker disconnects, preventing a
missing or regressed Jobs permission from starving normal AWS telemetry. The
canonical build and focused Remote OTA contracts pass.

REV71 remains the immutable predecessor in the controlled
`nanoesp32c6-n16` WebFlasher history and is superseded by REV74 in the private
MOT Portal OTA catalog. It retains REV70 and resets the AWS TLS session,
failure counter and retry backoff immediately after a successful WiFi profile or
IP transition. The 2,088,288-byte application has SHA-256
`a84a122b0320d972529d292630a3f77e59ea99b45404c247bb8a014e85daae10`;
read-back from both private versioned S3 buckets confirms the exact size, digest
metadata and AES256 encryption. Replacement-free Change Set
`n16-webflash-rev71-wifi-session-reset-20261107` reached `UPDATE_COMPLETE`.
The OWNER account assigned to `ml-pilot-026` had an audited exact WebFlasher
grant through 2026-11-09 19:37 CET. The Portal OTA allowlist now covers
`pioneer`, `ml-pilot-025`, `ml-pilot-021`, `ml-pilot-023`, `ml-pilot-026`,
`ml-pilot-033`, `ml-pilot-035` and `ml-pilot-038`, plus the subsequently
confirmed `ml4mot` OWNER target `ml-pilot-034`. The `ml-pilot-026` target is
bound to Thing `mot-ml-b8f6da`; its exact REV70-to-REV71 release was confirmed
through the assigned OWNER context without creating an OTA job and is now
`SUPERSEDED` by its exact REV74 successor.
Its certificate and both required IoT policies are active. A short-lived live
REV70 connection was observed before the adapter returned offline, consistent
with the WiFi/AWS-session transition defect addressed by REV71 rather than a
policy failure. All REV71 adapter offers are now `SUPERSEDED`; compatible
covered vehicles receive exact REV74 successors, while the three adapters
updated directly over USB receive no stale cloud offer. Direct OWNER-context
reads confirmed the exact version, size and digest without starting a job.

BM6 current-temperature forwarding remains included from the accepted REV69
base in the REV71 repository candidate. The qualified live value reaches local/AWS MQTT, cloud current
state, portal and additive encrypted BLE consumption on 1.85C and S3 Long;
BM2 and monitor history intentionally remain temperature-free. Canonical N16,
1.85C and S3 Long builds pass. The private OTA path now contains immutable,
AES256-encrypted artifacts for REV69 (`562f1b0a...803a7`), 1.85C 0.5.2
(`6afee964...5edf`) and S3 Long 1.0.3 (`96aa7686...c9a6`). Six READY records
bind them to the live predecessors of `pioneer`, `ml-pilot-025` and
`ml-pilot-021`; OWNER-context reads return the new adapter and matching display
release for each vehicle. These historical adapter entries were subsequently
superseded first by REV71 and then by the exact REV74 successors; applicable
display entries remain independent.
Physical installation and end-to-end temperature acceptance remain open.

The 1.85C first-install gap is closed at repository-artifact level. A newly
provisioned display exposed that the still-active `0.4.1` factory image can
reboot repeatedly after completing BLE negotiation with the current B.025
adapter, while the current 0.5.x line does not show that failure. The existing
packager now reproducibly replaces only app0 in an accepted full-install base
and verifies bootloader, partition table, exact application marker and hashes.
The prepared `MOT-DISPLAY-1.85-0.5.1` factory image contains the byte-identical
private OTA application (SHA-256 `c12ecceaa4cb798e800f61ff0a10e6981f87bbdac8db09c9bbf85d0bb6a77b83`);
the complete 2,283,392-byte image has SHA-256
`8441dadf60722acf35b7d1d6e71b01851586ae5ee0c0a6b19211f1947496bc24`.
Change Set `webflash-display-185-0-5-1-20261106` activated it in the
onboarding/WebFlash catalog without resource replacement. S3 readback reproduced
the hash, the Lambda is active/successful, N16 remained exactly on REV67 and no
existing 1.85C grant was migrated; the target currently has zero grants.
The release process now blocks future PROD promotion until application, factory
provisioning/recovery, MOT OTA, WebFlash/portal, counterpart compatibility and
required IoT/IAM/KMS policies have each been explicitly closed or marked not
applicable with evidence.

DISPLAY-RANGE-001 has its AWS publisher deployed and its Long candidate flashed.
The existing 30-day learned forecast can now be published by the active vehicle OWNER to one
retained, exact `mot/<vehicleId>/range/profile/v1` topic. The N16 adapter
validates and persists the vehicle profile, combines it with live SOC and sends
only a fresh optional result over encrypted BLE; displays retain no profile or
telemetry. Long PRE5 prefers that result and marks its target SOC label green,
while missing, invalid or expired state uses the unchanged local fixed-range
fallback. Vehicle API/policy tests and canonical N16/Long builds pass. AWS
Foundation reached `UPDATE_COMPLETE`; a live OWNER smoke test published and
read back a valid retained version-1 `pioneer` profile. The connected Long
display was written with hash verification while the separately identified C6
adapter remained untouched. Firmware installation for the selected field-test
adapter plus physical end-to-end acceptance remain open.
B.001 (`mot-esp32c6-daa280`, `pioneer`) is now the selected adapter; its active
IoT policy version 5 grants only the exact Range-profile Subscribe/Receive path
in addition to all previously active ACK paths. Its firmware is deliberately
updated and the road test confirmed the learned target-SOC value reaches the
Long display.
The subsequent road test accepted the cloud target-SOC range on the normal
Long screen. Its `Fahranzeige` candidate now uses the same cloud-first range,
allocates the full detail panel to larger independently positioned indicators
and status values, and passed its Long build. Physical layout acceptance is
open.

REMOTE-OTA-001 has passed its isolated adapter activation, rollback and USB
recovery gates on B.025. The
first PRE12 attempt exposed a real interrupted HTTPS transfer after 243,147
bytes and correctly left the rest of `app1` erased. PRE13 now retries bounded
transient transfers and gives OTA processing priority over the expanded
productive telemetry/backfill path. It downloaded the exact signed 2,037,776-byte
PRE8 artifact, wrote only `app1`, closed the image with `esp_ota_end`, re-read
and SHA-256-verified the complete slot, and reported `SUCCEEDED` /
`inactive_slot_written_verified`; AWS records the job as `COMPLETED`. An
independent ROM full-slot comparison also matched. PRE14 then added a durable
activation record and ESP-IDF pending-verify handling. Signed `adapter-update`
job `mot-remote-ota-f0be29cbfd26427f8c18` wrote and selected the exact
2,022,112-byte PRE14 target, booted `app1`, confirmed AWS connectivity, marked
the image valid and reported `SUCCEEDED` / `activated_boot_confirmed` with the
exact PRE14 identity. A subsequent power-cycle-equivalent ROM verification and
boot retained PRE14; full-slot SHA-256 matched
`eb28c075bd488fc5300467ffdd333302370694905505ec0c2aaa575b07149d24`.
Job creation is disabled. PRE15 exposed that a test reset bound only to one
observed image-state branch could still be confirmed and is retained as negative
evidence. PRE16 then deliberately rejected its pending image through the ESP-IDF
rollback API; the bootloader returned to PRE15 and AWS recorded `FAILED` /
`boot_rollback_detected`. An application-only USB recovery restored PRE14 in
`app0`; WLAN, AWS certificate, vehicle identity, CAN profiles and NVS state were
retained. The productive REV62 additions remain the integration basis.
The isolated stack now additionally exposes a Cognito-JWT-protected pilot API
bound to the exact active OWNER, `ml-pilot-025` and B.025 Thing. Wrong/missing
identity, vehicle, Thing, confirmation and expired prepared release fail before
job creation; the administrative gate remains `false`. A scheduled reconciler
copies real IoT execution status and details into the retained audit table. It
recorded both PRE14 success and PRE16 rollback failure with matching versions,
hashes and reasons. The portal UI was still open at this earlier adapter gate.
PRE17 physically interrupted the adapter after 262,598 staged bytes. The same
job restarted the transfer from a freshly erased slot, wrote and verified the
complete accepted PRE14 image and finished successfully, so partial writes are
not mixed across attempts. PRE19 separately observed the target as NEW and its
first boot as PENDING_VERIFY. PRE20 did not observe its intended reset before
confirmation and recorded the explicit auditable reason
`confirmation_interruption_not_observed`; the confirmation-interruption gate is
therefore still open. B.025 was recovered application-only to exact PRE14 with
WLAN, credentials, vehicle identity and NVS retained. The isolated stack is
`UPDATE_COMPLETE`, `EnableJobCreation=false`, its Lambda error alarm is `OK`,
and no matching job remains active or scheduled.
PRE24 subsequently closes the physical pending-confirmation reset case itself.
A serial watcher detected the target in `ESP_OTA_IMG_PENDING_VERIFY` and asserted
RTS immediately, before stable AWS confirmation. PRE24 rebooted with its exact
identity and job `mot-remote-ota-95cca4e4642d0e455725` reached `SUCCEEDED`.
PRE29 closes the separate classification defect. Its watcher again asserted RTS
in PENDING_VERIFY, and the second boot completed job
`mot-remote-ota-79fdc3defe99ebb1e89e` as `SUCCEEDED` /
`activated_boot_confirmed_after_interruption`. The artifact was 2,023,776 bytes
with SHA-256 `1cb072a8e99e1da74c63becb6c4315c435d6496a3e051e0ce947df2db5b9af2f`.
B.025 was again restored application-only to exact PRE14 with retained WLAN,
credentials and configuration. The remaining adapter interruption work is the
controlled network-loss matrix.
PRE30 made the AWS Jobs request/response exchange deterministic on the iPhone
hotspot; its non-writing probe reached `SUCCEEDED` / `manifest_probe_valid`.
PRE31 then interrupted an adapter transfer at 1,235,398 bytes, deferred while
offline without activating the partial slot, and after network return began a
fresh complete transfer. Exact PRE14 was verified and activated, and job
`mot-remote-ota-5c10da30f93b559ba032` reached `SUCCEEDED` /
`activated_boot_confirmed`. The adapter network-loss gate is now closed.
PRE32 upgrades the signed release binding to schema V2 and adds exact chip,
16 MB flash-size and predecessor-version fields. Live Lambda tests rejected
wrong target, board, chip, flash size and partition schema before creating a
job. B.025 then rejected the correctly signed job
`mot-remote-ota-a22e511445ed14d1f7cd` as `FAILED` /
`predecessor_mismatch` in 126 ms, before download. The adapter was restored
application-only to exact PRE14; WLAN, credentials and configuration remained
intact. The isolated stack is `UPDATE_COMPLETE` and job creation is `false`.
The separate `mot-remote-ota-pilot` stack owns private versioned artifacts,
audit storage, an exact-Thing Jobs policy, a manual job Lambda and an alarm; its
reviewed changes replaced or modified no shared production resource. The
experimental 2,028,672-byte PRE2 adapter image contains no embedded display
bundle and was hash-verified at `0x10000`. B.025 connected to AWS, claimed the
queued probe through Jobs `start-next`, validated its bounded manifest and
reported `SUCCEEDED` / `manifest_probe_valid`; AWS records the job as completed.
The stack now owns a non-exportable KMS P-256 signing key. Its Lambda signs the
canonical exact release binding; PRE6 embeds only the public key and verifies
ECDSA/SHA-256 before download. A valid signed PRE4 job passed authenticated
download and full digest verification. PRE6 rejected a one-byte-mutated
signature before download and reported terminal `FAILED` /
`signature_verification_failed`. Final IoT status ingestion is now supplied by
the scheduled reconciler described above; downloaded display relay remains
absent.
The display was disconnected. The canonical production path remains unchanged,
and reconciliation with intervening fixes is still a mandatory promotion gate.
PRE33 starts the downloaded-display path without changing either canonical
build. Its separate adapter candidate stages an authenticated HTTPS artifact in
LittleFS, verifies size and SHA-256, and serves the committed file through the
already accepted encrypted BLE OTA-v2 transport instead of embedding display
bytes. It accepts only the exact 1.85C/S3/16 MB contract and the predecessor
reported by the bonded display, and waits for the new running identity before
reporting success. The adapter candidate is installed on B.025, its isolated
AWS package is deployed and 21 focused contracts pass. Independent display-side verification of the
KMS release signature is now build-qualified: a compact record remains under
the accepted 236-byte BLE boundary, PRE43 verifies the canonical P-256 signature
before opening its inactive slot and rechecks the complete artifact against the
signed digest before activation. The final 1,597,792-byte PRE43 baseline fixed
temporary BLE/OTA worker heap pressure. Physical job
`mot-remote-ota-4df9988459dd582a1657` then transferred the exact
1,597,792-byte PRE44 artifact over encrypted BLE-v2; independent signature,
artifact-hash and ESP-image checks passed, PRE44 booted and restored the bonded
characteristic path. The transfer took tens of minutes, so BLE remains a
reference/fallback while the next increment uses BLE control plus a temporary
private adapter-to-display WiFi channel, without giving the display portal
access. AWS prematurely recorded `FAILED` / `display_stage_commit_failed` even
though the staged artifact completed successfully; that stage/audit mismatch is
corrected by verifying the durable destination after the atomic rename. PRE45
now provides the first build-qualified private-WiFi slice: bonded encrypted BLE
delivers only a short-lived random AP grant, while the display downloads the
already verified LittleFS artifact from the adapter-local HTTP endpoint. The
display receives neither portal nor AWS credentials, independently verifies the
signed release and complete artifact, and retains BLE-v2 as fallback. The
adapter suppresses scans and profile changes for the bounded AP+STA lease so an
Internet-uplink loss does not tear down the local transfer. Adapter PRE45 and
1.85C PRE45/PRE46 builds pass. The first complete physical private-WiFi transfer
on B.025 moved the exact signed 2,211,136-byte PRE46 image in seconds rather
than BLE's tens of minutes; the display independently accepted the release and
artifact hashes, activated it and rebooted with the exact PRE46 identity. Normal
bonded telemetry returned. The run also exposed two adapter completion defects:
the private AP lease initially remained active after peer reconnection, and an
adapter maintenance reboot then revalidated the still-running job against PRE46
as though it were the predecessor. The candidate now releases the AP/cloud
pause on valid peer reconnection and idempotently reports success for a
correctly signed job whose exact target identity is already running. The
immutable first job consequently remains `FAILED` / `predecessor_mismatch`
although the device outcome passed. The corrected PRE47-to-PRE48 job
`mot-remote-ota-ec9ebe429da8bdd0af20` then closed both gates physically: power
was removed during the first private-WiFi write, PRE47 remained bootable and
reconnected, and a complete retry streamed all 2,215,392 bytes, activated exact
PRE48 and restored bonded telemetry. AWS records `SUCCEEDED` /
`display_booted_reported_target_version`; the isolated job gate is `false`.
This closes the 1.85C transport qualification, including the decision that no
OTA-only micro-firmware is needed. S3 Long is being qualified separately and
does not inherit the 1.85C interruption evidence. PRE1 was USB-installed; the
allowlisted B.025 path then transferred all 2,106,832 bytes of corrected PRE2
over private WiFi. The Long independently accepted the image, rebooted with the
exact PRE2 identity, restored its existing bond and telemetry, and caused the
adapter to release the private AP/cloud pause. Normal transfer and reboot pass.
PRE3 and PRE5 proved that activation, exact identity and BLE recovery could
succeed while the lit AXS15231B panel remained black until a power cycle. The
accepted PRE6 receiver starts automatically at the ten-second hold threshold,
shows the two radio/power warnings on separate amber lines, and performs a
controller software reset after QSPI initialization before sleep-out/display-on.
Job `mot-remote-ota-dc404f63c5a7715eeea7` transferred and activated the exact
2,107,328-byte PRE6 image (SHA-256
`81b2427971dfbc45b2881d77de7cf610a1e85eb4553e98a22040a5192bad7a96`),
restored BLE/cloud/telemetry and ended `SUCCEEDED`; the panel returned without a
power cycle. The Long normal-transfer/warm-restart gate passes. The first PRE7
interruption attempt exposed an S3-specific TCP boundary deadlock: the adapter
had emitted exactly three 1,360-byte chunks while the receiver waited for a
full 4,096-byte read. The accepted receiver now consumes available TCP bytes in
bounded 1,024-byte blocks with an inactivity timeout; a compile-time assertion
also prevents display firmware identities from exceeding the 47-character BLE
contract. With that fix installed as `MOT-S3-LONG-PRE7-USB-WIFI-FIX`, the
private-WiFi transfer advanced normally and power was removed at 33%. The
incomplete slot did not activate; the exact USB-fix predecessor booted, the
panel remained usable and BLE reconnected. A clean retry then transferred the
unchanged 2,107,424-byte PRE8 artifact (SHA-256
`9d5a120bae13da4ae2f0bd4638dc30a370cf417f33afbcf82912d0fa7a378b7e`),
booted exact `MOT-DISPLAY-S3-LONG-REMOTE-OTA-PRE8-WIFI` and restored the
bonded path. AWS job `mot-remote-ota-49ecd94278cd11f917c9` ended `SUCCEEDED` /
`display_booted_reported_target_version`, and job creation is disabled. The S3
Long normal, warm-restart and interruption/retry transport gates pass.
DualEye transport qualification is deliberately deferred by maintainer
decision. The default-disabled portal-management candidate is now repository-
complete. Its Cognito-protected catalog and history routes authorize the exact
active OWNER/vehicle/Thing before reading isolated state and return only release
metadata or audit summaries. The Software-Updates page requires an exact
vehicle-to-Thing configuration, the server job gate and explicit confirmation;
it displays target identity, predecessor, digest, expiry and terminal reason.
The replacement-free AWS Change Set is deployed. OWNER catalog/history reads
returned 200 with one release and 20 bounded audit entries; a confirmed start
returned 409 `remote_ota_job_creation_disabled`, the job gate remains `false`
and the alarm is `OK`. The candidate enables the page only under `/motbeta/`;
`/dashboard/` stays disabled. The maintainer uploaded the candidate to
`/motbeta/` and confirmed that both the management page and retained update
history are visible.

The portal pilot window is now complete. The stale PRE14 READY entry was
superseded before opening the gate because live AWS state identified B.025 as
exact `C6-001-REMOTE-OTA-001-PRE45-DISPLAY-WIFI-B025`. A two-hour, non-writing
schema-V2 `PORTAL-MANAGEMENT-PROBE-001` bound to that predecessor was offered in
`/motbeta/`. The maintainer explicitly confirmed and started it through the
portal; job `mot-remote-ota-529f472dbd960ae2e06a` completed `SUCCEEDED` /
`manifest_probe_valid` with exact PRE45 identity. The job gate was closed
immediately after creation and is again `false`.

This run also exposed that DynamoDB applies `Scan Limit` before a filter: more
than 25 older audit rows could hide a new CREATED job from the reconciler. The
isolated reconciler now paginates filtered scans and caps the resulting work set
after collection. Its replacement-free change set is deployed, and the portal
audit now agrees with IoT Jobs on status, reason, version and digest. The stack
is `UPDATE_COMPLETE` and its alarm is `OK`. REMOTE-OTA-001 now proceeds to
controlled production-path reconciliation and integration; this does not make
the isolated pilot jobs or experimental firmware production releases.

Production-path reconciliation is now physically accepted on B.025. The
separate `nanoesp32c6-n16-remote-ota-integrated-s3-long-b025` environment keeps
the REV62 TPMS, journey/trip, BM2, offline-cache and telemetry sources, retains
the qualified S3 Long private-WiFi contract and removes the embedded display
bundle. Its 2,061,552-byte RC1 artifact has SHA-256
`57c8c8d0647edca17d159119a0afe4996c744cd71e6f54bc1d9e5a308c00997e`;
binary inspection proves the productive features are linked and the embedded
1.85C image is absent. The unchanged B.025 production bundle also rebuilds, at
4,100,016 bytes.

The maintainer started exact PRE45-to-RC1 through `/motbeta/`. Portal job
`mot-remote-ota-b8f710e5ef7c204af463` completed `SUCCEEDED` /
`activated_boot_confirmed` with exact
`C6-001-REV62-REMOTE-OTA-RC1-S3-LONG-B025`; live AWS state retained S3 Long
PRE8. Audit version and digest agree, the gate is again `false`, the stack is
`UPDATE_COMPLETE` and the alarm is `OK`.

The hosted portal now distinguishes adapter installation from display staging.
Adapter releases say `Adapter-Update starten`. Display releases say `Update auf
dem MOT Adapter starten` and instruct the user to hold touch or the button on
the display for ten seconds. `/motbeta/` HTML and JavaScript read back byte-
identically with the `portal2` cache marker. No display update was offered after
the adapter-only RC1 run, as expected. The controlled single-unit implementation
and integration gates are closed.

The controlled production promotion is repository- and AWS-complete. The B.025
production entry point now resolves to the downloaded-artifact implementation
as `C6-001-REV63-AWS-BATMON-TPMS-OTA-S3-LONG-B025`; its 2,061,568-byte image
has SHA-256
`44dd241787c8a55989935ffc3ff7fab8c00e215877da989e78c8f5216ac1e5e3` and no
embedded display binary. Separate production profiles build exact
`MOT-DISPLAY-1.85-0.5.0` and `MOT-DISPLAY-S3-LONG-1.0.0`. All three artifacts
are private, versioned and encrypted. REV63 is prepared as the sole READY B.025
release from exact RC1; catalog and S3 size/digest agree. No job was created:
the gate and output remain `false`, the stack is `UPDATE_COMPLETE` and its
alarm is `OK`. The scoped `/dashboard/` upload package is ready for the
maintainer's manual WebPortal upload; FileZilla is explicitly maintainer-owned.
The maintainer uploaded that scoped package on 2026-11-05, and the new function
was visible from at least two MOT accounts. Full hosted verification is pending
because the web host is affected by a reported DDoS incident; the AWS update
gate therefore remains closed. Canary expansion, automatic pause policy and
fleet rollout remain deferred.

The controlled production OTA path has since been exercised on B.001
(`mot-esp32c6-daa280`, vehicle `pioneer`). The adapter now runs the generic,
display-independent `C6-001-REV65-AWS-BATMON-TPMS-OTA-B001`; portal job
`mot-remote-ota-0338709ce0085f812a32` ended `SUCCEEDED` /
`activated_boot_confirmed`. REV65 adds an amber status-LED blink for an adapter
artifact download; it is already inactive during the subsequent display-local
transfer, where the display shows percentage progress. The gate was closed immediately afterward, the
used adapter release was superseded, no job remains active, the stack is
`UPDATE_COMPLETE` and its alarm is `OK`. Live retained state reports the paired
display as `lilygo-t-display-s3-long` with exact predecessor
`MOT-DISPLAY-S3-LONG-1.0.0`. Portal job
`mot-remote-ota-ef18a44b3a1e645cc2bf` staged and transferred the encrypted,
hash-verified 2,107,456-byte 1.0.1 artifact successfully. The display now
reports exact `MOT-DISPLAY-S3-LONG-1.0.1`; AWS records `SUCCEEDED` /
`display_booted_reported_target_version`. The used display release is
superseded, the gate is closed, no job remains active and the alarm is `OK`.
S3 Long 1.0.2 adds a 500-pixel progress bar beneath the retained percentage and
status text. Its production profile and 18 focused OTA contracts pass; the exact
2,107,664-byte encrypted artifact is prepared from predecessor 1.0.1. By
maintainer decision the physical visual acceptance is deferred. The release
therefore remains `READY` while the job gate is `false` and no job is active.

AUTH-RECOVERY-001 is complete. Cognito email login aliases and verified recovery
channels are separate attributes; the administrative invitation path had set
only the alias. The production audit found 18 enabled/confirmed pilot accounts
but only one `email_verified=true` record. The onboarding commands now set the
verified attribute for the same administrator-checked invitation address. A
dry-run-first migration updated the remaining 17 accounts, aggregate read-back
confirmed 18/18 verified recovery channels, and the reported pilot account then
accepted normal masked-email password-reset delivery. Public self-registration
and later email-change verification remain unchanged.

TRIP-RESET-001 is deployed. C6 N16 REV62 publishes and offline-caches the
decoded Microlino Trip counter; AWS begins an independent period when it first
observes a decrease of at least 0.5 km. Dashboard and Drive view expose the
Trip-based distance, journey time and energy efficiency before the existing
since-charge period, while leaving values unavailable until a reset is actually
observed. B.025 runs `C6-001-REV62-AWS-BATMON-TPMS-B025`; USB write, boot,
LittleFS cache and AWS reconnect passed. Portal upload remains maintainer-owned.
The generic N16 pilot artifact `C6-001-REV62-AWS-TPMS` is also build-qualified
and packaged without a B.025-specific migration address; it has not been
flashed to another adapter yet. The updated portal was uploaded by the maintainer.
The 2026-11-04 follow-up also evaluates offline-journal Trip samples in the
Notification path, including older batches arriving after a newer live value,
and does so idempotently. Live and offline journey qualification now share an
inclusive 2.0 km minimum instead of 3.0 km; all SOC and energy plausibility
requirements remain in force.
The `pioneer` follow-up then proved that AWS had detected three resets while a
stale Vehicle API package still returned no Trip period. A focused 48-test
foundation run passed, only `mot-dev-vehicle-api` was updated with an S3
rollback package, and live read-back now returns `0.5 km` from the latest
reference. The N16 candidate also prevents a recovered active journey from
counting adapter power-off time; short pauses remain part of elapsed journey
time until the established ten-minute boundary. Its canonical build passes;
installation remains pending.

DISPLAY-BLE-OTA-001 adds a build-qualified, display-initiated local update path
for the 1.85C candidate. First installation remains WebFlash. A bonded display
may explicitly request one exact target image embedded in the N16 adapter over
encrypted GATT; the display writes its inactive application slot and requires
record CRC plus complete SHA-256 verification before activation. The 1.85C,
DualEye and 1.28 receiver builds pass, but only 1.85C is enabled: DualEye has no
bundled target yet and the current 1.28 partition layout is unsuitable for safe
A/B OTA. The 1.85C interrupted-transfer rollback and complete PRE39-to-PRE40
transfer now pass physically; PRE40 rebooted and reported its new identity.
The current additive increment also lets a bonded display report its actually
running target and firmware version to the adapter. The adapter forwards changes
and bounded daily refreshes through AWS as optional system state, and the portal
renders the last confirmed values without changing older-pair behavior.
PRE40 now freezes the PRE39 feature set under a strictly newer identity and adds
an explicit comparison against the ESP image's embedded SHA-256 before slot
activation. Its exact 1,544,704-byte application has SHA-256
`5113d98b6866a24b338ab00046fe007caa3989f737fde3882035d49de445f834`.
REV59 embeds that byte-identical file, passes at 66.3% application flash and was
written hash-verified to both B.025 slots with NVS and all TPMS assignments
retained. Its subscription-settle guard resolved the physical PRE39 Bluedroid
race. A controlled interruption left PRE39 bootable and reconnectable; the next
complete transfer activated PRE40, whose boot and adapter identity report were
captured serially. The 112-byte request/read transport is functional but much
too slow for a polished production experience. PRE40's new digest-comparison
path was subsequently exercised by the strictly newer PRE42 image. No WebFlash
catalog was changed.

OTA-v2 now passes physical PRE41-to-PRE42 acceptance. It retains the 112-byte v1
fallback and adds a separate encrypted record carrying 224 data bytes in a
236-byte record; MTU 517 is negotiated only during an explicitly started update.
REV60 was hash-verified in both B.025 slots and embedded byte-identical PRE42.
The complete 1,545,888-byte transfer selected v2, ran for about five minutes,
passed per-record CRC and complete ESP-image SHA-256 validation, activated the
inactive slot and rebooted as PRE42. The display then restored its normal bonded
telemetry connection and the maintainer confirmed PRE42 locally. Eleven focused
contracts and both canonical builds pass. Public WebFlash and a production label
remain separate release actions.
The accepted source state is now also selected by the product build entry
points: the display default builds PRE42, and canonical `nanoesp32c6-n16` builds
REV60 with its byte-identical generated PRE42 bundle. The verification build
uses 23.6% display flash and 66.4% adapter flash; 12 OTA and 21 TPMS contracts
pass. No device flash or public catalog update was performed by this repository
promotion.

The stable successor is now published. Canonical N16 `C6-001-REV61-AWS-TPMS`
embeds byte-identical `MOT-DISPLAY-1.85-0.4.1`, while the WebFlash catalog also
offers that display identity as a full ESP32-S3 factory image. Replacement-free
Change Set `webflash-rev61-display-185-0-4-1-20261030` reached
`UPDATE_COMPLETE`; private S3 read-back reproduced both release hashes, Lambda
is active/successful and XIAO plus both 1.28-inch slots were unchanged. Grants
remain exact-release and were not migrated. The remaining field sequence is a
new N16 grant, adapter WebFlash to REV61 and PRE42-to-stable local display OTA.

DISPLAY-S3-LONG-001 is complete. `MOT-DISPLAY-S3-LONG-PROD-REV01` provides the
wide 3.4-inch LILYGO T-Display-S3 Long product with the encrypted BLE display
contract, state-aware driving/charging UI, manual speed warning and a persistent
local emergency view. Its 1,642,256-byte application has SHA-256
`98e509243a43ba46b06c0ec638fbfef37412404e81efdf55abc644fc5b3b621e`.
The identical complete USB image cold-started on all three physical samples,
including the previously gallery-dependent panel. The two-minute charging dim,
touch wake, driving restore and permanent SY6970 status-LED suppression passed
physical acceptance. TPMS and 12-V monitor end-to-end values, WebFlash and
adapter-bundled BLE OTA remain explicitly separate qualifications.

DISPLAY-S3-LONG-002 releases `MOT-DISPLAY-S3-LONG-PROD-REV02` as the stable
successor. Its locally persisted `MENU FIX`, `AUTO` and `FAHRT FIX` modes either
retain the menu or expose range, valid altitude, trip distance/time, average
consumption and peak recuperation in the standard home view; charging still
forces its state-specific presentation. The canonical 1,650,672-byte image has
SHA-256 `bfdf17bd3e6647c2b225c28d1c949b4b2272ab2ad997ee0568c9a045d34ea321`
and was written hash-verified to physical Display 1 and Display 2. Display 3
accepted the same behavior before the production identity freeze. Live-value
accuracy and transitions remain scheduled for the next suitable drive;
target-specific WebFlash and adapter-bundled BLE OTA are deliberately deferred
to the separate `OTA über das MOT-Portal` work package. Existing display BLE-OTA
components may be reused there, but no parallel S3-Long update path is being
completed in DISPLAY-S3-LONG-002.

UI-FRESH-001 defines and implements one freshness presentation for Dashboard,
Fahrt, MOT Lite, MOT Lite Fahrt and speed/power History. Below 24 hours the
selected locale receives a relative age; older values use local date and time,
always in the form `Stand: … · aktuell|veraltet`. Existing signal thresholds do
not change. MOT Display was reviewed separately: its live BLE packets expire
after about 2.5–3.5 seconds and become unavailable, because the current local
contract has neither retained AWS timestamps nor a reliable wall clock. Focused
contract and JavaScript syntax tests pass; hosted multilingual acceptance is
open.
The general Dashboard's 12-V board-network card now applies its requested
signal-specific one-hour boundary. It shows a relative `Stand: … · aktuell`
below that boundary and retains a plausible last voltage with full local date,
time and `veraltet` after it. BM2 source age is included in the effective
measurement time; explicit invalid state still renders the value unavailable.
The portal files were subsequently uploaded and the maintainer accepted both
fresh/stale timestamp presentations plus the explicit History refresh action in
the hosted portal on 2026-11-06.

The passive B.025 ECU-version investigation found VCU software `7.23.1885`
byte-identically on Standard-CAN `0x700` and Display-CAN `0x606`, matching the
vehicle display. Display-CAN additionally carried strong IPC `1.3.0` (`0x604`)
and BDU `1.1.0` (`0x0AC`) candidates. `ECU-SW-001` implements these receive-only
fields for REV49 across decoder, local UI, AWS/local MQTT, dashboard and an
additive MOT Display screen with raw evidence and confidence retained. Adapter
and all three display-target builds pass; deployment and physical end-to-end acceptance
remain open. A repeat check with the vehicle switched on received more than 28,000
valid Standard-CAN frames but no `0x105`; the external temperature layout remains
unconfirmed and is excluded from that increment.

MOT Lite REV14 brings the confirmed Standard-CAN V1 subset of that work to the
original WiCAN without adding Display-CAN or MOT Display. Its passive V1
allowlist now includes cyclic `0x700`; the shared decoder supplies the VCU
`major.minor.build` value to local diagnostics and retained
`telemetry/state/v1` as `vehicle/vcu_software_version`. V2, IPC/BDU candidates,
unconfirmed temperature IDs and every CAN transmit path remain unchanged or
excluded. The build uses 74.1% application flash and 13.1% static RAM, and 29
focused Lite contracts pass. OTA installation and physical V1/cloud read-back
remain open.

AWS-ABRP-001 is deployed for the explicitly requested `ml-pilot-027`
AWS-to-ABRP bridge. Its isolated, default-disabled SAM stack reads
only fresh canonical SOC from the existing VehicleState table, keeps the ABRP
app key and vehicle telemetry token in Secrets Manager and sends a SOC-only ABRP
v2 `APP_OBD` point at most once per minute. It changes neither firmware nor the
shared ingestion path and cannot select another vehicle when deployed with the
reviewed parameter. Focused source-selection, DynamoDB Decimal, payload and
stale/replay tests pass. After one safely rejected pre-send Decimal mismatch,
the corrected manual invocation sent fresh `display/soc=39`, received HTTP 200
and stored the success checkpoint. The maintainer confirmed the intended ABRP
vehicle and authorized activation. The reviewed update changed only the new rule
and its permission; the rule is now enabled once per minute. Three scheduled
invocations completed with zero errors, and the checkpoint advanced to fresh
`display/soc=40` with HTTP 200.
The bridge now additionally requires fresh `charging/is_charging` and
`charging/plugged` state and maps the combination to the official ABRP v2
`chargingState` values. The first extended live invocation sent SOC 41 with
`CHARGING_UNKNOWN`, received HTTP 200 and persisted the combined checkpoint;
current Lambda error metrics are empty. No firmware or shared ingestion resource
changed.
ABRP did not visibly present the state until the bridge additionally supplied
fresh signed vehicle power, matching the accepted MOT ABRP v2 payload profile.
The live follow-up sent `CHARGING_UNKNOWN` with `-2216 W`, received HTTP 200 and
was visibly accepted by ABRP during charging. The maintainer accepted the active
charging case; plugged-idle and unplugged transitions remain later field
observations.

After a VCU incident, the owner decided to keep the MOT adapter for
`ml-pilot-027` inactive. The isolated bridge stack now has its vehicle-scoped
manual mode enabled. Its new Cognito-protected endpoint accepts SOC only from
the active OWNER and expires values after 24 hours. The dashboard candidate now
uses an independently feature-gated desktop/mobile menu and a persistent page
for repeated manual readings instead of a timed popup. Manual points deliberately
omit charging, plugged and power state. The stack is `UPDATE_COMPLETE`, the
schedule remains enabled, an unauthenticated request returns 401 and the empty
initial state fails closed as `manual_soc_missing`. The maintainer uploaded and
accepted the complete protected desktop/smartphone menu, repeated SOC-entry and
ABRP-transfer workflow. A repeat check confirmed the apparent stale ABRP
`Zuletzt gesehen` display was only an unrefreshed ABRP browser view; refreshing
showed the correct current timestamp and value. AWS-ABRP-001 is complete.

On 2026-12-15 the maintainer retired this special-case assignment. The
`ml-pilot-027` stack remains retained but now has schedule and manual entry set
to `false`; its EventBridge rule reads `DISABLED`. A separate automatic
`pioneer` successor for the active OWNER `news@muehlberg.ch` is deployed and
active in automatic mode. Its dedicated secret passed the contract check, the
direct adapter sender is confirmed disabled, and a controlled fresh invocation
sent SOC 100, `PLUGGED_IN` and 64 W with ABRP HTTP 200. The separate Pioneer
stack is `UPDATE_COMPLETE`; its one-minute EventBridge rule is `ENABLED` with
the exact Lambda target and source-bound permission. The maintainer subsequently
confirmed the Pioneer update visibly in ABRP from the MOT Portal/AWS path; the
successor is accepted end to end.

The earlier 30-day SMS administrator approvals for the confirmed Swiss
destination of `news@muehlberg.ch` on `pioneer` and `ml-pilot-025` expired on
2026-11-20. On 2026-12-15 the approval model was extended with an explicit
permanent-until-revoked mode. The actively assigned confirmed associations for
`ml-pilot-024`, `ml-pilot-030`, `ml-pilot-025`, `pioneer`, `ml-pilot-027` and
`ml-pilot-022` now have permanent exact fingerprint/user/vehicle approvals;
`ml-pilot-024` retains its independent user opt-in off. The dispatcher newly
rechecks `ACTIVE` vehicle access before every SMS, in addition to all existing
verification, country, sender, rate, spend and alarm gates. The old
`xrpioneer2` approval was audited and revoked after read-back showed its OWNER
assignment had already been `REVOKED` on 2026-11-29. Privacy-safe preflight for
`news@muehlberg.ch`/`pioneer` reports every gate true and no expiry. No test SMS,
rate entry or December spend resulted from the migration.

The user subsequently enabled both vehicle opt-ins. All readiness gates now pass
for `pioneer` and `ml-pilot-025`. A real qualified `ml-pilot-025`
`SUPPLY_UNDERVOLTAGE` event at `11.36 V` is stored as `DISPATCHED`, with an email
message identifier and SMS status `SENT`; the maintainer confirmed receipt of
both channels. The 12-V undervoltage notification path is therefore physically
accepted.

The front-door warning now uses a separate localized ASCII-only SMS template
bounded to one 160-character segment. This removes the observed
`MESSAGE_FORMAT` rejection caused by the Unicode email wording; the localized
email remains unchanged. Focused SMS approval, status, template and stack
contract tests pass. Two exact Lambda code updates plus the Notification
function's access-table environment/IAM addition are active with rollback
versions retained; no unrelated function setting or policy resource changed.

The 12-V board-network sprint now has an authenticated local BM2/BM6 assignment
workflow in REV48. A two-minute WebUI search lists bounded compatible
candidates, stores one selected address/protocol in NVS and supports
unassignment; normal capture accepts only that identity. A shared five-slot
registry reserves the board battery and four wheel positions, but TPMS pairing
stays disabled until real sensors are qualified. On 2026-10-28 two external BLE
TPMS formats were decoded in the MacBook discovery tool and all four sensors of
the first family returned plausible loose-wheel measurements near 2 bar. A
passive engineering decoder for both formats was then built and installed
application-only on B.025 as `C6-001-REV52-AWS-BATMON-TPMS-B025`; the flash hash
and boot passed. After moving B.025 closer and waking the loose-wheel sensors by
removing and refitting them, the adapter decoded all four first-family identities.
The final status contained 56 accepted and zero rejected frames, with pressures
of `195–201 kPa` at `17 C`; `5BF838` additionally showed the expected `0 kPa` to
`201 kPa` removed/refitted transition. Wheel assignment and display/cloud
publication remain explicitly open. B.025 also physically decoded second-family
sensor `TPMS1_010433` with identity `010433` and factory position 1. This exposed
and corrected a 100 kPa conversion error: the transmitted 0.1 kPa field is
already gauge pressure and must not receive an atmospheric subtraction. The
corrected application-only image was rebuilt, digest-verified and reflashed;
repeated post-fit observations were `160–161 kPa` at `25–26 C`. A reference-gauge
comparison remains open due to fitting-related air loss. The universal and B.025
migration firmware targets build successfully. The optional encrypted
display-management increment remains open.
The subsequent B.025 provisioning candidate enables the four existing wheel
slots through the authenticated Local devices page. A bounded scan exposes only
physically decoded `tpms-00ac` and `tpms-0100` candidates; bind requires an
observation from that active window, duplicate wheel identities are rejected,
and per-wheel unbind retains the existing same-origin protection. The candidate
build passes all 12 decoder tests, uses 36.8% of the application capacity and was
installed application-only with a matching flash digest. Physical provisioning
on B.025 assigned `5BF838` front-left, `5B1D12` front-right, `5AAC6A` rear-left
and second-family `010433` rear-right. All four bindings were read back unchanged
from NVS after an adapter restart. The discovery scan now spans the full advertised
two-minute window and explicitly resumes Display BLE advertising at scan end.
The authenticated browser mutation path remains open for separate acceptance;
Display and cloud publication are not enabled by this increment.
The B.025 transition image has additionally been installed application-only and
hash-verified. Its migrated AEG identity, FFF0/FFF4 capture at `12.94–12.95 V`,
bounded one-sample History query and concurrent encrypted DualEye stream pass.
The maintainer accepted the complete WebUI lifecycle—unassign, bounded search,
reassign—and the corresponding DualEye presentation. The assignment and display
operation also survive adapter and display restarts. Further monitor models and
display-originated administration remain follow-up scope.

REV53 now consumes the four persisted TPMS assignments as a fresh wheel snapshot
and publishes it through encrypted MOT Display, AWS and local MQTT. The accepted
bindings remain `5BF838` front-left, `5B1D12` front-right, `5AAC6A` rear-left and
`010433` rear-right, and were read back unchanged after installing REV53. All
three display targets build with the shared `<=1.70 bar` red, `1.71–2.00 bar`
normal and `>2.00 bar` amber profile. The 1.28-inch non-touch target now includes
the previously missing compact tyre/12-V page without history. The B.025 build
uses 36.8% of its application capacity and was flash-verified. Its first bounded
45-second background scan completed with AWS healthy and without the duplicate
BLE payload heap failures seen in the former continuous two-minute scan. Physical
fresh pressure presentation after waking the installed wheels and portal static
deployment remain open.
The stream now also has explicit restart and age semantics: no tyre value is
restored after adapter boot; an observed value is current for ten minutes,
marked as the last value through one hour and unavailable afterwards. Per-wheel
BLE stale flags plus AWS/local-MQTT `valid`, `stale` and `age_s` fields carry the
same state to all displays and the portal without weakening pressure colors.
REV54 and the 1.28-inch `RC13` image were flash-verified on B.025 and the connected
display. The `mot-aws-3-1` foundation update completed successfully, and a
controlled adapter restart stored four fresh `valid=false` wheel signals plus
`tyre_pressure_alarm=false` in DynamoDB while retaining older numbers only as
invalid historical state.

The TPMS cloud pilot now uses an idempotent daily email instead of an immediate
email. A fresh `<=1.70 bar` observation reserves one event per user, vehicle and
Zurich calendar day; the existing day-end scheduler sends it without invoking
SMS. The code-only `mot-dev-notifications` update is deployed and healthy, all
160 Notification tests pass, and `ml-pilot-025` has confirmed email plus the
tyre-pressure email option enabled while its tyre-pressure SMS option is false.
No event was manufactured from the older retained pressures because all four
wheel-valid signals were false after the adapter restart.

On 2026-10-29 a generic `C6-001-REV55-AWS` adapter image used during the display
OTA work temporarily removed the compile-time TPMS decoder from B.025; NVS and
all four wheel bindings remained intact. The current B.025 pilot profile was
rebuilt with the latest embedded display OTA bundle and written hash-verified to
both application slots as `C6-001-REV55-AWS-BATMON-TPMS-B025`. Read-back again
shows the four expected bindings. A complete two-minute scan received second-
family `010433` twice at `137` and `138 kPa` with `14` and `13 C`, respectively;
the three sleeping first-family sensors emitted no packet in that window. After
scanning released the radio, the PRE39 1.85C display found B.025 at `-65 dBm`,
negotiated MTU 128, read capabilities and OTA characteristics and reported its
display identity successfully. A physical gauge then independently confirmed
the stable `138 kPa` observation as `1.38 bar`, closing the second-family
pressure-conversion gate. The same test exposed a mechanical accessory risk:
the short usable valve thread can leak unless the external sensor is tightened
firmly, so decoder acceptance is not a sensor-product recommendation.

REV56 promotes the passive, assignment-gated TPMS receiver into the canonical
`nanoesp32c6-n16` production profile. Both qualified advertisement families are
compiled in, while an unassigned adapter remains inactive and publishes no tyre
value; the B.025 profile now inherits the same feature and adds only its controlled
12-V migration address. This repository promotion does not advance the public
WebFlash catalog. Canonical and B.025 REV56 builds passed at 24.3% RAM and 66.3% application
flash. Their application SHA-256 values are
`a785d632480453a3b0e14bd34694ba76659963322f74a200ca4adeca6f1d7681`
for canonical N16 and
`b9608743bfa1d2c7f3380247012496d0fb4de593a0bfcd303a4994e22b8578b7`
for B.025; binary string inspection confirms both intended REV56 identities.
Focused TPMS capture/stream contracts pass 21 tests. The repository promotion is
complete. The canonical application was subsequently written hash-verified to
both B.025 OTA slots without touching NVS. It booted as
`C6-001-REV56-AWS-TPMS`, reconnected to AWS as `ml-pilot-025`, and read back the
same four assignments: `5BF838` front-left, `5B1D12` front-right, `5AAC6A`
rear-left and `010433` rear-right. Public WebFlash activation remains a separate
release action. The connected 1.85C display most recently identified itself as
`MOT-DISPLAY-1.85-0.4.1-PRE39`; it is the newest repository prototype candidate,
not a productively released display version.

REV51 adds deduplicated BM2 two-minute History recovery for the C6 N16 path.
The adapter persists a UTC-bucket cursor, queues only unseen plausible voltage
records through the acknowledged offline cache, and retains the existing live
five-minute voltage publication. The deployed Backfill Lambda accepts
`supplyVoltage` only in the `6–18 V` range, and the Vehicle API/portal marks
reconstructed samples as `bm2_ble_history`. Both affected Lambdas are active;
the write-free production validation rejected an intentionally invalid 24-V
sample. After installing REV51 on `pioneer`, multiple acknowledged batches were
stored with two-minute keys and source `bm2-history-backfill-v1`; inspected
values span the expected 12-V operating range and include a newest `13.10 V`
sample. Firmware-to-AWS recovery is therefore physically accepted. Static portal
source-label publication remains a separate release action.

The current firmware candidate no longer abandons the BM2 History query when
the monitor reports more samples than the adapter's 8-KiB diagnostic buffer can
hold. It records the monitor's total count but requests at most 2,048
four-byte samples and exposes the total, requested count and truncation state in
the local diagnostic JSON. Both BM2 commands remain read-only; the candidate
does not clear, configure or otherwise write monitor state. Physical
qualification must still establish whether the BM2 interprets a bounded E3
request as the newest N samples. Until that test passes, recovery of the latest
window after a large retained history is a hypothesis rather than accepted
behaviour.

Physical B.001 qualification on `pioneer` then closed that protocol-order
question. BM2 reported 10,124 retained samples and returned the requested 2,048
samples completely. The first raw History values matched the simultaneous
`13.57 V` live reading, while the raw final value was `12.74 V`, proving that E3
orders its bounded response newest first. The firmware candidate now reverses
complete four-byte records once after transfer so every downstream consumer
receives the established oldest-to-newest order. This corrects reconstructed
UTC buckets, `latestVoltageV`, display History and AWS backfill without writing
or clearing any BM2 state.

The corrected B.001 candidate subsequently reported its normal REV65 identity
for `pioneer` at 2026-11-06 11:10:46 CET. Before that restart, the unnormalised
candidate had already stored 1,991 `bm2-history-backfill-v1` rows across the
mirrored 68-hour interval. A bounded production correction backed up all
affected rows, removed that exact received-at cohort, mirrored 1,930 rows into
their physically established timestamps and preserved 61 pre-existing live
History rows at colliding keys. Verification found zero rows from the erroneous
cohort and exactly 1,930 rows marked `historyOrderCorrected`; endpoint values
are now `12.73 V` at the old edge and `13.57 V` at the current edge. The backup
SHA-256 is
`dd8d29134c3ba7aee894bd0e266f7fa57aeee5c31555c45778da9f460f2d26ca`.
No BM2 state was changed. At the final 11:26 CET check, no new native History
batch had arrived after the corrected firmware start and live voltage validity
was false, so renewed physical BM2 availability remains to be observed.

The follow-up observation separated cloud transport from BLE recovery: B.001
continued publishing current AWS heartbeats while board-voltage validity stayed
false and no native corrected-order batch arrived. The root cause was a stale
asynchronous Bluedroid client state: after the protocol session had been closed,
`BLEClient::isConnected()` could remain true and permanently block the next
scan. The repository candidate now retries the GATT close once per second until
the transport actually becomes idle, exposes `disconnectAttempts`, and never
starts a competing scan over the stale connection. Physical recovery after
installation remains open.

The next B.001 observation showed that the stale close itself can return an
error, so repeatedly issuing the same close cannot guarantee recovery. The
candidate now preserves the still-live protocol, FFF3 characteristic and FFF4
subscription when close fails, and reuses that bounded BM2/BM6 session for the
next scheduled capture. A successful asynchronous close still clears the
session through the normal disconnect callback. This avoids both a competing
scan and the previous protocol-less dead state; physical acceptance remains
open after installation.

The retained-session candidate still exposed a distinct pre-subscription
failure on B.001: two connection attempts failed before protocol selection and
76 subsequent closes returned errors, leaving no reusable FFF3/FFF4 session.
After three such failed closes, the repository candidate now performs a bounded
shared BLE-stack rebuild with `BLEDevice::deinit(false)`, reconstructs Display
BLE and the BM2/TPMS scanner, and immediately schedules a rescan. WLAN, AWS,
NVS, sensor assignments and BatMon state are untouched. Display BLE explicitly
clears only its deleted-server connection flag. The diagnostic exposes
`bleStackRecoveries`; physical recovery remains open after installation.

The following diagnostic isolated a separate candidate-selection defect rather
than a slow BM2 read. The persisted binding remained
`9c:1d:58:12:74:6e`, but an unbound FFF0 device seen during an earlier pairing
window remained in `bm2CandidateAddress` as `79:10:a1:01:6e:e5`; all three
automatic connection attempts consequently targeted the wrong device. The
candidate now promotes only an advertisement whose address exactly matches the
persisted binding into automatic BM2/BM6 acquisition. Unbound pairing results
remain isolated in the chooser until explicit binding, and starting a new
pairing window clears prior automatic candidates. A failed three-attempt cycle
also returns to scheduled acquisition after the normal refresh interval rather
than remaining permanently failed. Physical acceptance remains open.

BM6 discovery and history are now physically qualified on B.025 with monitor
`3C:AB:72:EA:95:68`. After closing the smartphone app and resetting the stale
GATT owner, the shared production decoder subscribed to FFF4, repeatedly decoded
`13.36 V`, `10 C` and `100%`, and completed the official-app-sized read-only
history request. The accepted window is 1,438 half-hour records / 43,140
minutes in normalized oldest-to-newest order, with `12.33 V` minimum,
`13.37 V` maximum/latest and no values below `12.0 V`. The implementation now
handles AES padding and a terminator embedded after data in the same notification.
It is compiled through `MOT_BOARD_NETWORK_BM2` in the canonical N16 production
environment and enters the existing board-network snapshot; the stable external
source label remains `bm2_ble` for BM2/BM6 compatibility.

REV67 promotes that qualified BM6 window into the shared
12-V cloud History capability. It reuses the acknowledged offline journal with
an additive `bm6-history-backfill-v1` source, preserves the native 30-minute
cadence and a separate persistent cursor, and returns
`supplySource=bm6_ble_history` through the Vehicle API. The original source-less
BM2 envelope remains accepted for compatibility. History read access is available
to ACTIVE OWNER and VIEWER assignments for their assigned vehicle; no assignment
or cross-vehicle authorization rule is widened. The focused backend suite passes
39 tests and the canonical `nanoesp32c6-n16` firmware build succeeds at
2,069,246 bytes, 24.6% RAM and 37.8% flash. AWS deployment and physical BM6
upload/read-back on `ml-pilot-021` remain release evidence to obtain.

REV67 is now available through the controlled `nanoesp32c6-n16` OTA-MOT/
Web-Flasher path. The 2,069,344-byte private artifact has SHA-256
`8d7964ee416bd600058da50826cf60869003b5c5344efcca1d316b7ff922b000`;
S3 read-back confirms its size, digest metadata, AES256 encryption and versioned
object identity. Replacement-free Change Set
`webflash-rev67-n16-bm6-history-20261106` reached `UPDATE_COMPLETE` without
changing other firmware targets. The explicitly requested pilot accounts for
`pioneer`/`ml-pilot-025` and `ml-pilot-021` have active N16 grants through
2026-11-13 18:31 CET, and both account-context reads return the exact REV67
version, size and digest. Installation and subsequent BM6 History cloud
read-back from `ml-pilot-021` remain the physical acceptance steps.

The first REV67 availability attempt updated the separate user-granted
Web-Flasher catalog but did not populate the vehicle-bound Software-Updates
page. That mismatch is corrected in the actual OTA-MOT control plane. The
replacement-free `rev67-multitarget-ota-mot-20261106` update expands the exact
allowlist from one target to `pioneer`, `ml-pilot-025` and `ml-pilot-021`, with
their individual Thing and certificate bindings; the stack reached
`UPDATE_COMPLETE` and its error alarm is `OK`. Three separate READY catalog
records bind the same immutable REV67 artifact to each adapter's currently
reported predecessor. OWNER-context reads return REV67 for all three vehicles,
and the start gate is open through only that exact three-Thing boundary. The
hosted portal already maps `pioneer` and `ml-pilot-025`; the scoped
`remote-ota-rev67-three-vehicle-2026-11-06/config.js` package adds
`ml-pilot-021`. Its maintainer upload remains required because project policy
does not permit automation to operate the hosting FileZilla session.

The first REV67 OTA-MOT installation is physically accepted on `pioneer`.
Portal-created job `mot-remote-ota-42cfbc50ee15d3873706` completed as
`SUCCEEDED` / `activated_boot_confirmed` with exact SHA-256
`8d7964ee416bd600058da50826cf60869003b5c5344efcca1d316b7ff922b000`.
The ordinary Vehicle State path subsequently reported
`C6-001-REV67-AWS-BATMON-TPMS-OTA-B001`; the OTA error alarm remains `OK`.

On 2026-11-06 the B.025 acceptance adapter `mot-esp32c6-4085d9` exposed an
AWS-IoT policy drift during the REV67 follow-up: MQTT connected successfully but
AWS disconnected the client 82–95 ms later when the firmware subscribed to
`mot/ml-pilot-025/range/profile/v1`. Its older device policy did not contain the
Range Profile Subscribe/Receive resources, whereas the stable `pioneer` policy
did. The same omission, plus a missing Journey backfill ACK resource, existed on
`mot-ml-ec18db`. New default policy versions now provide the complete History,
Journey, Charge and Range receive set for both pilot things. B.025 immediately
returned to retained `status/online=true` and continued heartbeats beyond 456
seconds without a claim or certificate change. The current bootstrap and policy
refresh scripts already generate the complete resource set; the defect was
historical per-device policy drift. Any wider REV67 rollout must refresh legacy
device policies before offering the firmware.

The follow-up migrated all 24 active standard vehicle-adapter policies in the
maintained C6/LilyGO fleet to the complete exact-vehicle receive set; read-back
confirmed History, Journey, Charge and Range resources on every policy. This is
additive and remains compatible with older firmware, which simply does not use
the newer topics. One oldest inactive LilyGO policy version was removed to stay
within AWS IoT's five-version limit; its active version was never changed until
the complete replacement became default. The refresh utility now no-ops on an
already current policy and safely removes only the oldest non-default version
when necessary. The deployed `mot-remote-ota-pilot` job Lambda also reconciles
the exact target Thing policy before creating any OTA job and fails closed if
that step cannot complete. Stack deployment finished `UPDATE_COMPLETE`, so a
future allowlisted upgrade cannot install a topic-dependent firmware before its
device policy is ready.
The start gate stays open for the still-pending `ml-pilot-025` and
`ml-pilot-021` pilot installations.

REV66 is the consolidated B.001 production candidate for the shared BM2/BM6
board-network path. It includes the physically qualified BM6 live/history
decoder, bounded 2,048-sample BM2 latest-window request, newest-first BM2 wire
order normalization, exact persisted-address candidate selection, automatic
retry after failed acquisition, retained-session handling and bounded shared
BLE-stack recovery. It also retains REV65 AWS, TPMS, Display and production OTA
features. The explicit identity is
`C6-001-REV66-AWS-BATMON-TPMS-OTA-B001`; physical BM2 reacquisition on B.001
remains the release gate.

The canonical PlatformIO environment `nanoesp32c6-n16` now resolves directly
to that REV66 downloaded-artifact production profile, so the default output is
generated at `.pio/build/nanoesp32c6-n16/firmware.bin` without copying between
incompatible build directories. The former embedded 1.85C bundle profile is
retained explicitly as `nanoesp32c6-n16-embedded-185c-legacy`; the previous
`nanoesp32c6-n16-remote-ota-b001-prod` name is a compatibility alias of the new
standard environment. The canonical build succeeds at 2,069,008 bytes with
24.6% RAM and 37.8% flash usage.

REV52 bounds the three passive ECU software-version strings in both AWS and
local-MQTT envelopes: publish on first valid detection after adapter start,
immediately after any detected tuple change, and otherwise at most once per
24 hours. A failed envelope does not advance the cadence. This removes repeated
state writes and payload bytes without changing retained portal availability.

The 12-V BatMon History voltage axis now retains one decimal place instead of
rounding its tick labels to whole volts. The published portal files and chart
presentation were accepted on smartphone and desktop on 2026-10-27.

SHARE-001 completed its first grant/revoke lifecycle on 2026-10-17. At the
maintainer's request, the audited `xruser` access to `pioneer` was atomically
changed from `ACTIVE/VIEWER` to `REVOKED/VIEWER`; the vehicle's existing owner
was not modified. Exact subject-scoped read-back shows `xrpioneer2` as the user's
only `ACTIVE` assignment (`OWNER`), while both `pioneer` and the older
`xrpioneer` assignment are `REVOKED`. The portal's existing periodic assignment
resynchronization removes revoked vehicle access without changing device identity
or telemetry ingestion.

The first Waveshare ESP32-S3-Touch-LCD-1.85C V2 prototype now has
`MOT-DISPLAY-1.85-0.4.1-PRE12` as a repository candidate. Its touch and GPIO0 side-key navigation are
active, with the second physical key retained as hardwired reset. A new settings
page persists DE/EN/FR/IT and metric/UK presentation locally. Metric/UK affects
distance, speed and altitude only; canonical BLE values remain metric and power/energy
remain kW/kWh. An additive encrypted `display-config-v1` characteristic lets
the touch display write the preference to REV46, which persists and republishes
it without WiFi or AWS. `LOCAL` remains an explicit display-only override and
`MOT SYNC` is the default. The existing telemetry, status, extended and driving
records remain byte-for-byte unchanged, and both the S3 touch and released C6
1.28-inch display builds pass against the extended header. Physical settings
interaction, adapter write-back and reboot persistence are awaiting maintainer
acceptance on the connected pair. DISPLAY-SPEED-001 additionally inserts a
manual `30/50/60/80/OFF/MUTE` page after the driving view. A continuous
1.5-second excess above the selected limit plus the canonical 2/3 km/h
tolerance produces a blinking orange/red ring around speed and, unless muted,
a short repeated beep over the board's ES8311/I2S speaker. Limit and mute are
display-local and persistent; adapter firmware, BLE records and AWS are
unchanged. PRE6's manual speed warning passed its first physical test. PRE7
aligns the larger display with the current 1.28-inch current-journey,
traction-battery and charging screens, uses the same state-dependent charging
home and fixes the LVGL float-format failure that rendered power as `f kW`.
Blinkers now use guaranteed built-in ASCII glyphs. The PRE7 S3 build, full USB
flash verification, restart and BLE telemetry subscription pass; physical
multi-page and charging-state acceptance remain open.
PRE8 enlarges charging power and SOC, adds a threshold-coloured SOC progress
arc, restores both WiFi profiles on MOT status with AP before a separated AWS
state, and protects presentation changes behind a 1.2-second red/green edit
lock. Parking brake and gear move inward for the round viewport. Build, full
USB verification, restart and BLE telemetry subscription pass; physical layout
and control acceptance remain open.
PRE9 replaces the provisional text chevrons with larger built-in LVGL direction
arrows and lowers them slightly. Its build and full USB image verification pass;
the adapter was not advertising during the immediate post-flash scan, so live
indicator acceptance remains part of the next vehicle test.
The same PRE9 full image was subsequently flashed and verified on two additional
16 MB 1.85C pilot displays with MACs `b8:1f:3f:d1:e4:cc` and
`b8:1f:3f:cf:86:a0`.
PRE10 separates both WiFi profiles, IP/AP and AWS into independently styled
status labels so the active WiFi profile and connected AWS state are green. The
build passes; no display was attached for USB or physical acceptance.
PRE11 adds an optional encrypted `charge-summary-v1` record without changing
any existing BLE packet. REV45 stores the last stably completed charge locally
after the 60-second end-of-charge confirmation and republishes start/end SOC,
charged energy and duration after restarts without depending on AWS. The 1.85C
charging page shows that record as **LETZTE LADUNG** whenever no live charge is
active. REV45, PRE11 and the unchanged 1.28-inch consumer all build; physical
charge completion and persistence acceptance remain open.
PRE12 adds an optional encrypted `journey-altitude-v1` record from REV46. The
1.85C current-journey page shows the adapter's accepted moving GNSS altitude in
a smaller footer and adds cumulative ascent/descent once at least two bounded
30-second samples exist. The adapter uses the established 5 m hysteresis and
5 m/s plausibility guard; unavailable or stale altitude remains hidden. Metric
presentation uses metres and UK presentation feet. Existing BLE records remain
byte-identical; REV46, PRE12 and the unchanged 1.28-inch consumer all build.
PRE13 adds the established MOT vector image as the final 1.85C page after
settings. The corresponding 1.28-inch candidate `MOT-DISPLAY-1.2.0-RC7` adds
the same final page after MOT status and preserves clockwise/counter-clockwise
navigation across the expanded six-page cycle. Both targets build; physical
colour, scaling and navigation acceptance remain open.
DualEye candidate `MOT-DISPLAY-DUALEYE-1.28-0.1-PRE2` fixes the initial touch
prototype: every CST816 interrupt now reads and clears the corresponding left
or right controller, either display advances the right-hand page cycle, and the
official GPIO0 BOOT key provides the same debounced page action. Build, full USB
flash verification and live left-touch, right-touch and GPIO0 event checks pass
on the 16 MB / 8 MB PSRAM sample with MAC `28:84:85:57:2d:18`.
PRE3 makes the timed two-image MOT presentation the regular sixth and final
entry of that page cycle; it is no longer reachable only through the speed-page
`WEITER` control. The 11-second timeout and immediate touch/key dismissal remain
unchanged. The DualEye target builds successfully at 994,091 bytes of application
flash and 30,692 bytes of static RAM; physical cycle acceptance is still open.
PRE4 addresses a reproduced whole-UI stall: the synchronous BLE secure handshake
could block the Arduino loop for roughly 30 seconds and therefore suspend both
touch controllers, GPIO0 and rendering together. Connection, security and GATT
discovery now run in a dedicated FreeRTOS worker while the UI loop remains live.
DualEye, 1.85C S3 and 1.28-inch C6 regression builds pass; PRE4 was fully flashed
and hash-verified on the DualEye sample. Physical input acceptance during a
deliberately slow or failing secure handshake remains open.
PRE5 adds the missing DualEye re-pairing input: only while `MOT STATUS` is
visible, a continuous three-second GPIO0 hold clears the fixed adapter address
and opens the existing ten-minute pairing window. The accepted hold shows an
explicit confirmation and suppresses the normal page action on release. PRE5
builds and was fully flashed and hash-verified on the same sample; physical
gesture acceptance remains open.
PRE6 treats the CST816's repeated held-contact interrupts as one touch lifecycle.
A short contact advances exactly once on release, a three-second hold on `MOT
STATUS` clears pairing, and a hold elsewhere cannot race through the page cycle.
PRE6 builds and was fully flashed and hash-verified on the DualEye sample;
physical short-touch and status-hold acceptance remain open.
The maintainer accepted both short-touch navigation and touch-based status hold.
PRE7 adds the small discoverability hint `3S TOUCH/TASTE: KOPPELN` to `MOT
STATUS`; it builds and was fully flashed and hash-verified on the sample.
Testing a deliberate move from B.037 to B.001/REV46 exposed that the service
gesture removed only the display's fixed peer address, not its BLE-stack bond.
Discovery therefore succeeded but every secure handshake ended with client
`rc=13`; B.001 saw repeated short connections and security-init `rc=2`. PRE8
adds a NimBLE bond-store clear exclusively to the confirmed re-pairing action.
All three display targets build and DualEye PRE8 was fully flashed and
hash-verified. A post-flash service gesture is still required because ordinary
firmware installation deliberately preserves NVS and existing bonds. The
maintainer then invoked the PRE8 service gesture and accepted the complete fresh
bond and encrypted reconnection to B.001/REV46; the B.037-to-B.001 adapter change
now passes physically.
The same complete peer-address plus NimBLE bond reset is carried by the
1.85-inch `MOT-DISPLAY-1.85-0.4.1-PRE14` and 1.28-inch non-touch
`MOT-DISPLAY-1.2.0-RC8` candidates. PRE14 keeps a localized pairing gesture
hint visible on the live status page and shows a 2.5-second reset confirmation;
RC8 retains its already established two-stage rotation gesture and confirmation.
All three display targets build; physical acceptance of PRE14 and RC8 is deferred.
The superseding 1.28-inch `MOT-DISPLAY-1.2.0-RC10` candidate adds persistent
startup orientation. It restores the previous 0/90/180/270-degree setting
immediately, then accepts a new QMI8658-derived cardinal position only while the
module is upright, stable and unambiguous; flat or moving starts retain the last
setting. The Waveshare C6 1.28-B axes were physically calibrated as USB down =
0 degrees, then clockwise USB left/up/right. All four positions, flat-start
persistence and clockwise/counter-clockwise page navigation passed physical
acceptance on 2026-10-27. The clean build uses 956,990 bytes of application
flash and 21,484 bytes of static RAM. WebFlash remains on RC8 pending an explicit
catalog promotion.
The subsequent `MOT-DISPLAY-1.2.0-RC11` retains that accepted behavior and adds
a one-second startup presentation: Microlino photo and MOT vector are shown for
0.5 seconds each before the normal home page. It builds at 1,072,336 bytes flash
and 21,492 bytes static RAM and was flashed successfully to the sample on
2026-10-27. WebFlash remains on RC8.
DualEye `MOT-DISPLAY-DUALEYE-1.28-0.1-PRE10` provides the corresponding manual
orientation path because the DualEye hardware has no onboard IMU. A deliberate
three-second touch or GPIO0 hold on the final MOT image advances and persists
0/90/180/270 degrees. Both canvases counter-rotate; 180 and 270 degrees also
swap the screen roles so the fixed driving/charging home remains left or top.
The speed-control touch coordinates use the selected orientation. Physical
four-position and swapped-eye navigation acceptance passed on 2026-10-27.
PRE11 retains that accepted control and displays the Microlino photo and MOT
vector simultaneously for one second during startup; its build passes at
1,002,411 bytes flash and 30,828 bytes static RAM and was flashed to the sample.
The 1.85-inch `MOT-DISPLAY-1.85-0.4.1-PRE18` adds a persistent manual
0/90/180/270-degree control using a three-second touch or side-key hold on its
final MOT image. LVGL output and custom touch hit coordinates rotate together.
Its startup presents the Microlino photo and MOT vector sequentially for 0.5
seconds each. The build passes at 1,529,234 bytes flash and 101,524 bytes static
RAM. USB flash and the subsequent serial runtime check passed on the 1.85-inch
sample on 2026-10-27. The sequential startup images and manual rotation using
touch and the side key subsequently passed physical acceptance on that sample.
On 2026-10-20 the controlled WebFlash catalog advanced the supported 1.28-inch
C6 factory and marker-gated update targets atomically to RC8, and the N16 target
advanced independently to `C6-001-REV46-AWS`. Private AES256/versioned S3
read-back reproduced all three package hashes. Both replacement-free Change
Sets reached `UPDATE_COMPLETE`; Lambda is active/successful, recent error logs
are empty and anonymous firmware access remains HTTP 401. XIAO remains REV36
and no existing grant was migrated or created. On 2026-10-28 the independently
accepted 1.85-inch PRE18 image was added as a fifth ESP32-S3 factory-install
target through replacement-free Change Set
`display-webflash-185-pre18-20261028`. Its private AES256/versioned artifact is
1,595,168 bytes with SHA-256
`21bd3d0c323ee7de5f129f7156112e009ad0a9154e88e5869855fd7c8af7d326`.
The four previous catalog entries remained unchanged, and `ml3mot` received a
48-hour grant bound to this exact target, version and hash. Hosted portal upload
and physical browser installation remain the final acceptance steps.

OFFLINE-ACT-001 has a 2026-10-11 fail-closed follow-up for unpowered driving.
The Vehicle API now compares the paired journey distance with the fresh
odometer delta from the same charge reference and suppresses distance,
efficiency and projection when they differ by more than 1 km. Charge
finalization retains the peak/end-of-charge SOC rather than a lower SOC first
seen after an offline drive, and records live-measured provenance explicitly.
This addresses `ml-pilot-026`, where 20 km of odometer movement contained only
12 km with matching energy and no journey backfill for the unpowered 8 km. The
code-only Notification update and no-replacement Vehicle API stack update are
deployed and healthy. A guarded correction advanced only that vehicle's
reference SOC from the delayed 91% value to the observed 99% charge peak; its
distance and consumption remain correctly unavailable. Live API read-back now
reports the 20 km odometer basis, 8 km mismatch and null paired result.

DISPLAY-WEBFLASH-001 has its isolated AWS catalog path deployed for a separate
**MOT Display einrichten** flow. The backend catalog and grants support an explicit third
target, including simultaneous target-bound display and adapter access. The
portal and packaging tool enforce a complete reviewed first-install image at
`0x0` for the factory-state Waveshare ESP32-C6-LCD-1.28-B; adapter targets retain
their `0x10000` application-only contract. Change Set
`display-webflash-001-20261010` updated only the existing Lambda and its inline
artifact policy in place. The private AES256/versioned factory image
`MOT-DISPLAY-0.2-PRE1` is active at 910,192 bytes with SHA-256
`c71ffc40eebf3cb836fd704b896bf42a1e59d4321a535104c14a237330f9519d`.
XIAO REV36, N16 REV38 and their existing grants remain unchanged; no display
grant was created automatically. Focused tests, three target-specific
mutation-free Lambda probes, anonymous 401 and clean logs pass. The maintainer
uploaded the portal candidate on 2026-10-10; seven WebFlash-relevant hosted files
are byte-identical to the reviewed source, including target selection, localized
copy, provider calls and cache-busted factory installer. A named pilot grant and
the physical first installation on the second untouched display passed on
2026-10-10: the factory demo was replaced cleanly, the display restarted and
connected to the existing MOT test adapter. A second portal attempt correctly
still presents the pre-release factory-install flow because PRE1 has no deployed
layout-marker detection or application-only successor path yet. That guarded
`0x10000` update path remains open and must not be inferred from a successful
first flash alone.
PRE2 is now a local repository candidate for the transition. Its deterministic
factory package adds a self-checking, target- and partition-bound 128-byte MOT
layout marker at `0x8C00`; 16 focused display/package tests and the C6 build pass.
The display application also shrinks only long BLE connection footers so the
photographed `SUCHE GEKOPPELTES MOT` message fits the circular viewport. The
complete PRE2 factory artifact was installed locally over USB. Flash verification
passed, the marker read-back at `0x8C00` exactly matches its manifest SHA-256
`007908ae4fbba301897798e8aa8a377a6907d429ab133ba144e7c404d8c81623`,
and the restarted display reports connected BLE plus fresh telemetry/status.
The maintainer accepted the corrected footer on the physical display on
2026-10-10. No-replacement Change Set `display-webflash-pre2-20261010` then
activated the private PRE2 factory image at 910,256 bytes with SHA-256
`d098c0846e3b22e793bcd8bd01aa504ca015d0352ec9aaa03d4df4b8e4c93eb2`.
Lambda is active/successful, its mutation-free target probe and clean error logs
pass, while XIAO REV36 and N16 REV38 remain unchanged. The existing PRE1 display
grant was deliberately not migrated and therefore fails closed until PRE2 is
explicitly granted. PRE2 factory WebFlash was subsequently tested and accepted
on both physical Waveshare displays: installation, marker-bearing layout,
restart, corrected footer and BLE connection to MOT pass. The remaining WebFlash
work has advanced to the separately guarded PRE3 application-only update at
`0x10000`. `MOT-DISPLAY-0.2-PRE3` is built as an 844,720-byte application with
SHA-256 `f5676af55e5980b1cb5483ac7fe1c3770fe2445f3bffabff9c7bbf2a8135cdeb`.
The portal and backend expose it as the distinct
`waveshare-esp32-c6-lcd-128-b-update` target. Before the browser can reach its
write call, it reads and verifies the complete layout marker, marker self-hash,
bound target and partition-table hash. The real PRE2 marker and partition table
passed that contract on the connected display; PRE3 was then written only at
`0x10000`, read back byte-identical, and the marker remained unchanged. The
no-replacement AWS catalog activation is complete: Lambda is active/successful,
all four exact releases (XIAO REV36, N16 REV38, display factory PRE2 and display
update PRE3) are present, and recent error logs are empty. No grant was created.
The updated shared-hosting portal files still need to be uploaded and read back.
Release 1 will establish a cross-version compatibility baseline: later MOT
values or screens remain additive and are enabled only when display firmware
declares support; older displays retain their known screens and ignore or reject
unsupported extensions.

Local road-test candidate `MOT-DISPLAY-0.2-PRE4` now exercises that additive
contract with an optional 32-byte extended BLE record. It adds battery, journey
and charging pages while leaving telemetry-v1, status-v1 and capabilities-v1
layouts unchanged. Available adapter values are V2 SOH, pack voltage/current,
cell delta only, active-journey distance/duration/net consumption/regen peak and
active-charge power/energy. Individual cell voltages are intentionally omitted;
charge target SOC and remaining time stay unavailable (`--`) because the adapter
does not yet have authoritative inputs. Display and N16 test images build and
are installed, the fixed BLE bond reconnects with fresh core packets, and the
PRE2 layout marker was verified after the local upload. PRE3 remains the active
AWS WebFlash release; PRE4 is a local road-test candidate only. The PRE4 gesture
follow-up discards accelerometer deltas after loop stalls, requires a bounded
impulse followed by 24 ms of quiet, and reduces the decision window from 650 to
420 ms. The application-only USB update passes; 25 seconds of connected idle
serial observation produced no tap or page event. Physical deliberate-knock and
road-vibration acceptance remain required.

The 2026-10-10 Pioneer road test rejected PRE4.1 gesture control for mounted use:
41 minutes of serial evidence contained 2,555 accepted vibration impulses, 171
false double-knocks and 22 unintended pairing resets. CAN1/CAN2 remained at zero
receive errors and the displayed vehicle values/layout were accepted. The same
capture isolated a separate adapter scheduling defect: rapid AWS connect/publish/
disconnect cycles blocked the cooperative main loop, once for about 35 seconds,
while display packet age reached about 28 seconds and correctly rendered as
unavailable. Candidate `C6-001-REV38-AWS-DISPLAY-BLE-PRE2` now keeps exponential
backoff until a connection has remained stable for 60 seconds, sends the full
retained birth only once per boot, uses display-specific 3-second TLS handshake
and 2-second socket bounds, services BLE between cloud clients, and reports any
AWS/local-MQTT/ABRP loop call taking at least 250 ms. Sixty-five focused tests,
the display-BLE build and the canonical N16 regression build pass. Its exact OTA
application is 1,915,232 bytes with SHA-256
`a40015d28f586fc9b9a54d3bc818337067b6d748190c83f4d3588788ad208003`.
Physical weak/no-Internet acceptance failed on 2026-10-11; this candidate is not
the active controlled WebFlash release. It was installed app-only on the productive
Pioneer `MOT-80A2DA` on 2026-10-11. Because that device was booting OTA slot 1,
writing slot 0 alone correctly left the old image active; resetting only the
8-KiB OTA selection record then booted the verified PRE2 slot without changing
NVS, LittleFS, credentials or configuration. Runtime identity, CAN1/CAN2, GPS,
stored AWS credentials and an already bonded fresh BLE display stream pass. Two
matched Pioneer drives over the mobile hotspot confirmed that backoff increases,
but did not bound the cooperative calls: the first capture contained a 25.19-second
AWS stall and an 8.79-second local-MQTT stall; the return capture contained a
24.998-second AWS stall and a 30.013-second local-MQTT stall. Display samples
became stale even though the BLE link remained connected. CAN1/CAN2 retained zero
receive errors. PRE2 therefore narrows ordinary attempts but fails the weak- or
interrupted-network acceptance criterion; AWS and local MQTT require a genuinely
non-blocking or separately scheduled boundary before promotion.

The 2026-10-12 USB diagnosis of the subsequent display-adapter PRE4 build
separated the BLE and transport effects. Connecting the MOT Display consumed
only about 2.4 KiB additional heap. The persistent local-MQTT TLS session instead
reduced the AWS-connected ABRP gate to about 78 KiB free / 55 KiB largest block;
after local MQTT was disabled, ABRP returned HTTP 200 with zero low-memory skips.
The same run reproduced a separate panic in the new cloud task: the decoded
stack reached Arduino `NetworkManager::hostByName`, lwIP DNS and
`udp_new_ip_type`, which asserted because the worker did not own the TCP/IP core.
AWS and local MQTT were left disabled on the test adapter with their credentials
retained.

Local recovery candidate `C6-001-REV38-AWS-DISPLAY-BLE-PRE5` now resolves all
three service endpoints on the Arduino loop task while retaining hostname-based
TLS SNI and certificate verification. The display cloud worker explicitly stops
AWS and local MQTT before acknowledging an ABRP TLS pause, then releases them
only after the ABRP task and its TLS objects have ended. The 1,923,696-byte
application has SHA-256
`701b4dfa2991373d65bef4e22554021046578d138321898e5fd253bf00c608fd`.
Both display and canonical N16 builds plus 68 focused tests pass. Physical
installation and combined-service soak acceptance remain open; no controlled
release or WebFlash catalog was changed.

The subsequent physical PRE5 soak isolated an additional pause-state defect:
even with ABRP disabled, its elapsed cadence repeatedly requested and released
the cloud-worker pause. AWS-only operation therefore connected, published and
then lost MQTT state `-3` after roughly 100–300 ms; local MQTT and the display
were not causal. Candidate `C6-001-REV38-AWS-DISPLAY-BLE-PRE6` exits the ABRP
adapter before network preparation or pause arbitration when ABRP is disabled
or unconfigured, and cancels an already pending pause once if the service is
disabled mid-send. The 1,923,760-byte application has SHA-256
`bc310e06643881a10503edbae0ce23d6ef64d4651ec8b7eec197bdd72d4c0768`;
68 focused tests and the display build pass. Physical AWS-only followed by
combined-service acceptance remains open.

The installed PRE7 follow-up completes the bounded TLS handoff between AWS,
secure local MQTT and ABRP. Physical USB validation on the Pioneer adapter
returned ABRP HTTP 200, completed the local-MQTT burst, then re-established a
stable AWS connection with zero current failures and recovered heap. Targeted
AWS IoT logging isolated the remaining MQTT state `-3` as an authorization
failure, not a display or heap fault: the device policy lacked Subscribe and
Receive permission for the exact `mot/pioneer/charge/backfill/ack/v1` topic.
Policy version 4 grants only those two exact resources. Post-propagation logs
show successful charge/history/journey acknowledgement subscriptions plus
continued heartbeat, telemetry and ping traffic. The bootstrap script and
focused contract test now preserve all three acknowledgement paths for future
devices. A subsequent account-wide audit added the same exact, vehicle-bound
Charge-ACK Subscribe/Receive pair to the other 25 regular bidirectional MOT
device policies. Read-back verifies all 26 regular policies; publish-only
Node-RED and WiCAN Lite plus the generic historical test policy were deliberately
left unchanged. Temporary logging and its IAM role were removed after validation.
PRE7 is 1,924,848 bytes with
SHA-256 `fc750606b085227691aa60ef7d4c43077efef713cd9c03ff03304db1b49b5d1f`.
Its accepted implementation is now integrated as repository production candidate
`C6-001-REV39-AWS`: the canonical N16 build includes Display BLE and the bounded
AWS/local-MQTT/ABRP TLS handoff. The exact N16 application is 1,924,800 bytes
with SHA-256 `25de26cfff41fd0de3cb8e98a9163d4cc2513cca771aef5420727f3ccbd5c9f0`;
the no-Display-BLE XIAO compatibility build is 1,493,488 bytes with SHA-256
`d41f76b3bc6eecad41d4eb79a675fac68239b4cef81717901d4f804f93bcb5ac`.
Both builds and 112 focused tests pass. REV38 remains the active controlled
WebFlash release and rollback point; no catalog, grant or installed firmware was
changed during repository promotion.

Local display candidate `MOT-DISPLAY-0.2-PRE4.2` implements the state-aware page
order and a 15-second return to the current home page. Driving orders SOC/Fahrt,
Aktuelle Fahrt, Batterie, Laden and Status; charging orders Laden, Batterie,
Aktuelle Fahrt, Status and SOC/Fahrt. A charging-state transition selects the
new home immediately. Triple-knock pairing reset now checks that Status is still
the visible page and the rejected cross-page authorization latch is removed.
Twenty-four focused display/WebFlash tests and the display build pass. The
marker-bearing 916,592-byte factory image has SHA-256
`0106ba4574553c56953f86d9ead1b0e33990edd9ba6f8cf141913024d8cbd69a`; the layout
marker was read back with its expected SHA-256
`007908ae4fbba301897798e8aa8a377a6907d429ab133ba144e7c404d8c81623`, and BLE
reconnected with fresh packets. The return drive confirms the 15-second home
return, but again rejects motion gestures: 53 false double-knocks advanced pages
and 11 false triple-knocks reset pairing after vibration had reached Status.
Status-only authorization limits scope but is insufficient. Gesture page control
must be disabled for mounted operation or replaced by touch/another explicit
input before release.

The pre-release BLE candidate now implements that declaration as an additive
capability-v1 characteristic while leaving telemetry-v1 and status-v1 byte-for-
byte stable. Both C6 endpoints require bonded encrypted transport. A new display
accepts an adapter only during a two-minute first-pair window, stores its BLE
address, and subsequently ignores other nearby MOT devices. The current
cross-page `pairingResetArmed` prototype can clear the assignment after leaving
the status page and is rejected by the road test. The next display sub-sprint
must accept triple-knock only while the adapter/WiFi status page remains visibly
active; all driving, journey, battery and charging pages discard it. Double knock
remains page selection. Both firmware targets compile successfully;
physical paired-device and deliberate desk-gesture acceptance pass; road-vibration
false-positive acceptance remains open.
The gesture candidate now uses the QMI8658 hardware tap engine at 250 Hz with
dedicated peak, quiet and double-tap windows. This replaces both magnitude-only
and general-motion software classifiers; physical enclosure sensitivity and
road-vibration acceptance remain open. The matching display and N16 display-BLE
adapter candidates were installed successfully on the two USB-connected
development devices on 2026-10-10. Serial acceptance then reported `imu=ready`,
`MOT VERBUNDEN` and fresh telemetry/status packets. Initial physical feedback
found that the activity engine
reported no tap events despite successful initialization. The installed follow-
up therefore retains hardware diagnostics and adds a 250 Hz sample-to-sample
acceleration-edge fallback; serial recheck again confirms connected BLE, fresh
packets and ready IMU.
Live serial measurement of the installed fallback captured deliberate enclosure
taps between about 0.08 g and more than 1 g sample-to-sample jerk. Calibration
sets the acceptance edge to about 0.098 g and the minimum inter-knock gap to
120 ms, excluding the observed 0.087 g ringing edge. Two deliberate double-knock
sequences were then recognized exactly and changed pages in both directions.
An earlier deliberate extended sequence also reopened pairing and reconnected
automatically. Pairing reset now keeps a two-second visual confirmation on screen
without delaying BLE reconnection. Its triple-knock trigger remains available as
a service gesture but is no longer advertised on the normal-user status screen.
The temporary once-per-second raw diagnostic output was removed.

The MOT Display BLE prototype now passes live in-vehicle presentation on the
Microlino. Its rendering keeps consumption positive and driving regeneration
negative; charging is shown as a positive magnitude while the protocol retains
its canonical negative energy-into-battery value. This sign correction remains
display-only and does not change either canonical v1 packet.

Repository candidate `C6-001-REV44-AWS` fixes retained adapter-IP freshness
after a WiFi profile change. The adapter now republishes only
`system/ip_address` when the live address changes, with bounded retry, while the
full AWS birth remains once per boot. This reconciles the portal with the live
BLE status without reopening the weak-network blocking path.

Production emergency-instrument pair `MOT-DISPLAY-1.0.0` and
`C6-001-REV40-AWS` adds a separate,
optional 12-byte driving-status characteristic while keeping all established BLE
records byte-for-byte stable. Fresh Display-CAN speed from `0x602[1] / 2` is
prominent on the driving page; power remains visible below it. The adapter also
passes the independent `0x603[2]` indicator state even when Standard-CAN remains
authoritative for charging and power. The DBC mapping uses bit 1 (`0x02`) for
right, bit 2 (`0x04`) for left and bit 3 (`0x08`) for hazards; hazards activate
both arrows. Physical vehicle acceptance on 2026-10-13 confirms the corrected
direction-indicator presentation. This emergency-instrument page is now the
default driving page for the 1.28-inch C6 display. For a future larger touch
display, the same page is reserved as an explicitly selected fallback for a
failed Microlino instrument; speed and indicators stay out of its normal-mode
default. The former N16 Display-BLE build name is now only a compatibility alias
for the canonical N16 environment; it has no feature or version override.
Indicator state remains adapter-local and is absent from AWS and local-MQTT
payload construction. Sixty-eight focused display, service-parity and WebFlash
tests pass. The canonical N16, alias, XIAO and display builds pass; XIAO remains
without Display BLE. The configuration-preserving REV40 N16 artifact is
1,925,648 bytes with SHA-256
`45e71f144abca73623398199637f9aa610ae8942fbf71c544bb125c676919e4c`.
The Display 1.0.0 application artifact is 855,808 bytes with SHA-256
`3e8040bda5dc5116d2fb403a9900773b2c04a71ede44c5eb183045510ea2a80e`;
its factory image is 921,344 bytes with SHA-256
`aabf9d54454cf3ab8136bc7f6ba213d64b927a563ce6b83dc27f33c78cef679e`.
The private AES256/versioned factory and update artifacts were read back with
matching hashes and activated atomically through no-replacement Change Set
`display-webflash-1-0-0-20261013`. The stack reached `UPDATE_COMPLETE`; Lambda is
active/successful, recent error logs are empty, both Display catalog paths report
1.0.0, and N16 remains exactly on controlled WebFlash REV38. Existing grants were
not migrated. The USB-connected test adapter was flashed successfully with the
canonical REV40 image and verified by the loader. After USB re-enumeration, the
connected 1.28-inch display was also flashed successfully with Display 1.0.0 and
verified by the loader. Productive-adapter REV40 OTA acceptance and physical
WebFlasher 1.0.0 acceptance remain separate follow-ups.

DISPLAY-SAFETY-001 is installed on the USB-connected controlled adapter/display
pair. REV41 decodes parking brake, warning byte 90, HBL/AH and yellow drivetrain
warning from Display-CAN `0x603`; Display 1.1.0 renders a parking-brake symbol
and warning text on the main emergency-instrument page. The driving record
deliberately grows from 12 to 14 bytes, so both sides must be updated together.
These states remain local and are not serialized to AWS or local MQTT.
Sixty-nine focused tests and N16, XIAO and display builds pass. The display
layout marker was restored after USB installation and read back with the
expected hash. Both Display WebFlash catalogs are active on 1.1.0 through
replacement-free Change Set `display-webflash-1-1-0-20261013`; the normal N16
WebFlash catalog remains REV38. Physical warning-signal and circular-layout
acceptance remain open.

Local candidate `MOT-DISPLAY-1.2.0-RC6` retains the boot-exclusive standalone
Display-CAN study on the same 1.28-inch firmware. A GPIO2 harness strap is
sampled once: low starts 500-kbit/s listen-only TWAI on GPIO1 and never starts
BLE; open starts the established BLE client and never starts TWAI. GPIO3 remains
an unwired driver-only TX assignment. Physical testing accepts the emergency
instrument screen, SOC, indicators and automatic charging-page selection, but
rejects the local `0x603` value as a useful numeric charging measurement. The
standalone charging page therefore shows only SOC and a green charging bar.
Maintaining a second product path with two CAN inputs and dedicated vehicle
wiring is not justified; the standalone path is frozen as a prototype and
future MOT Display work targets the BLE solution. A later simplified adapter
may omit GPS without changing that decision.

OFFLINE-ACT-001 now treats every unresolved offline-drive marker after the
current charge reference as incomplete in the Vehicle API. Distance,
consumption and range are withheld instead of combining partial journey energy
with a different distance subset; both portal views explain the missing value.
A matching validated REV38 journey backfill clears the marker conservatively.
The code-only Notification deployment and narrow Vehicle API stack update are
healthy. A live authorized read for `ml-pilot-026` returns `distanceComplete:
false` with null distance/consumption for its six-kilometre offline gap, so the
reported 2.88 mi/kWh is no longer served. Portal upload remains manual.

DAY-SUM-001 now labels charging duration in all four languages as the time
reported by the vehicle including regulation/top-up phases. Pioneer live data
confirmed that the 426-minute value on 2026-10-04 consisted of three declared
charging phases with retained charging power, not plain plugged time. The
calculation is unchanged; the code-only Notification deployment is healthy.

OFFLINE-ACT-001 is a repository implementation for reconnect gaps. AWS now
classifies a substantial SOC rise with stable odometer as an inferred offline
charge, marks uncovered odometer movement as an incomplete offline drive and
keeps ambiguous mixed gaps fail-closed. N16 adds a bounded acknowledged charge
journal beside the existing journey journal. The portal uses paired journey
distance for since-charge projections and suppresses misleading measured-energy
headlines below five-percent coverage. The guarded `ml-pilot-026` repair was
applied atomically: its reference is now the inferred offline charge at 98% and
8,829 km, followed by a paired 16 km / 1.553 kWh journey aggregate. The
Notification and Vehicle API stacks reached `UPDATE_COMPLETE`; the API health,
an inert Notification invocation, IoT routes, IAM and error logs were verified.
The dashboard upload and general visual inspection passed. Explicit metric/UK
value acceptance and the targeted physical offline replay remain open.

The approved OFFLINE-ACT-001 N16 firmware candidate is now
`C6-001-REV38-AWS`. Its configuration-preserving application image builds at
1,523,824 bytes and is staged locally with a verified manifest and SHA-256;
The N16 update, revised firmware text and general-function smoke test passed.
WebFlash catalog activation and the targeted offline charge/reconnect replay
remain open.

DRV-CHG-002 has its backward-compatible backend deployed, correcting the period-since-charge
consumption denominator. Distance is now accumulated from exactly the same
finalized journey measurements as duration and energy; the Vehicle API no longer
combines that energy with an unrelated current odometer delta. Legacy aggregates
without paired distance fail closed, and a guarded dry-run migration accepts
only retained journey sequences whose count, last ID, duration and net energy
reproduce the stored aggregate. Five verified aggregates were migrated; all
incomplete rows were left unchanged. The confirmed `ml-pilot-026` result is now
18 km and 1.212 kWh, or 6.73 kWh/100 km (about 9.23 mi/kWh), instead of mixing
33 km with that energy. Focused tests and the live API check pass; hosted metric
and UK presentation acceptance remains open.

SHARE-001 is a repository candidate for controlled read-only vehicle sharing.
The authorized REST and WebSocket paths now admit only explicit active `OWNER`
or `VIEWER` roles and fail closed for unknown roles. A guarded administrator
workflow grants or revokes `VIEWER` without changing the single owner and writes
the assignment mutation plus audit event atomically. Focused tests pass.
The first atomic live grant assigns `pioneer` to the existing confirmed `xruser`
account as `ACTIVE/VIEWER`; a repeat plan reports `already-active`, confirming the
stored assignment while preserving the existing owner. Deployment of the stricter
explicit-role Lambda checks and hosted two-vehicle browser acceptance remain open.

NAV-STATE-001 and DASH-LAYOUT-001 are repository candidates for the four
authenticated operational screens: main Dashboard, Fahrt, MOT Lite and MOT Lite
Fahrt. Vehicle selection is now one Cognito-subject-scoped browser preference,
is propagated in navigation links and is always revalidated against the current
authorized vehicle list. The main entry may resume the last of those four screens
once per new browser session; Settings and Administration are excluded.
SortableJS 1.15.7 is vendored with its MIT license and is instantiated only in
an explicit edit mode. Existing semantic containers stay intact, desktop/mobile
orders are stored separately, and resizing or backend persistence is excluded.
Focused contracts and JavaScript syntax pass; hosted multi-vehicle, responsive
drag, touch-scroll and next-session acceptance remain open.

JNY-REGEN-PEAK-001 has its hybrid backend deployed. Existing firmware now builds
an AWS-observed peak from accepted negative BMS vehicle-power samples during a
confirmed active journey, excluding stopped, stale, charging and over-20-kW
samples. The optional N16 C6 journey counter
captures the greatest valid negative vehicle-power sample only while the vehicle
is moving and outside a fresh charge boundary. The additive
`journey/regen_peak_w` value uses the existing state-envelope cadence, survives
the bounded offline journey journal and becomes an optional journey-event
attribute. The isolated backend Journey session retains both the last completed
journey peak and the vehicle maximum without a new table or high-frequency
history. Fahrt shows both values with four-language labels and a legacy-safe
fallback. The Notification, State Ingest and Vehicle API Lambdas were updated
from exact live-code baselines and are `Active`/`Successful`; immutable rollback
version 1 exists for each, mutation-free smoke calls pass and recent error logs
are clean. No CloudFormation resource, IAM, table or IoT rule changed. Focused
backend/firmware contracts, JavaScript/Python syntax and the N16 build pass. The
maintainer uploaded the three Fahrt assets on 2026-10-01; public read-back is
byte-identical to the first reviewed package. The second portal increment labels
AWS samples versus local firmware measurements and is also hosted and verified
byte-for-byte, including its cache-busted script and four-language wording.
Firmware rollout is no longer required for future peaks; it remains the preferred
higher-resolution and offline-complete source. Physical data acceptance remains
open.

REV38 is active for the N16 controlled WebFlash path. Its application-only image
is 1,523,824 bytes with SHA-256
`c40a77ba5fc34c2425326dc500f6c3202104fd9bd90b0cfa117929afecb9eacf`;
private versioned/AES256 S3 read-back matched. Replacement-free Change Set
`webflash-rev38-20261004` reached `UPDATE_COMPLETE`, while XIAO remains REV36.
Existing REV37 grants were deliberately not migrated and fail closed for REV38;
anonymous access remains 401 and recent Lambda logs are clean. General physical
REV38 installation passed; targeted offline-charge replay remains open.

UNIT-UK-001 is complete with an independent per-user/per-vehicle
unit preference. Missing or invalid values remain metric. UK presentation uses
miles, mph and the reciprocal `mi/kWh` efficiency value across the dashboard,
Fahrt, speed History and journey/daily emails, while firmware, CAN decoding,
AWS telemetry and fleet statistics remain canonical metric values. Focused
portal and Notification regression tests pass. The two affected Lambdas were
deployed code-only on 2026-09-29 with encrypted, versioned rollback ZIPs;
health, mutation-free direct invocation and clean recent error logs pass. No
CloudFormation resource, IAM policy, table, firmware or stored preference was
changed. MOTbeta persistence and Settings/dashboard/Fahrt presentation are
accepted, including refresh of an already open Fahrt tab; the shared portal
candidate is approved for production. The deployed notification templates and
focused UK email contracts pass. `ml-pilot-026` is the first explicitly enabled
UK pilot preference, with no other preference field changed.

AWS-MQTT-001 is a repository-qualified first vertical slice for an authorized
AWS-to-private-MQTT pull bridge. A daemon on the ioBroker node renews a dedicated
Cognito bridge-user token, intersects server-authorized vehicles with a local
allowlist, fetches canonical Vehicle API snapshots and publishes retained
`telemetry/state/v1` envelopes to a verified-TLS private broker. The existing
local expander preserves scalar object paths and now clears all derived retained
values on an explicit authorization tombstone. Location remains default-off.
No AWS, Cognito or broker resource was changed; secure token enrollment, physical
ACL/reconnect/revocation, compatibility and 24-hour cost tests remain open.

The local MQTT envelope expander is physically accepted on the private ioBroker
pilot with Pioneer REV36. Its enabled systemd service expands every new
`telemetry/state/v1` message into 31 retained scalar objects and suppresses only
an identical connection-time duplicate, not unchanged values in a newer
envelope. Continuous delivery required ioBroker MQTT server option **Send states
(ack=true) too**; without it, the ioBroker object changed but the already
connected subscriber received no update. Obsolete `be07` and `ml-pilot-027`
envelope states were removed from ioBroker after its server converted empty
retained tombstones to persistent `NaN`. Normal TLS, allowlist, restart,
reconnect and live expansion pass. Automatic retained cleanup on the embedded
ioBroker server remains unqualified and requires a standards-compliant broker
where revocation cleanup is mandatory.

FLEET-STAT-001 is a repository candidate extending the existing anonymous
monthly fleet-efficiency record beyond sums. Fixed journey histograms preserve
bounded distance and consumption quartiles; explicit counters retain energy
method and altitude coverage. Short-lived encrypted vehicle-day rows use only a
hash of vehicle plus Zurich date and expire after 93 days. Month close stores
only anonymous active-day histograms and bounded quartile bin-edge estimates. No durable
vehicle, journey, route or raw telemetry identifier is added. Deployment,
historical backfill policy and first monthly-close acceptance remain open.

REV32 is a repository candidate for a bounded post-MQTT-001 diagnostic increment
that adds the decoder-valid BMS SOC and cell-voltage topics to C6 secure local
MQTT, matching the existing AWS topic
contract. The new private Grafana SOC/cell-voltage dashboard compares canonical
Display-CAN SOC, Pioneer V1 internal/display-correlated candidates and V2
Standard-CAN SOC against the existing pack voltage; provisional cell-voltage
extrema and their millivolt delta remain separately scaled. Seventeen focused BMS/local-MQTT
tests pass. C6 N16 builds at 27.2% flash and 18.1% RAM; XIAO compatibility builds
at 82.8% flash and 17.9% RAM, remaining below its 85% gate. Physical publication
from the preceding build was accepted by the maintainer on 2026-09-21.
Installation and confirmation of the correctly identified REV32 artifact remain
open. Useful correlation
data still requires ioBroker SQL history enabled before the observation drive or
charge; the later interpretation of those samples is separate from firmware
acceptance.

REV31 is a repository candidate adding local altitude-filter observability. C6
Runtime Diagnostics and periodic serial output now separate raw GNSS altitude
from accepted altitude, report the decision/rejection reason and retain the last
accepted value. The existing movement, satellite, HDOP, distance and plausibility
gates remain unchanged; rejected values are never sent to MQTT/AWS. Local OTA
acceptance passed. The exact encrypted N16 artifact is active in the controlled
WebFlash catalog through replacement-free Change Set
`webflash-rev31-20260918`; stack/Lambda health, artifact read-back, four audited
active-grant migrations, unchanged revoked grant and anonymous HTTP 401 all pass.
Physical WebFlash installation remains open.

REV30 explicitly rejects Display-CAN `0x604 data[4] bit 4` as a plugged-state
source. A live unplugged Pioneer reported the bit as set during the B.031 dual-CAN
acceptance test. The shared production decoder discards the frame instead of
updating `charging.plugged`; Standard-CAN V1/V2 remain the only authoritative
plug-state sources. The C6 raw drive capture labels the bit as a discarded,
invalid candidate so diagnostics cannot be mistaken for telemetry semantics.
C6 N16, XIAO and LilyGO A7670 AWS builds pass. The legacy 4 MB WROOM AWS target
remains 5,900 bytes above its existing OTA slot; this change removes decoder code
and does not cause that pre-existing capacity failure.

## Purpose

This document records the current repository state. A capability is only called
validated when the repository contains corresponding evidence. Historical sprint
notes remain useful audit material, but are not by themselves proof of the current
revision.

## Current product direction

The managed-device product boundary is now explicit: future remote OTA, remote
configuration and managed-backup platform work targets MOT on nanoESP32-C6-N16,
MOT Pro on LilyGO T-SIM7670G-S3 N16R2 and MOT Lite on the original 4 MB WiCAN.
ESP32-WROOM, Seeed XIAO ESP32-C6 and the older 4 MB LilyGO remain legacy or
compatibility targets outside that new platform scope. Four megabytes is not an
exclusion by itself: MOT Lite retains two 1,740 KiB OTA slots and a dedicated
release-size gate. The accepted target identities, rollout order and remote-
management acceptance criteria are owned by
[Remote Device Management and Product Firmware Targets](../architecture/remote-device-management.md).
Remote OTA and remote configuration remain unimplemented.

DASH-LITE-001 is accepted as a compact authenticated MOT Lite
portal page. It is linked from the existing dashboard and renders only the
WiCAN REV11 decoder/cloud contract: V1/V2 decoder-specific SOC, pack voltage,
current and power, vehicle power/flow, provisional cell extrema,
plugged/charging state, adapter reachability and retained adapter information.
It shares the existing four-language catalog and vehicle authorization without
adding backend APIs or exposing unsupported speed, GPS, range, journey or raw
diagnostic values. Focused contracts and JavaScript syntax pass; the desktop
detail layout is accepted. A separate MOT Lite Fahrt view now keeps live power,
SOC, charging, pack voltage/current and connection state in the first smartphone
viewport and reuses the resilient Screen Wake Lock control. It intentionally
excludes the planned 12-V board-network voltage. The maintainer accepted the
separate hosted smartphone Fahrt view on 2026-09-24, including its visible
navigation entry.

MOT-LITE-12V-001 is a repository candidate. REV12 samples the original WiCAN
GPIO4 vehicle-battery ADC independently of V1/V2, publishes retained
`system/supply_voltage` and qualified `system/supply_undervoltage`, and exposes
raw ADC/state diagnostics locally. The Settings adapter-information card remains
backward-compatible, the daily report conditionally adds a fresh plausible
voltage and immediate email/SMS uses the existing IoT-triggered Notification
path without polling. SMS retains every SMS-001 gate. The upstream 116:16/+0.2 V
formula and provisional 11.8/12.2 V 60-second thresholds compile in REV12, but
external-meter calibration and physical alerts remain open. Reviewed Change Set
`mot-lite-12v-001-20260925` updated both Lambdas and the Notification IoT Rule in
place; stack `mot-dev-notifications` reached `UPDATE_COMPLETE`, no resource was
deleted or replaced, both functions are active and JWT denial remains intact.
The dashboard is hosted. Temperature remains unavailable. The separate WiCAN
Light-sleep/CAN-wake work is recorded in the engineering backlog and is not
enabled in REV12.

MOT-LITE-WICAN-001 now provides a separate ESP32-C3/4-MB firmware line under
`firmware/wican-lite` for the original MeatPi WiCAN. It receives one Standard-CAN
bus in TWAI listen-only mode, selects Pioneer V1 or V2 explicitly, supports the
authenticated local setup/OTA surface, and serializes optional AWS and ABRP TLS
use. Physical V1 evidence confirms display-correlated SOC, power, plugged and
charging. REV10 added the six retained adapter-information topics expected by the
portal settings page. REV11 expands periodic publication to the other values
already produced by the selected Standard-CAN decoder. REV11 build qualification
passes at 72.9% application flash and 13.0% static RAM; OTA installation and
portal read-back remain open.

USB-DIAG-001 is complete, including its Web Serial reset correction. It adds a separate expiring `usb-diagnostics` grant,
administrator
grant/revoke and inventory controls, and a read-only Web Serial view over the
existing `profiles`, WiFi, AWS and offline-cache status commands. Browser output
is restricted to an explicit safe-prefix allowlist; no diagnostic content is
sent to AWS, whose audit records contain only grant and operation outcomes.
Reviewed Change Set `usb-diag-001-20260917` added exactly five JWT routes and
updated the existing Lambda/integration without deletion or replacement. Stack,
Lambda, anonymous `401` and ungranted-subject checks pass. Initial hosted physical
USB acceptance passed with two users. A subsequent macOS Chrome/Edge retest found
that the portal's post-open DTR/RTS request can reset CH343-backed C6 adapters,
while PlatformIO and a Web Serial terminal that leaves those signals untouched
remain stable. The portal now follows that no-signal-change behavior. Physical
retesting passed with a stable adapter and the requested filtered support data.
The first WebFlash recovery test showed that the bundled esptool-js `hard_reset`
did not produce a reset edge: the LED remained green while the adapter stayed
off-network. The portal now holds the boot strap in its normal state and
explicitly pulses RTS/EN before closing USB, with power-off/on after 60 seconds
as the communicated fallback. Two subsequent physical runs returned the adapter
to normal operation. Exact encrypted REV28 was activated through replacement-free
Change Set `webflash-rev28-20260917`; stack and Lambda are healthy, anonymous
access remains HTTP 401. The successor REV29 replaces the ambiguous yellow/green
offline indication with a magenta WiFi-outage pulse and adds a separate white
incomplete-onboarding pulse. Its exact encrypted N16 artifact is active through
replacement-free Change Set `webflash-rev29-20260917`; stack and Lambda are
healthy, and the four previously valid N16 users now have audited 48-hour REV29
grants. The older independently revoked grant remains revoked. Physical REV29
testing accepted both the white incomplete-onboarding and magenta configured-
WiFi-offline indications.
One later production run confirmed that the former WebFlash preflight entered the
ROM loader before the separate write confirmation, explaining how abandoning the
screen could leave a device offline. The revised first stage now only selects and
checks the browser USB identity without opening the port; download/hash validation
also remains online. Bootloader entry, full chip/flash preflight, write and reset
start only after the explicit firmware-update confirmation. Focused contracts
and JavaScript syntax pass. Hosted physical acceptance confirmed that diagnosis
remains stable, USB selection leaves the adapter reachable until explicit flash
start, and a completed write automatically restarts normal network operation.

DRV-WAKE-001 is repository-complete. The authenticated journey screen requests
the standard Screen Wake Lock when it becomes visible, exposes a compact
localized toggle/retry state, reacquires after a visible-tab return and releases
on page exit. Unsupported or policy-rejected browsers retain the complete
journey UI. The behavior is isolated from the main dashboard and introduces no
backend, firmware or native-app dependency. JavaScript syntax and 18 focused
portal tests pass. Hosted iPhone Safari acceptance passed, including automatic
release on a tab change; Android acceptance remains open. The selected vehicle
ID now prefixes the adjacent vehicle-lock status so it cannot be confused with
the screen-lock control.

ACCESS-001 and REV27 are complete and field-accepted for electronically reported
vehicle-access state. Display-CAN `0x601` now supplies a validity-gated central-lock report and
door-open bit to local telemetry, MQTT and AWS. The main dashboard places it in
a compact access row below the primary metrics; the journey view uses a small
header chip. Unlocked standstill is amber, while plugged/charging deliberately
shows an unconfirmed state because field testing demonstrated a stale lock byte
during and after charging. Mechanical key operation is not presented as a
confirmed lock transition. C6 N16 and both maintained LilyGO AWS builds pass;
physical firmware, AWS state, dashboard presentation and live language switching
are accepted. Replacement-free Change Set `webflash-rev27-20260916` activated
the exact encrypted REV27 N16 artifact; the stack and Lambda are healthy,
anonymous access remains `401`, and all three existing N16 grants now reference
REV27 with unchanged expirations and successful audit records.

The dashboard now separates adapter reachability from fresh vehicle telemetry in
the Microlino/OBD2 indicator. A fresh `system/heartbeat` or `status/online`
message without current CAN-backed display data is amber and labelled as an
attached adapter; fresh SOC, speed or odometer data is green and labelled as
sending data; a stale adapter heartbeat is red/offline. The same semantics apply
to desktop and smartphone mirrors in German, English, French and Italian. Asset
cache-busting, JavaScript syntax and 40 focused dashboard contracts pass; hosted
upload and visual acceptance remain open.

GPS-ALT-001 is complete and field-accepted at the firmware transport boundary;
JNY-ALT-001 is backend-deployed and portal/journey accepted.
C6 N16/XIAO and the maintained LilyGO AWS targets publish raw
`location/altitude_m`. REV21's first indoor-drift gate proved insufficient when
a receiver retained a five-satellite multipath fix. REV22's additional GNSS
thresholds then suppressed all height on a road test despite CAN speeds up to
38 km/h and a later 12-satellite fix. REV24 restored moving height, but a garage
entry still stored 107.1 m 25 seconds before the first zero-speed sample. The
REV25 repository candidate requires six satellites plus fresh Display-CAN motion,
at least 10 m horizontal movement between accepted points and a bounded
distance-relative height change. REV25's first test then exposed an unconditional
cold-start anchor; REV26 keeps the first moving point provisional until a second
point at least 10 m away passes the same check. Invalid, implausible or stationary
height is omitted rather than accompanied by a validity topic; retained portal values are labelled as last rather than current after the
freshness limit. The backend derives nullable net, ascent and descent with
30-second sampling, 5 m hysteresis and an implausible-jump guard. Journey and
daily emails render the values in all four languages only when evidence exists,
and the journey page adds them as a compact secondary line below distance. All
129 Notification and 36 Vehicle API tests pass; C6 and LilyGO build gates pass.
WROOM remains excluded because its current 4 MB AWS image is already 4,516 bytes
over the existing OTA slot before this optional publisher. Physical C6 testing
confirmed plausible altitude delivery through both AWS and secure local MQTT on
2026-09-15. REV26 subsequently passed the complete short-drive and stationary-
garage acceptance on 2026-09-16 without replacing the valid moving height with
indoor drift. CloudFormation Change
Set `jny-alt-001-rule-20260915` changed only the existing NotificationRule without
replacement; both affected Lambdas are `Active`/`Successful`. A bounded
optimistic-lock retry correction found during rollout passed a clean live-log
window, send-free invalid-topic probe and retained `401` API authorization.
The hosted journey presentation, including the prominent high-contrast current
or retained-last altitude label, was accepted on 2026-09-18. JNY-ALT-001 is
complete.

REV21 is also active in the controlled WebFlash catalog for both N16 and XIAO.
The reviewed `webflash-rev21-20260915` Change Set modified three existing
resources without replacement; the stack is `UPDATE_COMPLETE`, the Lambda is
`Active`/`Successful`, and both private versioned artifacts are AES256 encrypted.
WebFlash access remains an explicit, exact-release user grant.

CHG-MAIL-001 is repository-complete. Charging-summary emails are suppressed for
minimal high-SOC top-ups that start at 98 percent or higher, or start above 96
percent and add less than 2 SOC points. The underlying event remains recorded
for daily summaries and dashboard charge accounting and carries an explicit
`MINIMAL_TOP_UP` audit reason. Missing or contradictory SOC does not suppress a
message. All 127 Notification tests pass. The isolated Notification-Lambda
deployment is `Active`/`Successful` and its send-free rejection probe passed;
natural plugged-in field acceptance remains open.

VEH-TRIP-001 is repository-complete. The existing Vehicle-card `Trip`,
`Verbrauch` and `Fahrzeit` fields now share one period since the latest qualified
charging completion. A versioned aggregate on the isolated Journey item retains
odometer-valid finalized drives exactly once, including usable short drives that
do not qualify for notification email. The protected current-journey API adds an
active drive provisionally and calculates net kWh/100 km from the real odometer
delta. A newer charge-reference identity hides earlier totals immediately. No
firmware, table, route, IAM or preference change is introduced. The authorized
code-only update changed only the existing Vehicle API and Notification Lambdas;
both are `Active`/`Successful`, anonymous API access remains `401` and the
send-free Notification probe passed. Hosted multi-journey aggregation and the
5 km qualification boundary passed field acceptance. Kilometre values are now
rounded to whole kilometres only at dashboard and notification presentation;
stored evidence, thresholds and calculations retain available precision. The
final Notification-Lambda presentation update is deployed `Active`/`Successful`
and passed the send-free rejection smoke test.
The first productive drive then identified a legacy charge-reference timestamp
finalized 75 seconds after movement began. A bounded two-minute compatibility
window is deployed and regression-tested; the exact already-recorded 5.1 km
journey totals were conditionally restored to the missing `pioneer` aggregate.

CHG-BAL-001 is repository-complete and backend-deployed. It separates the dashboard's
cumulative charge balance from the unchanged per-session email process. The new
additive `chargingDisplay` state spans repeated charging, unplug/replug, top-ups
and measured standby discharge until real odometer movement or a bounded
sustained-speed fallback. It records gross, discharged and net kWh, first/peak/
drive-start SOC, data coverage and session count. The protected existing journey
API prefers this current/final balance and falls back to legacy charging-summary
snapshots without migration. Main and journey views use the same localized data.
No diagnostic path, firmware topic, table, route, IAM or preference changes. The
code-only Vehicle API and Notification Lambda updates are `Active`/`Successful`,
and a send-free invalid-topic probe passed. Existing records remain untouched and
create `chargingDisplay` only on later relevant telemetry. Portal upload and
natural field acceptance remain open.

CHG-DASH-001 is backend-deployed and uploaded to the MOT beta portal. The previously unused energy field in the
main charging box now shows the last qualified completed charge, while the
adjusted DRV-CHG-001 `Seit letzter Ladung` card presents the same evidence. The
existing notification session retains measured energy, completion time, coverage
and the optional SOC estimate; the already protected current-journey response
exposes a minimized nullable `lastCharge` object. Coverage below 95 percent is
labelled `mind.` in both views. No diagnostic data, new table, route, firmware
topic or authorization boundary is introduced. All 110 notification, 30
Foundation and 47 focused dashboard tests pass; JavaScript/Python syntax and both
AWS template validations pass. The authorized code-only rollout updated the
existing Vehicle API and Notification Lambdas without infrastructure or stored
data changes; both report `Active`/`Successful`. A pre-rollout six-minute
`pioneer` charge proved the qualification and email path but, as expected, could
not create the then-undeployed snapshot. Natural post-rollout charge acceptance
in both beta views remains open.

DRV-CHG-001 has a repository-complete extension for the authenticated journey
view. It shows journey distance and the latest real odometer without synthesizing
missing values. A qualified unplug or ten-minute charging-stop completion stores
end SOC, a plausible recent odometer and completion time in the existing charging
session item. The protected current-journey response exposes only that minimized
reference. `Seit letzter Ladung` shows observed distance/SOC immediately and
withholds its zero/reserve projection until at least 5 km and 5 SOC points have
been consumed. It uses the configured reserve and remains distinct from the
long-term personal forecast. The same card now displays the backend-derived
average net consumption between distance and the projections, with a fail-closed
unavailable state. Repository tests and syntax checks pass. Isolated
code updates of the existing Vehicle API and Notification Lambdas are deployed;
both report `Active`/`Successful`, anonymous API access remains `401` and the
send-free Notification smoke test passed. Hosted production acceptance passed
on 2026-09-22 after a qualified charge and 74 km of driving; the observed
reference value was 7.45 kWh/100 km. DRV-CHG-001 is complete.

CHG-COV-001 has started from a read-only review of 48 charging-summary events
across five vehicles. Of 36 capacity-comparable sessions, 28 were within
85–120 percent of the SOC-based expectation, five were materially low and none
was materially high. The outliers are session-specific and align with the
existing 30-second power-integration gap guard: SOC can resume at its current
value after connectivity returns while energy inside the missing interval is not
invented. The repository now tracks covered power time, largest gap and sample
count, reads the existing declared vehicle-capacity profile and adds both measured
minimum energy and a separate SOC-based estimate to all four localized charging
emails. New event attributes are additive; debug History and offline Backfill
remain isolated. All 106 notification tests and CloudFormation validation pass.
Two broad Change Sets were deleted unexecuted because existing drift exposed
unrelated Scheduler/EventBridge/IoT changes. The exact tested ZIP was instead
deployed through the established isolated Notification-Lambda path, with a
separate least-privilege profile-table read policy. Lambda read-back is
`Active`/`Successful`, the send-free smoke test passed and checked error logs are
empty. Natural continuous/interrupted-session email acceptance remains open.

NTF-I18N-001 is complete with an additive per-user/vehicle notification-language
preference for German, English, French and Italian. German is the server-side
default for every missing or legacy value, so existing users retain their current
delivery without migration or renewed SNS confirmation. All five MOT-generated
email types and both existing SMS event types now use centralized localized
templates. SMS stays ASCII-only, within one segment and restricted to approved
`+41`/`+49` destinations; the AWS-managed subscription confirmation remains
unchanged. Repository backend and portal tests pass. The reviewed broad Change
Set was deleted rather than executing dynamic collateral updates; the exact
tested package was deployed only to the two existing Lambdas. Both are
`Active`/`Successful`, send-free and authorization smoke tests pass, and the
stack remains `UPDATE_COMPLETE`. Hosted preference persistence and productive
account updates passed technical acceptance. Native-language copy review remains
a non-blocking editorial follow-up.

DRV-001 is complete with a fully journey-related, smartphone-first live view.
The repository route uses the canonical active journey ID/start maintained by
the existing backend session state and returns only native Speed/Power History
for that bounded journey. The separate read-only page emphasizes current power,
an enlarged mode-specific bar and range to both zero and the configured SOC
reserve; reloads and device changes retain the server-side journey boundary.
Reviewed Change Set `drv-001-current-journey-20260910` added the JWT route and
updated the existing Vehicle API Lambda/integration/IAM in place without
replacement or deletion; `mot-aws-3-1` reached `UPDATE_COMPLETE`. Route and
Lambda read-back plus anonymous `401` passed. The hosted no-data layout is
accepted. The first road test accepted the journey start, Speed, range values
and general smartphone presentation. A repository follow-up preserves browser
Power points across the minutely current-journey refresh, makes direction
explicit (`−` consumption; green `+` recuperation/charging) and adopts the
persisted dashboard language. Productive retesting passed. A subsequent accepted
repository/backend slice also retains the last
completed journey and its Speed/Power diagram until a different journey ID
starts. Reviewed Change Set `drv-001-last-journey-20260910` changed only the
existing Vehicle API Lambda and integration in place; `mot-aws-3-1` returned to
`UPDATE_COMPLETE`, health passed and anonymous access remains `401`. Portal
upload and the final active/completed/new-journey transition test passed.
The next accepted DRV-001 repository slice returns the last completed journey
when no active journey exists, labels its end time and retains the chart until a
new journey ID starts. It reuses the already persisted completion diagnostics
and existing Speed/Power History rather than adding another table. Consumption
is again unsigned while recuperation/charging retain green `+`. Persisted
one-minute Power samples use colored bars, and the retained last journey has a
muted grey card without removing chart colors. All 44 focused tests pass and the
Foundation API update is deployed.

DRV-THEME-001 is complete. The smartphone journey header now provides a compact
sun/moon control for a page-local, browser-persisted light theme. Cards, controls,
status colours and the Canvas journey chart switch together; the main dashboard
theme, account preferences and backend remain unchanged. German, English, French
and Italian labels plus 40 focused portal tests pass, and maintainer smartphone
acceptance completed on 2026-09-25.

FLEET-EFF-001 now preserves anonymized monthly fleet-efficiency evidence beyond
the notification event table's maximum 31-day TTL. Reviewed Change Set
`fleet-eff-001-a-narrow-20260910` added encrypted/PITR monthly and vehicle-profile
tables, a 93-day TTL hash-marker table, a dedicated least-privilege Lambda and a
`NEW_IMAGE` stream without replacing a table or function; the stack reached
`UPDATE_COMPLETE`. Seven maintainer-declared capacity profiles and 190 unique
logical journeys were backfilled into August and September totals. A full repeat
recorded zero new journeys and 190 duplicates, the deployed Lambda duplicate
smoke test passed and CloudWatch shows no error. Three subsequent natural
journeys were present in September and already deduplicated by the live stream,
closing that acceptance gate. The durable aggregate contains no user, vehicle,
adapter, journey or location identifier. Multi-sample capacity plausibility
and onboarding integration remain planned; production activation is blocked
until versioned disclosure, consent/policy and withdrawal behaviour are accepted.
FLEET-EFF-001.G additionally deploys the optional previous-month personal versus
community comparison. A Zurich monthly finalizer stores both community and
private vehicle averages; the JWT route performs a leave-one-out comparison and
returns absolute kWh/100 km values plus a 5 percent `+ / = / -` flag without SOC
or battery data. The private pseudonymous table has 400-day TTL, encryption and
PITR. Six productive August comparisons passed (two `+`, one `=`, three `-`),
anonymous HTTP returns 401 and error logs are empty. Repository portal and four-
language wording pass focused tests. Hosted desktop and smartphone acceptance
passed on 2026-09-10 after verifying that the parallel DRV-001 additions remain
present; FLEET-EFF-001.G is complete. Versioned
privacy/usage wording is a gate for production go-live after the MOT pilot, not
for this controlled pilot deployment.

ADM-GRANT-001 is complete. A new
JWT-protected and `mot-beta-admins`-restricted endpoint lists only active,
unexpired password-recovery grants and WebFlash grants that still exactly match
the current release. The responsive Administration page refreshes the two lists
on entry and after changes. All 27 onboarding tests, 32 focused portal/i18n tests,
JavaScript/Python syntax checks and CloudFormation validation pass. Reviewed
Change Set `adm-grant-001-20260909` added the JWT route and updated Lambda/IAM
without replacement; `mot-dev-onboarding` is `UPDATE_COMPLETE`. Anonymous access
returns `401`, non-admin validation returns `403`, and the live admin inventory
returns `200`. The maintainer accepted the portal and AWS backend on 2026-09-09.
Subsequent diverse WebFlash and password-recovery grant/revoke tests also passed,
providing final productive acceptance.

MQTT-001 is complete for the accepted C6/ioBroker private-pilot scope. It is
default-off and uses verified TLS with a user-supplied trust anchor,
dedicated username/password or checked mTLS credentials, a publish-only canonical
vehicle namespace and retained online/freshness state. Credentials remain separate
from AWS IoT and absent from backup/diagnostics. Location requires an independent
authenticated local owner opt-in; revocation durably schedules retained broker
topic cleanup. The complete focused C6 suite passes 60 tests.
`nanoesp32c6-n16` builds at 1,404,108 application bytes (26.8%) with 59,096 bytes
static RAM; compatibility-only `xiao-esp32c6` builds at 1,389,896 bytes (81.6%,
below its 85% gate) with 58,356 bytes static RAM. On 2026-09-15 the maintainer
confirmed the first real connection to an ioBroker MQTT instance using verified
TLS with a locally issued trust anchor plus dedicated username/password; vehicle
telemetry arrived in ioBroker. This closes basic broker connectivity and consumer
receipt. The maintainer subsequently completed the planned adapter restart,
broker stop/start, online/retained/freshness inspection and wrong-credential/trust
negative checks; automatic reconnect also succeeded. On 2026-09-16 the
maintainer accepted the private Grafana layouts backed directly by ioBroker
MySQL history, including signed energy flow, altitude and an interactive route.
Exact namespace denial, mTLS, location-consent cleanup, certificate rotation,
configuration-preserving OTA, extended outage isolation, Home Assistant mapping
and the 12-hour N16 soak are explicitly deferred rather than claimed complete.
LilyGO plus mobile-network work remains parked pending the hardware decision.
Provisioning a second vehicle on 2026-09-24 initially appeared to reject an
otherwise valid CA plus username/password set. A full browser reload after the
credential delete/save transition exposed the current form state; resubmission
then connected successfully. No certificate-generation, broker or credential-
storage defect was reproduced. The local configuration UX should nevertheless
make stale browser state and the required reload explicit after credential
mutation.
Both pilot adapters now operate secure local MQTT successfully. A German/EU
roaming hotspot assigned 1 GB for a nominal month was nevertheless exhausted in
about five to six days. Another hotspot client has not yet been excluded, so no
single cause is claimed. The firmware is a material candidate: at the default
five-second interval both AWS and local MQTT independently republish many scalar
topics even when their values have not changed. The newly exposed per-transport
publish and MQTT-byte counters enable a controlled same-window comparison with
the hotspot/provider counter. Until measured, disabling local MQTT on the roaming
path or increasing the shared publish interval is the bounded operational
mitigation; cloud-side Smart-Home integration remains a deferred alternative.

TEL-ENV-001 now provides the repository candidate for that AWS-side reduction.
C6 REV34 sends its periodic AWS telemetry only as one retained, sub-4096-byte
`telemetry/state/v1` envelope; it does not dual-publish legacy scalar telemetry.
The Foundation and Notification paths validate and internally normalize the new
topic while continuing to accept old scalar publishers automatically. Existing
DynamoDB rows, History, WebSocket events, notifications and authorized Vehicle
API JSON remain unchanged. 201 focused tests pass, as do N16 (27.4% flash,
18.2% RAM) and XIAO (83.0% flash, 17.9% RAM) builds. On 2026-09-26 the two
Lambdas and exact Notification Rule extension were deployed narrowly after two
over-broad CloudFormation Change Sets were rejected before execution. A
productive IoT smoke test proved Envelope normalization and subsequent legacy
scalar update of the same canonical State row; invalid identity was rejected,
logs remained clean and the isolated test row was deleted. AES256/versioned
rollback artifacts exist for both Lambda ZIPs, the previous Rule and Foundation
template. Direct deployment introduces known CloudFormation drift that the next
reviewed stack change must reconcile. No REV34 firmware was released; physical
coexistence/reconnect and roaming measurement remain the acceptance gates.

REV35 now extends the envelope-only contract to secure local MQTT and introduces
one shared activity/cadence state machine for both transports. AWS retains its
5-second active default; local MQTT has a separate 60-second default. Charging
uses at least 30 seconds, parking steps to 5 minutes after 10 minutes and to 10
minutes after 30 minutes. Relevant discrete transitions and entry into the
provisional absolute 12 kW peak band publish immediately, while ordinary analog
and GPS noise does not. Local MQTT deletes retained legacy scalar telemetry once
after upgrade; Birth/Last Will identity and presence remain separate protocol
messages. The local ioBroker envelope unpacker is explicitly deferred to its own
work package and is a gate before upgrading either local-MQTT pilot adapter.

C6 REV36 additionally attaches direct ABRP to that scheduler while preserving
its independent 60-second active interval and ABRP HTTPS payload. The maintainer
will field-test REV35 as the MQTT-envelope baseline; REV36 is the subsequent
ABRP-scheduler candidate. Both C6 targets compile at 27.5%/18.2% and
83.3%/17.9% Flash/RAM.

The exact REV36 N16 and XIAO applications are now active in the controlled
WebFlash catalog through replacement-free Change Set
`webflash-rev36-20260928`. Private versioned/AES256 S3 read-back matched both
source hashes; the stack is `UPDATE_COMPLETE`, Lambda is active/successful, IAM
is restricted to the two exact objects and anonymous firmware access remains
HTTP 401. No active firmware grants existed at activation time. Physical
installation of the exact WebFlash release remains open.

WiCAN REV13 work has started. It replaces periodic AWS scalars with the same
version-1 envelope and shares a WiCAN-specific power/charging/parked scheduler
between AWS and ABRP Lite. Its 4-MB build passes at 73.9% flash and 13.0% static
RAM, leaving 464,787 bytes in the OTA slot. Repository backend definitions now
allow the two 12-V system keys in envelopes, but that backend change is not
deployed. The subsequent approved code-only rollout updated only State Ingest
and Notification, retained encrypted/versioned Lambda and IAM-policy rollback
artifacts, and passed an isolated two-signal production smoke test. That test
also found and corrected the narrowly missing SessionTable `UpdateItem` action;
all test rows were removed and final error-log checks were empty. REV13 remains
unflashed pending later maintainer testing.

ADP-INF-001 adds a read-only `MOT Adapter Informationen` block at the end of the
authenticated Settings page. It reads DeviceId, Board, firmware version,
CAN1/CAN2 decoder keys and local IP address from the existing authorized vehicle
snapshot and reloads them with vehicle selection. Missing topics display `--`.
REV18 now emits Board as retained `system/board` birth state. No backend route, schema or
authorization change is required. The focused portal/i18n contracts and
JavaScript syntax checks pass. Maintainer acceptance passed on 2026-09-07 with
REV18, including the complete firmware-to-AWS-to-dashboard presentation path;
desktop and smartphone layouts were also accepted with empty fields from older
firmware. ADP-INF-001 is complete.

Firmware now supplies the configured CAN1 and CAN2 decoder keys to the shared AWS
client, which publishes them as retained birth state alongside the firmware
version. The generic State ingestion requires no schema or deployment change.
Repository contract tests pass and both C6 plus both LilyGO AWS targets compile;
the WROOM AWS source integration is present, but its existing 4 MB default OTA
partition is currently 4,156 bytes below the size required by the complete image
and remains a release-boundary issue. No live-dashboard rendering is introduced.

OPS-001 now decouples the interactive History diagrams from the personal
30-day range forecast. `GET /api/vehicles/{vehicleId}/history` returns only the
six chart series, while the separately JWT-authorized
`GET /api/vehicles/{vehicleId}/range-forecast` is loaded once per selected
vehicle and may fail without clearing or delaying the charts. The reviewed
2026-09-04 Foundation Change Set modified only the existing Vehicle API and its
integration without replacement and added the new route; stack `mot-aws-3-1`
reached `UPDATE_COMPLETE`, the route reports JWT authorization, and anonymous
requests to both endpoints return 401. Hosted `motbeta` and production
`/dashboard/` acceptance passed on desktop and smartphone with two users on
2026-09-04, closing this History/forecast slice of OPS-001.

ADM-UX-001 completed a dedicated portal administration page.
`Beta-Onboarding verwalten` and Web-Flasher grant/revoke are no longer embedded
in the dashboard. The desktop sidebar and compact smartphone header expose
`Administration` only after an authenticated `mot-beta-admins` group check, and
the destination page independently keeps its forms hidden until the same check
passes. Existing backend authorization remains unchanged and authoritative.
Hosted desktop and smartphone acceptance passed in German, English and French
with both an administrator and a standard user; the latter saw no privileged
navigation or forms.

DASH-SCROLL-001 is complete. The sticky desktop sidebar now scrolls independently
within the available viewport, keeping Administration and the lower information
block reachable in short Safari windows. Brand, navigation and status content
retain their natural size; the existing smartphone layout remains unchanged.
Four focused dashboard suites pass with 42 tests, and hosted desktop and
smartphone acceptance passed on 2026-09-28.

SET-UX-001 completed a dedicated personal settings page. Range
basis, SOC reserve, email/SMS notification controls and daily, journey and
charging summaries no longer occupy the live dashboard. The authenticated page
lists only assigned vehicles and scopes every preference operation to the chosen
vehicle without starting telemetry polling or a WebSocket. The dashboard retains
only the preference read required for its range forecast. Existing backend data
and authorization are unchanged. Hosted `motbeta` desktop/smartphone acceptance
and a persistence check passed on 2026-09-03; the same content is approved for
the normal `/dashboard/` release.

DAY-SUM-001 is closed with a deployed optional daily email summary backend. It aggregates
per-user journey and charging completion events by their end date, uses
`Europe/Zurich` calendar boundaries and retries hourly from 00:05 through 08:05
while an activity is still running. At the deadline, completed activity is sent
with an explicit exclusion note for an ongoing session; empty days remain silent.
The preference defaults off and is independent from individual reports. Reviewed
Change Set `day-sum-001-20260903` added the Zurich scheduler and updated the
shared Lambdas in place without replacing any table or function; stack
`mot-dev-notifications` reached `UPDATE_COMPLETE`, the schedule is enabled and
the public API remains JWT-protected. The hosted portal and overnight Scheduler
path passed on 2026-09-04; enabled users received successfully prepared emails
and the maintainer verified the reported journey and charging data as correct.
The 2026-09-05 overnight follow-up found one narrow transition gap: a journey
stopped shortly before midnight and charging began shortly afterwards, while the
00:05 check saw neither session as active. The repository now independently
retains the last real movement (`Speed > 1 km/h`) across journey cleanup and
defers when it is less than 30 minutes old. Zero-speed and mere online telemetry
cannot prolong the guard; hourly retry and the 08:05 bound are unchanged. All 91
notification tests pass. The isolated Notification Lambda update is deployed and
reports `Active`/`Successful`; its invalid-topic smoke probe passed. The
maintainer accepted the remaining low-risk midnight/connectivity transition on
2026-09-10 and closed the follow-up without changing the 00:05 schedule.

The controlled 2026-09-03 Pioneer SOC run established `0x48D data[7]` as an
exact Standard-CAN copy of the visible whole-percent SOC and `data[6]` as a
separate internal SOC-like value that remained roughly 6–8 points lower. The V1
decoder now publishes these optional values as `bms/soc_display` and
`bms/soc_internal` without replacing canonical Display-CAN `display/soc`. The
portal renders them only when present. The large-battery capture contained no
`0x48D`; its independent `0x1B1` SOC/SOH fields are also optional portal details.
The main dashboard now enforces that contract by source priority rather than
latest arrival time. A production comparison on 2026-09-26 showed several older
Pioneer V1 revisions with valid Display-CAN SOC between 36 and 88 percent while
their slightly later invalid `bms/standard_soc` remained between 94 and 100
percent. Display-CAN therefore remains authoritative; BMS SOC is only a fallback
when no Display-CAN value exists, while the separate MOT Lite views retain their
profile-specific BMS selection.
Normal History now preserves `bms/soc_internal` independently at the core
five-minute cadence and overlays it as a labelled optional curve beside the
canonical Display-CAN SOC. The bounded diagnostic path already captures this and
all other numeric/boolean `bms/*` topics at their incoming cadence.
The replacement-free 2026-09-03 Foundation update activated this path in
production. Its first real Pioneer bucket stored `socInternal=90` at 11:45 CEST.
Diagnostic capture now includes `pioneer` alongside `xrpioneer2`; a per-vehicle
deadline stops Pioneer automatically on 2026-09-06 at 23:59:59 CEST while the
existing global `xrpioneer2` deadline remains unchanged. Immediate read-back
captured `display/soc=98`, `bms/soc_display=98` and `bms/soc_internal=90`.

On 2026-10-18 the reusable diagnostic path was reactivated for `pioneer` after a
reported Display-SOC jump from 18% to 49% at charge start. The vehicle currently
reports `C6-001-REV44-DATA-VOLUME-ANALYSIS`; this build already publishes the
required Display-SOC, Pioneer internal/display SOC, pack voltage/current/power
and provisional cell min/max/delta values, so REV45 is not required for the
capture. Parameter-only Change Set `dbg-pioneer-soc-20261018` completed without
resource replacement. The Pioneer-specific and global deadline is
2026-10-28 21:39:01 UTC, rows retain the existing 14-day TTL and the other
allowlisted vehicles retain their earlier expired per-vehicle deadlines. No row
had arrived in the immediate post-deployment check because the adapter had not
published again yet.

CHG-SUM-001 adds an optional email-only summary for qualified charging sessions.
It deliberately uses only the normal notification telemetry stream and never
reads diagnostic history: SOC is `display/soc` from Display CAN, with normal
charging state and power topics used for qualification and estimated energy.
Charging qualifies after 45 continuous seconds and completes on unplug or ten
continuous minutes after charging stops. The backend deployed through
`mot-dev-notifications` and reached `UPDATE_COMPLETE`. A conditional migration
enabled the option for all 9 existing records that already had both email and
journey summaries enabled; no non-matching record was changed. The repository
checkbox and three-language text pass validation. Hosted portal upload and live
end-of-charge email acceptance remain open.

DBG-001 closed after delivering the bounded MOT diagnostic path started on
2026-09-01 when `xrpioneer2` reported an SOC rise from roughly
45% to 75% while charging followed by an immediate return to roughly 45% at
vehicle switch-on. The normal History reproduces the transition but does not
retain voltage/current/cell-extrema series. The repository now contains a
separate fail-closed raw diagnostic path for numeric/boolean `display/*`,
`charging/*` and `bms/*` telemetry, with exact vehicle allowlist, absolute expiry,
seven-day TTL, dedicated alarm and bounded CSV export. GPS and structured payloads
are excluded. The replacement-free Change Set
`dbg-001-xrpioneer2-20260901` deployed successfully to `mot-aws-3-1`. The
encrypted on-demand table, seven-day TTL and 250,000-write alarm read back, and
capture is active only for `xrpioneer2`. The replacement-free parameter Change
Set `dbg-001-extend-xrpioneer2-20260910` extended its absolute deadline through
2026-09-10 23:59:59 CEST while leaving the seven-day per-row TTL unchanged. The first
consistent query returned 221 rows including pack voltage/current,
pack/vehicle power, cell minimum/maximum/delta, SOC and charging states;
`pioneer` returned zero rows and no debug-ingest error appeared. A bounded CSV
smoke export returned 408 rows. The capture and export tools remain available for
future explicitly bounded operational investigations, but those uses no longer
reopen DBG-001; new decoder or product behaviour requires its own work package.

WEBFLASH-001 started on 2026-09-01 to provide an administrator-approved C6 USB
firmware update inside authenticated portal settings. The accepted flow is
Chrome/Edge only, uses a private immutable image and expiring per-user backend
grant, verifies ESP32-C6 plus target-specific flash geometry and SHA-256, and
writes only the application at `0x10000`. It deliberately exposes no factory
erase, arbitrary file/offset or public firmware download. The server slice is
deployed: private encrypted/versioned S3, TTL grants, admin-only grant/revoke,
authenticated access/download/result routes, five-minute presigned delivery and
bounded audit. The physical B025 N16 update passed with progress and technical
logging. Replacement-free Change Set `webflash-xiao-20260901` then activated the
immutable 4 MB `C6-001-REV14-AWS` XIAO image. A second replacement-free update
added the exact N16 release in parallel: Gino receives XIAO while
`info@muehlberg.ch` receives N16. The unauthenticated access route still returns 401. The repository
portal now includes the role-protected admin grant/revoke form and a three-language
pilot flasher that remains hidden without positive backend authorization. Its
vendored `esptool-js` flow checks the exact N16/CH343 or XIAO native-USB identity,
ESP32-C6, 16 MB or 4 MB flash, release metadata, image length and SHA-256 before
the fixed configuration-preserving write. Repository tests pass; hosted portal
upload and physical XIAO acceptance remain open. The SOC-decoder successor
`C6-001-REV15-AWS` is now built, packaged and active for both WebFlash targets.
The replacement-free Change Set `webflash-rev15-20260903` changed only the exact
release parameters, Lambda environment and object-key-scoped IAM reads; the
stack returned to `UPDATE_COMPLETE`. Existing REV14 grant records remain stored
but require an explicitly audited REV15 regrant before use. A subsequent
integrity check caught that the initially packaged REV15 binaries still embedded
the REV14 runtime string. Correctly rebuilt XIAO and N16 images now embed
`C6-001-REV15-AWS`; two replacement-free correction Change Sets activated their
new exact object keys and hashes. The packaging tool rejects binaries that do
not contain the declared version. `xruser` has an audited 48-hour XIAO grant, and
principal-specific read-back returns only the corrected 4 MB artifact.
REV16 remained internal and unpublished because its binary/runtime release
identity was still REV15. The consolidated `C6-001-REV17-AWS` release is active
for both C6 WebFlash targets as of 2026-09-07. N16 is 1,439,600 bytes with
SHA-256 `7a206884b4cf029300173bee08d32a6f8b9c12224ad28a4364a29f16824e2a5f`;
XIAO is 1,425,792 bytes with SHA-256
`7ab81ba5620a6ae211e84c402e01058f457354dd98a97120a89c14693a759ad2`.
Replacement-free Change Set `webflash-rev17-20260907` completed successfully;
S3, stack parameters and Lambda environment read back the exact immutable
artifacts. REV15 firmware grants fail closed and require an explicit REV17
regrant; password-recovery grants are independent and unchanged.
The successor `C6-001-REV18-AWS` is active for N16 and XIAO. It adds retained
`system/board` and identifies V1 as
`standard-can-v1-pioneer-gen1-midrange` while preserving numeric profile value
`2` and the former command alias. Replacement-free Change Set
`webflash-rev18-20260907` completed successfully; exact S3 hashes, stack/Lambda
configuration, anonymous 401 and fail-closed REV17-grant checks passed.
The repository additionally provides an independently authorized Web-Serial
recovery for a lost local adapter password. A time-limited admin grant is required
for the exact portal user and is separate from every firmware release grant. The
browser sends the existing `admin recover` command to the normally running adapter
at 115200 baud, displays the replacement only locally and sends no password to
AWS or audit storage. Only the password-bearing NVS key changes; WiFi, CAN,
services, AWS credentials and assignment remain intact. Direct physical console
access remains an acknowledged parallel path rather than a claimed hardware
security boundary. The reviewed Change Set
`webflash-password-recovery-20260907` added the five JWT-protected routes and
updated the existing Lambda/integration in place without replacement or deletion;
`mot-dev-onboarding` reached `UPDATE_COMPLETE`. Anonymous access returns 401,
portal-origin CORS passes, and a controlled `xruser` grant/access/start/result/
revoke smoke test ended with the temporary grant revoked. Repository tests pass;
productive browser/adapter acceptance passed on 2026-09-07, including a real
password replacement, the final password-display/confirmation layout and
subsequent administrator grant revocation. Function and GUI are accepted.

I18N-001 has a repository-complete portal localization slice. German remains the
project language and the dashboard default/fallback; a persisted selector adds
English, French and Italian without changing the English-only local firmware wizard.
Static labels, runtime state, accessibility labels, dates and History charts use
the selected locale. Desktop and smartphone browser acceptance passed in all
three previously deployed languages. The German one-page pilot handout remains authoritative and the
same generator now produces reviewed English and French PDFs. Hosted portal
upload and native-speaker review of the French wording remain open.
The public landing page now mirrors the four-language choice and links to a
dedicated `/onboarding/` page with prominent user-to-adapter and user-to-Portal
paths plus high-contrast active states. The refreshed MOT Platform/MOT Lite
presentation, secure local MQTT path and bounded local journey journal passed
repository checks and hosted desktop/smartphone maintainer acceptance on
2026-09-24. The 2026-09-04 Italian extension
covers the landing page, onboarding diagram, dashboard, settings, administration,
Web-Flasher, runtime states and locale-sensitive values; repository contracts pass,
while hosted upload and native-language review remain open.

ONB-UX-001 completed the guided C6 local-onboarding flow on 2026-08-25. The
one-time credential transition now requires confirmation, the authenticated
wizard owns WiFi, CAN, services and validation, and its progress survives required
reboots. A 2026-09-01 N16 refinement now saves every wizard section without an
intermediate restart, presents a non-secret review, and applies GPS, WiFi, CAN and
services with one consolidated restart before real-IP and runtime validation. The
protected local access point remains reachable until explicit
completion; the final handoff reports the active profile, SSID and current IP
without exposing a secret. Factory-first-run acceptance passed repeatedly on B025,
and B021, B023 and B024 received the configuration-preserving firmware update.
History, email and SMS remain optional administrator-enabled services pending the
future onboarding admin tool.
Pilot feedback is incorporated in the repository: displayed local HTTP addresses
are clickable, wizard actions provide immediate progress feedback, the GPS option
is compact, and CAN2 is presented as fixed Microlino Display CAN while retaining
the extensible decoder-profile model. Physical acceptance remains pending.

The unified C6 firmware now keeps every provisioned adapter AWS ready while
allowing the user to disable MOT Cloud independently in the authenticated local
wizard or configuration page. Existing devices default to enabled, disabling
retains certificates and vehicle assignment, and ABRP can operate as the only
active Internet telemetry service over WiFi. The offline History cache pauses
without deleting queued records while MOT Cloud is disabled. Both canonical C6
builds, the 85% XIAO gate and 199 repository tests pass. ABRP credentials require
a separate confirmed deletion that also disables ABRP; blank secret fields retain
their stored values. Physical mode-switch and credential-lifecycle acceptance
remain open.

The first productive Pioneer mode-switch exercise found two local-wizard defects:
an unchanged WiFi form still forced a misleading reboot/AP handoff, and enabling
MOT Cloud inside an already running wizard did not initialize the AWS client.
The consolidated apply step supersedes both special cases: every section continues
immediately and one final restart initializes all selected runtime services before
validation. AWS status now retains
the last TLS error code and detail after a bounded connect failure. Repository
tests and both C6 builds pass. The observed Pioneer `rc=-2` failure ended at the
former five-second TLS-handshake boundary despite adequate Home WiFi; the bound
is minimally raised to seven seconds while the five-second socket timeout and
retry policy remain unchanged. Productive runtime confirmation of the new
seven-second bound remains open.
The maintainer subsequently repeated MOT Cloud disable/enable on Pioneer over the
configured Home WiFi: reconnection was initially delayed, then recovered without
intervention and AWS telemetry resumed; ABRP continued to behave as expected.

RNG-SET-001 has a repository-complete additive implementation for personal range
settings. The authenticated per-user/per-vehicle preference record now supports
a 20–500 km full-range basis and 0–50% SOC reserve, defaulting compatibly to
140 km and 0%. Both fixed and confidence-blended personal forecasts use the
configured values. The fields are grouped discreetly in the current settings
card. The isolated Preference Lambda update is deployed and healthy; the
maintainer uploaded the dashboard and confirmed that both values persist and
affect the displayed range. Cross-vehicle validation remains open. A dedicated
settings page with a return button is the documented follow-up layout slice.

PWR-FRESH-001 completed a portal refinement for the
adaptive charging/power overview card and net-power History. It uses authoritative per-topic
`receivedAt` metadata and the existing 120-second freshness boundary. Depending
on the visible mode it evaluates charging/plugged state, vehicle/pack power or
both; stale contents are dimmed and annotated with the local time of the last
measurement while the retained value remains visible. Net-power History applies
the same wording to its last real sample before gap-closing zeroes. The full 185
portal/tool tests and JavaScript syntax validation pass. Hosted desktop and
smartphone acceptance passed on 2026-08-24; the sprint is closed.

OPS-001 is active after a live capacity incident on 2026-08-24. The regional
Lambda concurrent-execution quota was effectively only 10 and remained saturated
at 10/10 from 20:03 through 20:09 CEST, producing 385–620 throttles per minute.
State ingest and notification processing were the main consumers; transient
Vehicle and Notification API 5xx responses caused the portal to present intact
History and confirmed destinations as unavailable. DynamoDB showed no throttling.
The repository portal now retries only transient authenticated reads and loads
preferences and SMS status independently. Live read-back on 2026-08-25 reports
the regional quota restored to 1,000. Request
`f264d9016cab4178b782ed315413fa8b1DzGq1fA` opened support case
`178759663200182`; no 1,001 dependency remains. Two account-level alarms are
live on the confirmed operations topic; their `OK` actions are removed and the
concurrency warning is aligned to 800. A minimal, no-replacement Change Set has
also deployed an exact AWS IoT `WHERE` filter so irrelevant telemetry no longer
invokes the Notification Lambda. Stack and effective SQL read-back pass; full
post-filter capacity observation and hosted portal acceptance remain open.

SMS-001.C is deployed with an auditable administrator approval store and
exact-principal operator role. The SMS-001.E backend is also deployed through two
reviewed, replacement-free Change Sets: authenticated users can register and
verify a Swiss mobile destination for a selected vehicle, while activation
remains locked to a separate exact administrator approval. A shared number is
verified once by fingerprint but retains independent approval and opt-in for
every user–vehicle association. JWT and direct unauthenticated probes fail. The
hosted portal has completed the
first Swiss verification-code flow after narrowing the required implicit send
permission to the exact `MOT/CH` sender. AWS reports the destination `VERIFIED`,
and the controlled Pioneer association now has a 30-day version-1 administrator
approval plus atomic audit event. SMS-001.D is deployed and active for only SOC
target and qualified charging-stop events; journey summaries remain email-only.
The dispatcher revalidates every approval, verified destination, CH format,
single-part body, fixed `MOT/CH` sender, live USD 10 spend limit, `OK` alarm,
idempotency and destination/day rate boundary. The legacy SNS wildcard was
removed and Pioneer opt-in is restored.
The first live cost reconciliation reached USD 0.61488 and correctly put the
initial USD 0.60 alarm into `ALARM`; email remained independent. AWS subsequently
approved production access and a maximum monthly text quota of USD 50 in
`eu-north-1`. On 2026-08-29 the project applied its lower USD 10 provider
override, aligned the fail-closed Lambda expectation to USD 10 and raised the
CloudWatch warning to USD 6. All three controls read back consistently, the alarm
is `OK` with no recovery action, and current measured spend is USD 0.92232.
Support case `178763910400803` and quota request
`c52b7741a4e942cb89dc4e65a33e793afkks4KMb` are fulfilled.
The `xruser`/`xrpioneer2` pilot association is independently ready: active
vehicle access, confirmed and enabled Swiss destination, matching unexpired
administrator approval and verified destination all pass. A reviewed
CloudFormation update added its second exact destination authorization to the
Notification role without a wildcard. The new privacy-safe dispatcher-gate
preflight reports `ready=true`; no SMS was emitted and measured spend remained
USD 0.61488.
The first post-activation Ladestopp produced its email but the SMS provider call
failed after all application gates. A direct identical call was accepted and the
maintainer confirmed handset receipt at 13:23, isolating missing Lambda IAM for
the exact verified destination and configuration set. Those two exact resources
are now deployed alongside the fixed sender; no wildcard was added. Transport
and handset delivery pass, while a new idempotency-distinct charging session is
still required for full end-to-end Lambda acceptance.
The following SOC-target crossing at 97% passed end to end with stored email and
SMS `SENT` evidence and maintainer receipt of both. A later charging stop produced
no second event because it remained in the already-consumed plugged session,
confirming one-stop-per-plug-session idempotency. Charging-stop SMS acceptance
therefore needs one fresh unplug/replug session.

SES-001 has a deployed and DKIM-verified MOT domain identity for Cognito
invitation, verification and recovery mail. A direct message from
`MOT Portal <support@microlino-open-telemetry.ch>` reached the controlled demo
mailbox. AWS granted transactional production access, and a reviewed Change Set
changed only the user pool email configuration to SES `DEVELOPER` mode without
replacement. Cognito accepted a renewed demo invitation from the MOT sender;
receipt and the first-password flow pass, while password-recovery acceptance
remains open. SOC and journey notification mail continues through SNS and does
not inherit the Cognito SES sender.

DEMO-001 completed on 2026-08-20 as an isolated static portal demonstration. The
invited `demo@microlino-open-telemetry.ch` Cognito identity has access only to
`demo-pioneer`, which contains 24 sanitized frozen State records, 1,398 History
records tiered to the portal's three query resolutions and one fixed location at
`47.46268167287872, 8.180829969601682`. Device/network identifiers and source GPS
are excluded, the demo is forced offline and no live ingest path was added. The
password remains entirely in Cognito's first-login flow. First-login and hosted
portal acceptance passed for the demo alongside normal user accounts. The
Notification Preference API is server-side read-only for `demo-pioneer`:
arbitrary destination changes now return 403 before persistence or SNS subscribe,
while GET exposes disabled settings. Live runtime checks passed and no demo
preference record exists. The matching disabled portal presentation passed hosted
acceptance. Claim consumption is likewise deployed
read-only for accounts with ACTIVE access to `demo-pioneer`: a direct Lambda test
with the demo subject returned 403 before claim processing. Administrator claim
issuance and normal beta accounts remain unchanged; the hosted portal hides
**Fahrzeug hinzufügen** for demo identities.

CACHE-001 closed on 2026-08-21 after delivering an optional, default-off
SOC/Speed store-and-forward pilot. Its minimal `mot-test` AWS lane was deployed
and passed synthetic original-
timestamp and duplicate-replay checks without writing operational State. The
shared C6 journal/replay implementation, authenticated control, 155 repository
tests and both canonical builds pass; XIAO remains a build-only compatibility
target. Physical testing completed on the dedicated no-GPS B025
nanoESP32-C6-N16 rather than the productive adapter. Its 256 KiB cache supported
physical SOC, Speed, hard-power and
in-flight-ACK-loss recovery all pass. Cost Explorer reported USD 0 for IoT,
Lambda, DynamoDB and CloudWatch during the intensive test period; a conservative
24-byte-record/16-KiB-physical-write bound supports decades of N16 flash life at
two fully offline driving hours per day.

The first B025 hotspot acceptance also closed a least-privilege test-policy gap:
AWS IoT requires `iot:RetainPublish` separately from `iot:Publish` for the
firmware's retained Last Will and Birth metadata. The isolated policy now allows
it only on the permitted status, system and live telemetry test paths. The device
certificate fingerprint matched AWS and B025 published all Birth fields.

The first physical CACHE-001 SOC outage/reconnect path now passes on B025. During
an iPhone hotspot loss, both CAN controllers continued with zero errors and three
SOC samples entered the bounded journal. Reconnection restored live publication,
the backend acknowledged exactly one three-sample batch with original timestamps,
and the local cache emptied with no drops, corruption, duplicates or rejection.
Hard-power recovery evidence is recorded below; write-amplification and cost
evidence remain open.

The next physical return drive closed moving-Speed replay: seven non-zero
minute/transition samples and terminal zero transitions were retained through a
hotspot outage and acknowledged with their original timestamps after reconnect.
The isolated table and local counters show no loss, corruption, duplicate or
rejection. The maintainer confirmed that the three terminal-zero transitions
occurred during the final parking manoeuvre; no additional zero followed the
definitive stop and charging start. Continuous-standstill suppression therefore
passes without a debounce change.

B025 now also passes full-power journal recovery. Seven queued records survived
a cold power interruption with the hotspot disabled; LittleFS recovered with no
corruption or drop, CAN resumed with zero errors and the invalid cold-start clock
created no sample. Hotspot/NTP recovery added one correctly timed SOC sample
before AWS connected, then one acknowledged eight-record batch emptied the
journal. Original timestamps are preserved and all 85 isolated physical test
records have unique logical signal/timestamp keys.

In-flight acknowledgement recovery also passes. A test-only, default-true
CloudFormation switch temporarily suppressed ACK delivery after AWS stored an
eight-record batch. B025 remained at nine pending records and was hard-powered
off. With ACK delivery restored, reboot plus fresh CAN publication replayed the
same batch; DynamoDB created no rows, reported eight duplicates and accepted the
ninth record separately. Final cache state is empty with `duplicates=8` and no
drop, corruption or rejection. The stack is `UPDATE_COMPLETE` and the fault
injection switch is restored to `true`.

The production History-backfill backend was deployed additively first for B025's
`cache-b025-n16-01` vehicle identity. The reviewed Change Sets
contained no replacements. The general live ingest explicitly rejects both the
Backfill request and ACK suffix before State or WebSocket work; a direct AWS test
created zero State rows. A marked two-record production smoke batch stored SOC
and Speed in History, the stack is `UPDATE_COMPLETE`, and no error was observed.
B025 used its separate production Thing `mot-esp32c6-4085d9` and exact
`cache-b025-n16-01` namespace. Firmware/LittleFS upload, hotspot recovery, 11
Birth fields and the first real production replay pass. During a mobile outage
both CAN buses continued without errors; one real SOC 87 sample was acknowledged
into History and the local journal returned to `pending=0`, `replayed=1` without
drop, corruption, duplicate or rejection. Synthetic smoke rows were removed,
leaving only the physical replay in B025's History partition.
B025 subsequently completed the longer practical charge-and-drive scenario with
continuous USB power and intermittent HOME/mobile connectivity; the maintainer
confirmed that all expected data appeared in portal History. GPS is recommended
but optional cache hardware. Code inspection confirms that C6 already sets system
UTC automatically from valid GNSS date/time and the cache consumes that shared
clock without location data. Physical offline-cold-start acceptance and stale-
time hardening remain open; no coordinate is cached or backfilled.
The physical GPS clock gate passes on Pioneer: after a network-free cold
start, GNSS set system UTC before any AWS attempt, nine SOC/Speed records were
subsequently replayed when HOME returned, and the journal emptied without loss or
rejection. Two bucket collisions were safely deduplicated. Stale/implausible GPS
time and GPS-versus-NTP precedence remain hardening items rather than blockers for
the validated pilot path. A targeted History review confirmed four offline SOC
samples at 20:10, 20:15, 20:20 and 20:25 CEST, all received together at 20:25:24
only after HOME WiFi returned. This closes CACHE-001; GPS clock plausibility and
GPS/NTP precedence remain a separate backlog item.
Provisioned N16 inventory B021 through B024 subsequently received the identical
verified application image after individual 16 MB and byte-identical partition-
table checks. All four retained their unique AWS credentials and mounted
LittleFS with an empty 256 KiB cache disabled by default; NVS, filesystem and
credential partitions were not rewritten.
The matching XIAO compatibility build passes 30 focused contracts and the strict
flash gate at 82.40% of its 1,703,936-byte OTA slot, leaving 44,249 bytes to the
85% ceiling. The current 4 MB layout provides dual OTA slots and 640 KiB
LittleFS with a 128 KiB cache ceiling. OTA rollout is valid only after confirming
that a target already uses this layout; an unknown older layout needs read-back
inspection and possibly one controlled USB migration.
Gino's existing XIAO identity `mot-esp32c6-a3bd10`/`ginopioneer` is now also
cloud-ready for optional Backfill. A reviewed no-replacement Change Set added
`ginopioneer` to the effective Backfill allowlist, and IoT policy version 2 grants
only the exact Backfill-ACK Subscribe/Receive path in that vehicle namespace.
The stack is `UPDATE_COMPLETE`; the device-side cache remains default-off and no
test row was inserted into Gino's History.
`xrpioneer2` is now also accepted by the server-side offline History Backfill
path. Replacement-free Change Set `cache-xrpioneer2-backfill-20260903` added only
that vehicle to `OfflineHistoryBackfillVehicleAllowlist`; the Backfill Lambda and
derived IoT rule updated in place, the stack returned to `UPDATE_COMPLETE`, and
the effective Lambda allowlist read-back includes `xrpioneer2`. This does not by
itself enable the adapter-side cache, which remains a separate local setting.
B021 `MOT-EC18DB`/`ml-pilot-021` is likewise cloud-enabled for operational
History and optional offline Backfill as of 2026-08-28. The reviewed Change Set
`enable-ml-pilot-021-history-20260828` modified only the two Lambda environment
allowlists and their derived IoT rules without replacement; the stack returned to
`UPDATE_COMPLETE`. IoT policy version 2 adds only Subscribe/Receive on the exact
`mot/ml-pilot-021/history/backfill/ack/v1` path. Both Lambdas are active with
successful updates. The adapter-side cache remains a separate, default-off local
setting and must be enabled in the authenticated device wizard before any offline
samples are collected.
The active `ml-pilot-030` owner assignment is now also enabled for operational
History and offline cache Backfill. The reviewed replacement-free Change Set
`services-ml-pilot-030-20260905` modified only the two Lambda functions and their
IoT rules; stack `mot-aws-3-1` returned to `UPDATE_COMPLETE`, both effective
allowlists include `ml-pilot-030`, and the device policy already contains the exact
Backfill-ACK subscribe/receive path. The adapter-side cache remains a separate
local setting. No notification preference or verified SMS destination existed at
the time of this server-side enablement, so email/SMS remain user-completed steps.
The confirmed pilot account for B028 now owns active vehicle `ml-pilot-028` after
successful claim consumption. Reviewed replacement-free Change Set
`services-ml-pilot-028-20260915` added only that vehicle to operational History
and offline cache Backfill; the two existing Lambda functions and their derived
IoT rules were modified in place, stack `mot-aws-3-1` returned to
`UPDATE_COMPLETE`, and both Lambdas read back `Active`/`Successful` with the
effective allowlists containing `ml-pilot-028`. No notification preference or
SMS destination record existed at activation time. Adapter-side cache collection
and notification destination configuration therefore remain user-completed steps.
The active `ml-pilot-026` owner assignment is likewise enabled for operational
History and offline cache Backfill. Reviewed replacement-free Change Set
`services-ml-pilot-026-20260905` changed only the same two Lambda functions and
their derived IoT rules; stack `mot-aws-3-1` returned to `UPDATE_COMPLETE`, and
the device policy already contains the exact vehicle-scoped Backfill-ACK
subscribe/receive path. At verification time the adapter had published only
system and connectivity telemetry on firmware `C6-001-REV10-AWS`; no CAN, trip,
charging or GPS values and no notification preference record were present.
Adapter-side caching and notification recipients remain user-completed steps.
Reserved vehicle identity `ml-pilot-029` is pre-authorized for operational
History and server-side offline cache Backfill before adapter activation and
claim consumption. Reviewed replacement-free Change Set
`pregrant-ml-pilot-029-20260912` modified only the two ingest Lambdas and their
derived IoT rules; stack `mot-aws-3-1` returned to `UPDATE_COMPLETE` and both
effective allowlists contain the identity. No Thing or telemetry state existed at
that point. Device activation must still create and verify the exact Backfill-ACK
policy, while adapter-side caching, ownership and notification destinations remain
separate later steps.
The confirmed pilot account `be07@microlino-open-telemetry.ch` owns active vehicle
`ml-pilot-027`. On 2026-09-01 the reviewed no-replacement Change Set
`enable-ml-pilot-027-history-20260901` added that vehicle to operational History
and Backfill; only the two Lambda functions and their IoT rules were modified, and
the stack returned to `UPDATE_COMPLETE`. Email notification is enabled but its
destination remains unconfirmed. SMS remains safely disabled because no German
destination has yet been entered and confirmed; administrator approval follows
that user-controlled verification. Device-side cache collection remains a separate
wizard switch.
B025 was assigned to the confirmed `news@muehlberg.ch` portal account through an
`ACTIVE/OWNER` UserVehicleAccess record after an empty conflict check.

On 2026-08-26 B025 was fully retired from AWS at the maintainer's request. A
no-replacement Change Set removed it from productive History and Backfill
allowlists. Its 28 State rows, 177 History rows, account association and
Notification session were deleted, followed by its productive Thing, policy and
certificate. The dedicated `mot-cachetest` stack and separate external test
certificate were also deleted. Negative read-backs show no remaining B025 Thing,
certificate, data partition, account association or active stack; historical
validation evidence remains documentation only.

The existing productive Pioneer N16 `MOT-80A2DA` is now the second controlled
CACHE-001 rollout. Its partition table matched the target byte-for-byte, allowing
an application-only upgrade without rewriting LittleFS, credentials or NVS. It
returned online as the unchanged Thing `mot-esp32c6-daa280`/vehicle `pioneer` on
`C6-001-REV7-AWS`; cache mount and explicit enablement pass. The least-privilege
ACK policy and operational Backfill allowlist now cover Pioneer, while physical
CAN outage/replay acceptance now passes: six five-minute/terminal SOC samples from
an offline charging period were stored with their original times and acknowledged
together without loss. One later retry was deduplicated as designed. The cache is
empty and mounted with no drop, corruption or rejection, so provisioned inventory
N16 adapters may proceed through the same controlled upgrade process.

HIS-SIGN-001 has a repository-complete portal refinement for historical net
power. It displays consumption as negative and charging/regeneration as positive,
using a symmetric axis and explicit zero line while preserving stored History and
API semantics. Existing `xrpioneer2` records need no migration; read-only AWS
checks confirmed that the vehicle is History-enabled and actively owned by the
confirmed `xruser` account. Local desktop and smartphone acceptance passed;
hosted upload and acceptance remain open.

HIS-BIN-001 has hosted acceptance for a combined charging/plugged History card.
The two independently reported binary series now use solid and dashed step lines,
holding state horizontally and changing only through vertical edges so missing
points cannot create diagonal transitions. A follow-up repository fix makes
parameterless automatic refreshes retain the selected range and resynchronize the
active button, preventing a selected 7d view from silently requesting 24h. Hosted
7d acceptance passes. The 30d follow-up identified confirmed 10-second Vehicle API
timeouts, account throttling and an unintended full History reload from every
five-second vehicle poll. The repository fix removes poll-driven reloads,
coalesces overlapping requests, retains visible charts on refresh failure and
raises the Vehicle API to 256 MB/25 seconds. Local regression coverage passes;
the live capacity update is active and a direct authorized 30d request returned
HTTP 200 with 51 points in 4.995 seconds. Hosted 24h/7d/30d testing passed across
different users on desktop and smartphone. The reviewed CloudFormation
reconciliation reached `UPDATE_COMPLETE`; HIS-BIN-001 is complete.

HIS-HOVER-001 is complete and accepted on the hosted production dashboard.
Mouse/trackpad users can hover any of the four History diagrams to select one
shared timestamp; every diagram with data at that time renders a synchronized
guide line and compact value tooltip. Numeric tooltips use real measurements
rather than synthetic gap-closing points, and charging/cable states remain
explicitly binary. Touch-only devices retain the previous behavior. JavaScript
syntax and 44 focused/existing dashboard contracts pass. This is a portal-only
presentation change with no History API, storage, authorization, AWS or firmware
impact.

HIS-HOVER-002 is complete and corrects the subsequent tooltip validity defect. Numeric and
binary tooltip rows now require a real point in the selected API-resolution
bucket instead of using the nearest numeric point or carrying the last binary
state forward. Optional internal SOC therefore disappears from a synchronized
tooltip when that exact 5-minute, 30-minute or 2-hour interval has no value.
The pointer timestamp snaps to the nearest real primary point of the hovered
chart, so one absent secondary signal cannot suppress the complete tooltip.
The change remains portal-only; focused contracts and JavaScript syntax pass,
and hosted desktop acceptance with sparse internal-SOC data passed on 2026-11-06.

MOT has promoted the reviewed REL-001 repository pilot through `develop` to
`main` and opened the consolidated `v1.0.0-rc.1` release candidate. WROOM evidence,
secure portal onboarding and the LilyGO AWS/LTE functional
path are included. On 2026-08-04 the reviewed portal package was deployed to
`/dashboard/` after backup of the previous directory. The landing page at `/` and
the validated fallback portal at `/motbeta/` remain available. Hosted acceptance
passed for both users and all three devices. Onboarding is not planned for the
firmware's local WebUI.

The local WebUI remains the device-local setup, diagnostics, recovery and OTA
interface. The portal is the user-facing service for accounts, vehicle access and
future fleet functions.

AUTH-PERSIST-001 completed on 2026-08-14. The hosted portal now offers an
unchecked trusted-device opt-in that can renew its one-hour access session through
the existing 30-day Cognito refresh-token lifetime. Only refresh state is retained
persistently; the default remains browser-session-only, logout clears both storage
classes, and hosted desktop and smartphone acceptance passed.

OTA-HW-001 is complete. REV13 reads
the existing Espressif image header and compares chip family and declared flash
size with the running adapter before `Update.begin()`. This distinguishes the
supported N16/XIAO pair without a new package format. N16 adds only 16 bytes RAM
and 1,288 bytes flash; both C6 builds, LilyGO AWS and WROOM base pass, and XIAO
remains below its gate at 83.50%. WROOM AWS currently exceeds its constrained
slot by 3,344 bytes and is not releaseable. Physical rejection of a deliberately
wrong image on N16 subsequently passed as described below.

The first physical REV12 matching-image upload rejected safely without writing,
but revealed that the C6 compile target resolved to the unknown chip sentinel
65535 because the macro spelling was wrong. REV13 corrects it to
`CONFIG_IDF_TARGET_ESP32C6`; a physical matching- and wrong-image retest is
now complete. The matching N16 image installed normally. The XIAO C6 image was
rejected for its declared 4 MB versus the adapter's 16 MB, and the LilyGO ESP32
image was rejected for chip ID 0 versus ESP32-C6 ID 13. Both failures occurred
before writing and left the running firmware unchanged.

NTF-FIX-001 completed on 2026-08-20. It corrects the stale portal email
confirmation flag by reconciling authenticated preference reads with the
authoritative SNS subscription state. The controlled `xrpioneer2` record changed
from false to true while SNS remained confirmed; stack and Lambda health checks
passed, followed by hosted portal acceptance after reload.

NTF-EMAIL-002 is repository- and AWS-complete. It corrects the
multi-vehicle confirmation model: the independent notification address is now
confirmed for one account rather than one vehicle, reused only for further
vehicles of that account, and reconfirmed for a different address. New first-use
addresses live on deterministic account-isolated SNS topics, so the same endpoint
in another account remains an independent confirmation without a cross-account
lookup. Existing central subscriptions remain supported. The issue was confirmed
on `mot-lite-c429d6`, where `info@muehlberg.ch` was already confirmed for another
vehicle of the same account but the additional record had no subscription ARN.
All 137 Notification tests pass. The broad dynamic CloudFormation Change Set was
discarded without execution; the isolated GSI, IAM and Lambda deployment is
healthy and has encrypted pre-deployment Lambda/IAM rollback artifacts. The
controlled repair now reuses the confirmed `pioneer-lilygo` subscription for
`mot-lite-c429d6` without changing its notification switches or requesting a
second confirmation.

JNY-001 is closed as an accepted journey-summary and energy-email pilot. Its
default-off preference API is deployed and the first hosted checkbox is visible.
The deployed backend now adds stable delayed completion, an explicitly labelled
estimate from existing power telemetry, idempotent email delivery and automatic
priority for a future firmware counter. Its reviewed additive Change Set reached
`UPDATE_COMPLETE`; the operational portal text is hosted and the first physical
journey emails were received with plausible telemetry-estimate values.
REV11 now contains the N16-only RAM journey-energy counter. It publishes stable
drawn/regenerated Wh checkpoints every 60 seconds and at stop boundaries; the
backend derives net energy and retains the telemetry-estimate fallback for
missing, inconsistent or stale checkpoints. The final N16 build uses 58,600
bytes RAM and 1,377,732 bytes application flash. XIAO keeps the counter disabled,
builds successfully and passes the 85% OTA-slot gate at 83.40%. Physical runtime
heap and road comparison remain open before wider rollout.

The first REV13 road comparison recorded 4.798 kWh drawn, 0.979 kWh regenerated
and 3.819 kWh net in the firmware counter, but the already dispatched email used
the 3.126 kWh telemetry estimate. The charge boundary had finalized before the
last counter topics were persisted. The repository backend now seals the journey
at that boundary while allowing a bounded 15-second final-checkpoint grace:
complete fresh firmware data takes priority immediately, while missing or old
firmware data falls back automatically to the estimate. All 72 notification
tests cover both paths. The isolated Notification Lambda update is deployed and
reports `Active`/`Successful`; another physical comparison remains open.

The next 10.0 km REV13 journey still used the 0.790 kWh telemetry estimate because
its final 0.823 kWh drawn / 0.163 kWh regenerated checkpoint arrived about
5 minutes 40 seconds after dispatch. The repository normal-stop path now waits up
to another ten minutes after the existing stop confirmation, but finalizes as
soon as a complete fresh counter arrives. Older firmware falls back after the
bound; telemetry-timeout completions and real exclusions remain immediate. All
73 notification tests pass. The isolated Notification Lambda update is deployed
and reports `Active`/`Successful`; only road validation remains open.

A following 47.0 km REV13 journey had its complete 3.331 kWh net firmware
checkpoint in AWS roughly 7.5 minutes before dispatch, but the email still used
the 3.450 kWh estimate. CloudWatch isolated the cause: REV13's bare-text
`energy_counter_id` was not valid JSON and failed before reaching the Journey
session. REV14 publishes the ID as a quoted JSON string. The deployed Notification
Lambda now also accepts only the bounded legacy ID format on that exact topic,
allowing existing REV13 devices to work immediately. The function is
`Active`/`Successful`, a live legacy-format probe returns 200 without error, both
C6 builds pass, and the suites report 74 notification plus six firmware-counter
tests passing. Physical journey validation remains open.

The same drive contained a confirmed 13-minute 52-second intermediate stop. It
was incorrectly merged because the new optional counter wait allowed resumed
movement to clear a stop older than ten minutes. The repository backend now
finalizes that old journey first and reprocesses the same movement as the start of
a new journey; continued standstill can still use the full firmware wait. All 80
notification tests pass. The isolated Notification Lambda update is deployed and
reports `Active`/`Successful`; physical validation remains open.

The following 13 km REV14 journey still fell back although its complete counter
arrived during the wait. CloudWatch recorded repeated `journey session
contention` while connectivity recovery delivered many topics concurrently. The
repository backend now isolates Journey state in `journey#<vehicleId>` items in
the existing table, migrates legacy endpoint/active state on first access (or by
the scheduler), and applies twelve bounded exponential-jitter retries to
remaining Journey-only collisions. No schema or new resource is required. All 81
notification tests and Python syntax validation pass. The isolated Lambda update
is deployed and `Active`/`Successful`; a synthetic namespaced-session smoke test
passed and its test item was removed without residue. A physical
connectivity-recovery repeat remains open.

A following short REV14 journey with immediate charging confirmed that the
former 15-second charge-boundary grace was too short for the garage
mobile-to-Home transition: the complete local counter arrived about 6 minutes
45 seconds after the telemetry email. The repository now keeps the already
sealed journey pending for up to ten minutes at an authoritative charge boundary,
finishes early when a complete fresh counter arrives, and preserves the bounded
telemetry fallback for legacy firmware. All 82 notification tests pass. The
isolated Notification Lambda update is deployed and reports
`Active`/`Successful`; physical road validation remains open.

Three Pioneer summaries on 2026-09-07 then isolated a firmware-side boundary
mismatch: two direct charging transitions had no timely final local checkpoint,
and one preceding counter was still unavailable when the next real journey began.
REV17 now seals and prioritizes the N16 counter immediately on fresh Standard-CAN
plug or charging state. A zero-speed sample merely starts a candidate; only ten
continuous stopped minutes seal that path. A sealed final MQTT triplet is retained
until accepted before later movement may replace its identity. The N16 build uses
58,632 bytes RAM and 1,382,282 bytes flash; XIAO remains counter-disabled and also
builds successfully. Physical installation and road validation remain open.

The maintainer closed JNY-001 on 2026-09-10. Journeys with continuous AWS
connectivity complete normally, and the deployed backend retains its isolated
Journey session, ten-minute firmware-counter wait and 30-minute telemetry
fallback. One rare arrival case remains explicitly accepted: loss of AWS access
during the mobile-to-Home WiFi transition can reorder a locally observed stop,
plug/charge boundary and final counter. REV17+ retains the sealed counter triplet
until publication succeeds. Any material recurrence is a new reliability work
package rather than an open JNY-001 acceptance gate.

The first JNY-001 road observation identified and corrected a post-stop charging
edge: plugging in during the stability window no longer invalidates the completed
journey. That intermediate resume rule was later superseded by the authoritative
hard Standard-CAN charge boundary described below. Subsequent physical journey
email delivery passed.

JNY-001 now also retains the latest per-vehicle completion decision and exclusion
reason after active journey data is cleared. This diagnostic increment was
deployed in place on 2026-08-16 after the first legacy `xrpioneer2` observation
could not be explained retrospectively from the former cleared state. Successful
later completion clears an older exclusion reason.

Standard-CAN plug/charge is now treated as an authoritative hard JNY-001 journey
boundary rather than charging activity inside a drive. This prevents later
legacy speed noise from reopening a stopped journey, permits immediate finalizing
when charging begins and leaves subsequent real movement to start a new journey.
The in-place 2026-08-17 deployment passed its 33 local notification tests and AWS
runtime checks. Basic end-to-end journey email delivery is physically validated;
the hard charge-boundary variant still needs a repeat observation. Multi-journey
energy calibration, firmware-counter comparison and cost evidence remain open.

A 2026-08-26 road observation exposed one false Standard-CAN charge boundary
during continuous driving at up to 83.5 km/h; direct telemetry proved that it was
not a connectivity gap or replay. The Notification Lambda now applies a deployed
two-minute recent-movement guard unless speed zero was observed. Firmware with a
configured Standard-CAN V1/V2 input suppresses both Display-CAN charging frames
`0x603`/`0x604`, making Standard-CAN the exclusive plug/charge source. N16 and
XIAO builds pass; REV8 installation and road-repeat evidence remain open.

JNY-001 also has a deployed 30-minute inactivity fallback for journeys whose
terminal speed or charging signal cannot reach AWS because coverage disappears.
It closes the journey at the last relevant received signal, cancels the pending
offline marker if telemetry returns and explicitly labels timeout-based emails.
The 2026-08-18 in-place deployment passed 35 notification tests and AWS runtime
checks. A physical no-coverage garage observation remains open.

Future firmware feature development is now centered on the dual-CAN ESP32-C6
line, with the 16 MB nanoESP32-C6-N16 as the primary target. The 4 MB XIAO remains
a bounded compatibility target where the shared C6 implementation fits without a
fork. ESP32-WROOM and LilyGO remain supported at their validated baseline but are
no longer feature-development targets. WIFI-001 uses a second C6 WiFi profile for
an external LTE/GSM hotspot; replacement of LilyGO's onboard cellular path remains
an open hardware/architecture evaluation.

LG-CAN2-001 is active as a bounded sustain-only extension for the three available
LilyGO adapters. Repository support for an Adafruit MCP2515 receive-only CAN2,
independent CAN profiles, authenticated diagnostics and a two-slot 4 MB partition
layout is complete. Controlled USB migration and MCP2515 bench discovery pass;
the first road test passed WiFi/LTE switching, mobile outage recovery and cold
restart. A bounded follow-up adds the proven SOC/Speed store-and-forward contract,
default-off with a 128 KiB ceiling and no location data, under the separated
`pioneer-lilygo` vehicle namespace. Both LilyGO environments build; the AWS image
occupies 78.2% of its enlarged OTA slot. TERM-open and SLNT-high hardware
interlocks remain mandatory. Simultaneous dual-bus vehicle reception, cache
outage/replay and OTA-after-migration remain physical gates, so this does not
change the C6 product direction.

LG-S3-001 adds a bounded 16 MB T-SIM7670G-S3-Standard candidate to that sustain
line. The full LilyGO feature set builds at 25.2% of each 5 MB OTA slot, including
WiFi-preferred/LTE-fallback AWS, authenticated portal/OTA, integrated GNSS,
dual CAN and a default-off 256 KiB cache. The existing A7670 AWS image still
builds at 78.4%. Board-specific pins, SIM7670 filesystem-based TLS upload, S3 OTA
header validation and isolated fresh defaults (`mot-sim7670-*` /
`pioneer-sim7670`) are implemented. Hardware flash, AWS TLS/failover, GNSS,
dual-CAN and cache/OTA acceptance remain open; this is not a production claim.

The separated LilyGO namespace is operationally prepared in AWS. Thing metadata
and least-privilege IoT policy version 5 now use only `pioneer-lilygo`, including
the exact Backfill ACK subscribe/receive path. The confirmed portal owner has an
additional ACTIVE/OWNER assignment, and additive History and Backfill allowlist
deployment completed without resource replacement. The final firmware and rebuilt
LittleFS credentials were flashed with verified hashes while retaining NVS; boot
confirmed both CAN channels and the `pioneer-lilygo` credential namespace. Physical
outage/replay acceptance remains open.

The repository-owned public landing page under `build/landing/current/` was
originally deployed to the hosted root on 2026-08-05. Its WEB-002 product-family
refresh was deployed and accepted by the maintainer on desktop and smartphone on
2026-09-24. A repository refresh prepared on 2026-10-15 adds MOT Display as a
third, explicitly local product and distinguishes the maintained 1.28-inch BLE
pilot from the 1.85-inch touch prototype and frozen standalone-CAN study. The
landing page presents the validated architecture, product boundaries, portal,
controlled onboarding, direct ABRP and secure local MQTT paths, bounded local
journey storage and dated project status while remaining operationally separate
from `/dashboard/` and `/motbeta/`. The Display refresh remains pending hosted
upload and maintainer smoke acceptance.

## Supported hardware paths

### ESP32-WROOM

- Current reference platform for the beta devices.
- Supports CAN telemetry over WiFi.
- Can be deployed with or without an optional GPS module.
- Local WebUI, configuration, diagnostics and local OTA are implemented.
- AWS IoT support is implemented as a build option.

### LilyGO T-A7670G

- Shares the telemetry and AWS IoT architecture with ESP32-WROOM.
- WiFi remains the preferred transport and LTE/GPRS is the automatic fallback.
- AWS IoT X.509 over the A7670 TLS client was physically validated through the
  hosted portal on 2026-08-03 with WiFi unavailable.
- LTE resilience now uses explicit runtime APN configuration, bounded registration
  attempts, exponential reconnect backoff and modem recovery after repeated
  failures. Both LilyGO build variants and focused source tests passed on
  2026-08-04. The updated AWS build was then physically validated from WiFi loss
  through A7670 packet data and AWS IoT LTE/TLS reconnection without replacing its
  device identity or credentials, followed by a successful return to preferred
  WiFi and AWS IoT reconnection. A subsequent maintainer road test confirmed LTE
  fallback while driving, recovery after loss of mobile coverage and correct
  operation after a full power cycle. ABRP remains WiFi-only. Extended soak and
  controlled adverse-condition qualification remain open.
- External L76K GPS support exists.
- The operational setup AP uses the local administrator password, all operational
  WebUI/API routes require authentication and local OTA defaults to disabled.
- ABRP remains WiFi-only and was disabled for the validated AWS/LTE configuration.

LTE-001 is parked as of 2026-08-09. Its validated WiFi/LTE baseline remains
supported, but the open extended soak, weak-signal, SIM-variation and repeated
failover qualification is not part of the active work order. FW-SEC-001 was
formally closed on the same date at its currently validated security baseline;
future firmware feature and security work is concentrated on the ESP32-C6 line.

## Firmware structure

The repository contains shared telemetry, CAN decoding, configuration, readiness,
MQTT topics, AWS IoT and GPS components under `firmware/common` and
`firmware/shared-libs`.

PlatformIO currently exposes these environments:

- `esp32dev`
- `esp32dev-aws`
- `lilygo-t-a7670`
- `T-A7670X-AWS`
- `nanoesp32c6-n16` — unified 16 MB C6 build with runtime-optional AWS;
- `xiao-esp32c6` — unified 4 MB C6 build with runtime-optional AWS.

C6-ENV-001 prepared this two-environment model after C6-SVC-001. Both C6 builds
include LittleFS and AWS IoT but remain local when `/aws` credentials are absent.
The repository gate can be completed without altering the deployed N16 and two
XIAO units; physical no-credential acceptance waits for a spare board or the next
delivery.

C6-001 closed on 2026-08-06 as a bounded pilot qualification. One shared C6 source
line and board-specific PlatformIO profiles provide two passive CAN inputs plus
optional GPS. The Muse Lab nanoESP32-C6-N16 is the recommended dual-CAN WiFi pilot:
it received both Pioneer CAN buses simultaneously, retained independent decoder
profiles and zero receive errors, and later delivered live AWS/portal telemetry.
The XIAO 4 MB profile compiled, flashed and passed GPS/startup checks but did not
receive the same vehicle dual-CAN/AWS qualification. C6-PH-001 completed the
protected setup/fallback AP, authenticated WebUI, WiFi/CAN/GPS/AWS diagnostics,
backup/restore, factory reset, shared local OTA core and cooperative runtime
reconnect. N16 base/AWS and WROOM regression builds pass. A physical N16 run on
2026-08-07 retained WiFi/AWS credentials, received both vehicle CAN buses with
zero errors, acquired a GPS fix and continued AWS publication. Protected fallback,
first setup, authenticated WebUI, secret-free backup/restore, successful local OTA
and invalid-image recovery also passed physically. A subsequent vehicle run
confirmed automatic hotspot/AWS return with fresh GPS telemetry. XIAO then passed
station/fallback WiFi, authenticated WebUI, GPS and physical administrator-password
recovery while preserving configuration. All C6, WROOM and LilyGO base/AWS builds
and 25 focused security tests passed. Extended soak and XIAO vehicle Dual-CAN/AWS
equivalence remain non-blocking follow-up evidence. Neither board is yet a generally
approved production module.

WIFI-001 now has a C6-only repository implementation for preferred Home-WiFi and
a second/mobile hotspot profile. The cooperative policy, authenticated WebUI,
serial configuration, secret-safe backup and diagnostics compile from the same
source for N16 and XIAO; 107 repository tests and all four C6 base/AWS builds pass.
The slice adds 5,222 bytes and leaves XIAO-AWS at 75.6% application flash. On
2026-08-08 XIAO physically passed Home/mobile fallback and automatic return while
GPS and both CAN loops continued. The test exposed and closed a stale
`WL_CONNECTED` with zero-IP edge case. On 2026-08-08 the N16-AWS image was
installed by OTA: it used the mobile hotspot outside Home coverage, continued
publishing, then automatically returned to Home WiFi on entering the garage and
updated its Home-network address in the portal. A USB-observed N16 road run then
captured Home loss, bounded fallback to Mobile, AWS reconnect, periodic Home
detection and automatic return. Both CAN counters advanced with zero controller
errors, live BMS data continued and GPS obtained a valid fix across the run. The
final controlled test disabled the only reachable hotspot: N16 started its
protected fallback AP after bounded retries while CAN/GPS continued, then recovered
to Mobile, AWS publication and automatically stopped the AP after the hotspot was
restored. WIFI-001 hardware and repository qualification is complete. The XIAO was then
explicitly erased, re-provisioned with the current 4 MB partition layout and an
empty valid LittleFS image, and verified in its clean protected-AP state for a
separate onboarding exercise.

The later REV5 N16 correction restores unconditional Home priority when its SSID
is visible, avoiding retention of a strong Mobile-hotspot WLAN whose cellular
uplink is unavailable. A real drive passed Mobile-to-Home return, AWS reconnect,
ABRP HTTP 200, error-free Dual-CAN and valid GPS; the focused 131-test suite and
both unified C6 builds pass.

REV6 adds one persistent, default-enabled GPS control across C6, WROOM and LilyGO.
Authenticated Configuration and Wizard surfaces offer it only after receiver
detection, while retaining the control when disabled. The C6-N16 OTA build passed
physical disable/re-enable acceptance on 2026-08-20, including `GPS_DISABLED`
runtime diagnostics and configuration export/import coverage. All four maintained
production build targets and the focused source contracts pass; the 4 MB WROOM
AWS image remains within its existing OTA application partition with minimal
remaining margin.

REV7 closes the remaining CAN receive-only firmware inconsistency: LilyGO now
uses `TWAI_MODE_LISTEN_ONLY`, matching C6 and WROOM. A focused repository contract
guards all maintained targets against normal-mode regression and against adding
an application `twai_transmit` call. The accompanying hardware recommendation
keeps each transceiver TXD recessive and disconnected from ESP CAN_TX unless an
explicit, normally open service jumper is deliberately enabled.

C6-SVC-001 completed on 2026-08-11. The shared C6 line now includes runtime-
selectable asynchronous ABRP and the authenticated seven-step local onboarding
wizard in the same AWS-capable image. A freshly built N16-AWS image was installed
through local OTA with configuration retained; the maintainer validated the local
wizard, status and successful ABRP HTTP path on the running device. Garage
conditions produced `GPS_DETECTED` without `GPS_FIX`, and the ABRP payload safely
omitted stale/unavailable coordinates. All four C6 environments, both WROOM
regression environments and 114 repository tests pass. The final XIAO-AWS OTA
binary uses 80.85% of its application slot, below the strict 85% gate; it was not
flashed and remains a compatibility target rather than an N16-equivalent hardware
qualification.

On 2026-08-09 the standard XIAO base/AWS profiles were corrected from an
unintended external-U.FL selection to the onboard ceramic antenna used by the
deployed modules. External U.FL selection remains an explicit per-build option
for hardware with a connected 2.4 GHz antenna. The N16 profiles are unaffected.

On 2026-08-06 controlled lower-SOC charging confirmed Pioneer Standard-CAN pack
current at 0.3 A per raw unit, pack voltage, derived power and stable plug/charge
state. The shared decoder now applies bounded plausibility gates. Common AWS BMS
topics, C6 WiFi/AWS build profiles and portal live rendering are implemented and
compile/contract tested in the repository. The later N16 road run physically
validated WiFi/TLS publication and live state ingestion.

Three subsequent flat-road dual-CAN captures confirmed the same current scale and
sign during traction and regeneration. Negative pack current is discharge;
positive pack current is charging or regeneration. Light braking increased
observed electrical regeneration from about 4.5 kW on pedal release to about
7.8 kW. Firmware now publishes explicit battery- and vehicle-sign power values
plus regeneration/discharge states, and the repository portal renders the
vehicle convention. Deployment of these additions remains open.

The N16 qualification device was subsequently flashed with the AWS profile and
received a unique per-device AWS IoT Thing/certificate for vehicle `pioneer`.
LittleFS upload passed and firmware loaded the credentials. At that checkpoint
WiFi was not yet configured, so no TLS or publication evidence was claimed.

A subsequent approximately 12.7-minute home drive then physically validated the
N16 WiFi/AWS path through live state ingestion: both CAN channels remained
error-free, AWS received the new BMS and energy-flow suffixes, and the device
remained online. The run exposed a valid approximately 20.9 kW discharge peak
above the original 15 kW symmetric filter. The decoder now uses a 25 kW discharge
and 12 kW charge/regeneration boundary; the corrected AWS image was reflashed and
reconnected with credentials and WiFi preserved. Hosted static-portal deployment
and extended coexistence/soak remain open.

The standalone GPS test firmware and its PlatformIO environment have been removed.
Pre-AWS environments are no longer intended as separate firmware generations but
remain as legacy regression paths. The target is one maintained firmware line per
board, with AWS IoT and optional GPS treated as configurable capabilities. The
remaining environment simplification is still planned.

## Portal and AWS backend

AUTH-PERSIST-001 adds an unchecked `Angemeldet bleiben` option to the repository
portal. The existing session-only PKCE path remains the default. An opted-in
trusted device persists only its refresh token and a maximum 30-day local expiry,
renews the one-hour access token through Cognito and clears both stores on logout
or permanent refresh rejection. Hosted desktop and smartphone close/reopen,
default-session regression and explicit logout acceptance passed on 2026-08-14.

NTF-001 has an additive notification pilot stack with separate preferences,
charging-session state and expiring event storage, an isolated IoT/Lambda path,
a JWT-protected preference API and filtered SNS email delivery. On 2026-08-07 a
physical `pioneer` charge from 58% across a temporary 60% target produced exactly
one stored event and one received email containing SOC and `vehicleId`; the target
was restored to 80%. SMS remains disabled because the AWS account does not yet
have End User Messaging SMS service access. The repository portal now contains a
first authenticated, per-vehicle settings UI for notification activation, target
SOC and email delivery. The hosted production portal successfully loaded the
stored `pioneer` settings and persisted several changed SOC targets after its
endpoint and exact CORS origin were corrected. The bounded email/portal pilot is
complete; SMS remains deferred.

SMS-001 started on 2026-08-24 with an analysis and cost gate. The account upgrade
subsequently activated End User Messaging SMS in the `eu-north-1` sandbox with an
enforced/max USD 1 text-message limit. A deletion-protected account-default
Protect configuration blocks every AWS-reported SMS country except CH and is
associated with the fixed `mot-dev-sms` configuration set. AWS provisioned the
deletion-protected transactional `MOT`/CH sender at zero monthly lease cost but
reports it as unregistered. A USD 0.60 spend alarm and dedicated operations topic
exist with independently confirmed maintainer and MOT support subscriptions. A
controlled alarm-state test reached `ALARM` and returned to `OK` without any SMS
send or SMS spend; the maintainer confirmed receipt at both alarm destinations.
No SMS destination, admin approval, application enablement or delivery is claimed.
The dormant legacy SNS phone-publish branch remains unacceptable
without the remaining gates. The current AWS list price is USD 0.05124 per Swiss
message part and the initial implementation estimate remains 6.5–12 engineering
days.

SMS-001.C is deployed as a separate administrator boundary. The encrypted
pay-per-request approval table uses `vehicleId + userSub` and stores only a SHA-256
destination fingerprint; its separate audit table retains bounded records for 90
days. A dedicated role trusted only by the declared maintainer has exact item-level
actions on the required tables and is not exposed to either notification Lambda.
The reviewed minimal Change Set added only the two tables and role, with no
modification, replacement or deletion. Both tables are active, TTL-enabled and
empty. Role assumption passed and an unauthorized CLI probe created no record.

NTF-002 extends that stack with a default-off charging-stop email and an
independent per-user/per-vehicle stop SOC target. A fresh charging `true → false`
edge while still plugged creates one durable 60-second SQS validation; restart,
unplug, target attainment, stale state and duplicate session events suppress
delivery. The reviewed additive Change Set reached `UPDATE_COMPLETE`, with an
encrypted queue, DLQ and enabled Lambda mapping and no replacement of existing
tables, topic, rules or APIs. Live Preference API read-back returned existing
settings unchanged plus the new default-off fields; an invalid delayed probe
correctly delivered nothing. After the portal upload and owner opt-in, a brief
real startup charge/stop at 89% against a 100% target
produced exactly one stored event and one received email. The resulting in-place
hardening now requires 45 seconds of continuously cloud-observed charging before
arming, resets on false and permits at most one Ladestopp delivery per user,
vehicle and plugged session. A final controlled session charged for longer than
45 seconds, stopped at 91% against the independent 100% target and remained
plugged; exactly one delayed event and one received email followed after 60
seconds, with an empty queue and no Lambda error. The NTF-002 email scope is
complete. AWS SMS service access is still unavailable. An authenticated
2026-08-24 console check showed that the account remains on the AWS Free account
plan; the earlier billable-status assumption was incorrect. SMS activation
remains a separate work package.

Implemented in the repository under the consolidated `build/dashboard/current/`
portal source tree:

- static portal/dashboard;
- Cognito Authorization Code flow with PKCE;
- API Gateway JWT protection for vehicle REST routes;
- authenticated WebSocket connection;
- IoT Rule ingestion into DynamoDB;
- REST snapshots and live telemetry fan-out;
- per-device AWS IoT credentials loaded from LittleFS;
- shared AWS IoT firmware transport for both boards.
- HIS-001 pilot infrastructure for bounded SOC, charging, plugged and speed history,
  including TTL, authorized API and portal charts. The AWS development stack has
  SOC/charging and Speed enabled for the controlled `pioneer` and `xrpioneer`
  identities. A repository update changes Speed from a 15-minute snapshot to
  one-minute moving samples, suppresses repeated standstill zeroes, writes a
  journey-end zero immediately and averages Speed at API resolution. Signed power
  now uses the same active-minute aggregation, and the portal closes Speed/power
  reception gaps at zero instead of drawing diagonal phantom values. The backend
  refinement is deployed and read back. The static portal package was uploaded on
  2026-08-09 and accepted on smartphone and desktop. GPS remains live-only.

On 2026-08-11 the controlled AWS stack also received changed-odometer history and
a bounded 30-day personal range forecast. The in-place update reached
`UPDATE_COMPLETE`; both updated Lambdas were active, Health returned 200, History
remained JWT-protected by 401 and the daily-write alarm remained `OK` at 2,100.
The matching shared `/dashboard/` and `/motbeta/` static source is repository-ready
but its hosted upload and live journey accumulation evidence remain open.

The hosted portal now uses a charging-first smartphone information hierarchy:
vehicle selection and compact connection indicators, charging state/power, SOC
and range, Speed, total mileage, location, detailed connectivity, engineering
cards, History, notifications, technical status and finally vehicle branding.
The same URL selects this layout responsively; desktop retains its established
dashboard layout. Plugged-but-not-charging is rendered consistently as
`Eingesteckt`, independent of telemetry arrival order.

The legacy Node-RED forwarder identity `xrpioneer` is provisioned with a dedicated
publish-only AWS IoT certificate, assigned to its controlled beta user and enabled
for the same bounded History service. On 2026-08-05 its unstable second MQTT
subscriber was replaced with exact allowlisted `ioBroker in` state subscriptions;
successive AWS reads confirmed continuously changing SOC, Speed and power values.
The two-identity daily write alarm remains 2,100.

Implemented and validated in the controlled AWS development stack:

- server-side user-to-vehicle authorization for REST and WebSocket;
- atomic, expiring single-use vehicle claim flow;
- controlled administrator claim issuance;
- hosted Cognito login/logout and per-user vehicle isolation at `/dashboard/` and
  the retained `/motbeta/` fallback;
- exact HTTPS CORS for the canonical `www` portal origin.

Not implemented:

- ownership transfer and recovery;
- automated device certificate provisioning or rotation;
- cloud-managed OTA.
- public account self-registration.

HIS-001 was deployed on 2026-08-04 after measuring 1,761,194 ingest invocations
across 119 active hourly datapoints in the preceding week; steady active plateaus
were near 17,400/hour. The fail-closed deployment and subsequent one-vehicle core
activation both reached `UPDATE_COMPLETE`. The history table still had zero rows
because `pioneer` had not published after activation. Authenticated History,
live-path regression, motion enablement and the hosted static deployment have
since passed. The first moving-road observation and cost/TTL evidence remain open.
Cost Explorer access is not granted to the maintainer IAM user.

Authentication, assignment enforcement and controlled claiming now exist in the
development AWS account and hosted pilot portal. Two controlled users passed
exclusive-list, symmetric guessed-ID, live revoke/restore, expired-connection and
hosted role-separation tests. Public self-registration, lifecycle recovery and the
remaining release/security gates are separate follow-up work.

## Vehicle integration

The implemented firmware receives telemetry passively and does not control vehicle
behaviour. The current decoder and wiring are centered on the presently supported
Microlino CAN connection. Extending support to other vehicle models requires both
decoder work and a hardware decision for standard CAN access.

Known candidate paths were:

- rewire the current module from pins 1 and 9 to standard CAN;
- add another CAN interface/module;
- evaluate an ESP32-C6 generation design for the affected hardware variant.

C6-001 selected the nanoESP32-C6-N16 plus two external transceivers as the bounded
dual-CAN WiFi pilot path. Pilot duplication must retain the recorded GPIO mapping,
USB power, per-device credentials and one-active-publisher-per-vehicle rule.
C6-PH-001 subsequently completed authenticated local administration, protected
setup/fallback AP, backup/reset, local OTA failure recovery and cooperative WiFi
reconnect. Extended soak, signed fleet rollback and production wiring/enclosure
approval remain deferred rather than implied by that result.

## Validation status

Portal authorization and ONB-001.B2 have local, deployed-stack and hosted browser
evidence dated 2026-08-03. A previously unassigned no-GPS WROOM was erased,
provisioned with a unique AWS identity, claimed as `beta-02` by an existing user
and validated through the hosted portal. WROOM local security and AWS operation
were physically checked. On 2026-08-03 the LilyGO AWS build was hardened, flashed
without erasing its device identity, connected through LTE/TLS with WiFi absent and
delivered live CAN/GPS telemetry to the portal. REL-001 repository tests, firmware
compile gates, Git review gates and hosted acceptance are recorded in the release
validation evidence.

## Documentation status

DOC-001 completed a static, source-based documentation baseline on 2026-08-02.
The `v1.0.0-rc.1` consolidation removes superseded README, SPR, manifest, patch and
hotfix packages from the current working tree after mapping current owners. Git
history retains the removed records. Current navigation, canonical topic ownership,
beta/support guidance and exact release evidence remain visible without an in-tree
historical archive.

This documentation completion is not runtime evidence. Builds, hardware, deployed
AWS state, screenshots and beta release readiness remain to be validated.

## Security and local credentials

Local AWS IoT credential directories exist and are ignored by Git. Only `.gitkeep`
files are tracked. Ignore rules reduce accidental commits but do not provide
encryption, rotation or access control. Credential contents and deployed AWS
resources were not inspected during the takeover audit.

## Related documents

- [PROJECT_HANDOVER.md](PROJECT_HANDOVER.md)
- [WORK_ORDER.md](WORK_ORDER.md)
- [ENGINEERING_BACKLOG.md](ENGINEERING_BACKLOG.md)
- [SELF_REVIEW.md](SELF_REVIEW.md)
- [v1.0.0-rc.1 consolidation sprint](../project/sprints/V1.0.0-RC.1.md)
