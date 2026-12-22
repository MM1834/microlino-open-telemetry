# Work Order

**Project:** Microlino Open Telemetry (MOT)

**Status:** Active

**Audience:** Maintainer and contributor

**Governance Version:** 1.0

**Last reviewed:** 2026-12-15

## High priority

### IP / AWS fix — REV81

**PROD scope accepted:** [IP-AWS-001 — IP / AWS fix](../project/sprints/IP-AWS-001.md).
The maintainer confirmed startup recovery and the WiFi transition on a stable
network. Keep any recorder integration and qualification separate from PROD.

### Remaining MOT N16 firmware work after REV78

**Scope agreed on 2026-11-30.** Qualify both changes on B.025. REV78
delivered the Runtime Diagnostics copy button as a separate increment.

1. **ABRP TLS heap stability.** Reproduce the reported failure with AWS and
   ABRP enabled, and measure free heap and the largest free block before
   and after repeated sends. Exercise normal sends, a failed send and
   recovery with the production BLE configuration active. Accept once ABRP
   sends recover and succeed, heap measurements show no sustained loss,
   and AWS telemetry and the paired MOT Display recover or remain available.
   Keep TLS certificate verification enabled.
2. **Decoded CAN telemetry in the local WebUI.** Add an authenticated,
   read-only diagnostic view and JSON endpoint. Show each channel's active
   profile, decoded values and units, source, validity and sample age.
   Include pack voltage/current, signed power, plugged and charging where
   provided by the Standard-CAN profile, and SOC and speed where provided
   by Display-CAN. Distinguish direct values, derived values and fallback
   sources so a Display-CAN fallback is visible as such. Verify V1 plus
   Display-CAN on Pioneer during plug and charge transitions, verify V2
   with a representative trace or vehicle and check that stale, missing
   and valid zero values are distinguishable.

### Build isolated portal-authorized remote OTA

**Completed controlled-reference sprint:** [REMOTE-OTA-001 — Portal-authorized adapter and
display updates](../project/sprints/REMOTE-OTA-001.md).

**Objective:** Let one controlled N16 adapter download a signed immutable release
for its own inactive slot or relay a separately downloaded compatible image to
its bonded 1.85C display. The adapter firmware must no longer embed the display
application.

**Current status:** PRE6 physically passes release-signature enforcement on
B.025. PRE13 passes inactive-slot writing plus complete post-write flash
readback. PRE12 had correctly exposed an
interrupted transfer after 243,147 bytes; PRE13 adds bounded retry and prioritizes
OTA status ahead of the expanded productive telemetry/backfill work. The exact
PRE8 image matched both the device-side readback and an independent ROM full-slot
comparison. PRE14 now also passes controlled activation: a durable activation
record survives the reboot, ESP-IDF keeps the new image pending, and the image
is marked valid only after reconnecting to AWS. Job
`mot-remote-ota-f0be29cbfd26427f8c18` completed as `SUCCEEDED` /
`activated_boot_confirmed` with the exact PRE14 identity. Independent ROM
verification of active `app1` matched SHA-256
`eb28c075bd488fc5300467ffdd333302370694905505ec0c2aaa575b07149d24`, and a
subsequent reboot retained PRE14. Job creation is disabled. The isolated stack owns a
non-exportable KMS P-256 key; its Lambda signs
the canonical exact release binding and the adapter verifies with its embedded
public key before download. A valid signed PRE4 job completed download/digest
verification. A one-byte-mutated signature was rejected by PRE6 before download
and reached terminal `FAILED` / `signature_verification_failed`. Job creation is
disabled again. The experimental adapter contains no embedded display bundle.
PRE16 now passes forced failed-validation rollback: the pending image marked
itself invalid, the bootloader returned to the prior slot and AWS recorded
`FAILED` / `boot_rollback_detected`. USB application recovery then restored
PRE14 with WLAN, AWS credentials, vehicle identity and NVS retained. The
isolated stack also now has a deployed Cognito/OWNER/exact-vehicle/exact-Thing
portal boundary and an automatic final IoT-status reconciler. Negative live
tests reject missing/invalid token, wrong owner, vehicle or Thing, missing
confirmation and expired prepared release without creating a job. The audit
table contains matching PRE14 success and PRE16 rollback failure details.
PRE17 also passes a physical transfer/write interruption: B.025 restarted after
262,598 staged bytes, retried from a freshly erased slot and completed the exact
PRE14 target. PRE19 observed the new target and pending-verify boot states, but
PRE20 explicitly ended with `confirmation_interruption_not_observed`; therefore
the pre-confirmation interruption gate remains open and is not represented as a
pass. Application-only recovery restored exact PRE14 with configuration and
credentials retained. The isolated stack is `UPDATE_COMPLETE`, job creation is
disabled, its Lambda alarm is `OK`, and no remote-OTA job is active or scheduled.
PRE24 now also passes the physical pending-confirmation interruption itself: an
external serial watcher detected PENDING_VERIFY and asserted RTS before stable
AWS confirmation; the exact PRE24 image booted again and its job succeeded.
PRE29 closes the remaining audit defect. The watcher again detected
PENDING_VERIFY and asserted RTS; the second boot reported `SUCCEEDED` /
`activated_boot_confirmed_after_interruption` for job
`mot-remote-ota-79fdc3defe99ebb1e89e`. The physical confirmation-interruption
case and its device/AWS classification therefore agree. The broader combined
interruption gate remains open only for the controlled network-loss cases.
B.025 was restored to exact PRE14 afterward.
PRE30 then fixed a Jobs-response race exposed on an iPhone hotspot by servicing
`start-next/accepted` within the request window; a non-writing probe completed
as `manifest_probe_valid`. PRE31 passes the controlled network-loss case. Its
first transfer stopped after 1,235,398 bytes and remained deferred without
activation while the hotspot was off. After reconnection it initialized a fresh
transfer, verified all 2,022,112 PRE14 bytes and completed job
`mot-remote-ota-5c10da30f93b559ba032` as `SUCCEEDED` /
`activated_boot_confirmed`. The controlled adapter network-loss gate is closed.
PRE32 now binds chip, flash size and predecessor into signed schema V2. Five
live control-plane cases rejected wrong target, board, chip, flash size and
partition schema without creating a job. The one device-side case rejected a
validly signed wrong predecessor as `FAILED` / `predecessor_mismatch` before
download. Exact PRE14 was restored on B.025 and the isolated job gate is closed.
The default-disabled portal-management candidate is repository-complete. It adds
owner-authorized prepared-release and audit-history reads plus a separate
Software-Updates page with exact release presentation, explicit confirmation
and a server-controlled start gate. The replacement-free AWS Change Set is
deployed. OWNER catalog/history reads passed with one release and 20 bounded
audit entries; a confirmed start was rejected 409 by the closed gate, and the
alarm is `OK`. The candidate enables the link only under `/motbeta/`; the
maintainer uploaded it and confirmed the management page plus audit history in
the authenticated browser. `/dashboard/` and job creation stay disabled. The
closed-gate browser interaction check is the last step before a bounded B.025
pilot window. The downloaded display relay status is detailed below. The
canonical production firmware path is unchanged and later reconciliation with
intervening fixes remains mandatory.
PRE33 now implements the first downloaded-display relay slice in a separate
build: exact display hardware/predecessor validation, authenticated staging into
LittleFS, atomic verified-file publication, dynamic encrypted BLE-v2 serving
and completion only after the display reports the requested running identity.
The candidate contains no embedded display image, is installed on B.025 and
builds with 21 focused contracts passing. Display-side KMS release verification is now implemented in
the separate PRE43 receiver. Its compact signed manifest stays below the
accepted BLE PDU boundary and is checked before flash opening; the complete
artifact is checked again before activation. Physical job
`mot-remote-ota-4df9988459dd582a1657` passed PRE43-to-PRE44 on the 1.85C:
1,597,792 signed bytes transferred, both complete hashes passed, PRE44 booted
and the bonded characteristic path returned. The BLE transfer took tens of
minutes and becomes a fallback; the next data transport is a temporary private
adapter-to-display WiFi channel controlled over bonded BLE, with no direct
display portal access. First correct the observed audit defect: AWS reported
`FAILED` / `display_stage_commit_failed` despite the usable staged file and
successful display activation. Then exercise display interruption cases.
PRE45 now verifies the durable committed destination instead of trusting only
the filesystem rename return and adds the private channel in separate builds.
An encrypted bonded-BLE record carries random 15-minute AP credentials and a
one-session token; HTTP serves only the exact staged file. The display still
validates the KMS signature and both complete hashes before activation and uses
BLE when no valid WiFi grant exists. The physical B.025-to-1.85C run transferred
and activated exact signed PRE46 successfully in seconds and restored bonded
telemetry. Its AWS job nevertheless ended `FAILED` / `predecessor_mismatch`
after an adapter maintenance reboot: the display was already on the target, so
the old predecessor check misclassified recovery. The adapter now releases its
private AP/cloud pause when the peer reconnects and treats an exact already
running target as idempotent success only after normal signed-job validation.
Build and 12 focused contracts pass. Job
`mot-remote-ota-ec9ebe429da8bdd0af20` now also passes the first physical display
interruption/retry: the interrupted target slot did not displace PRE47, and the
next complete 2,215,392-byte private-WiFi transfer booted exact PRE48. AWS agrees
with `SUCCEEDED` / `display_booted_reported_target_version`; job creation is
disabled again.
The 1.85C transport work package is closed without an OTA-only micro-firmware.
S3 Long followed with its own signed hardware contract, build/memory checks and
physical interruption acceptance.
The Long normal-transfer and warm-restart slice now passes. PRE3 and PRE5
showed that firmware activation and BLE recovery were healthy while the lit
AXS15231B remained black. The accepted receiver therefore starts OTA
automatically at the ten-second hold threshold, and PRE6 resets the controller
over initialized QSPI before sleep-out/display-on. B.025 transferred all
2,107,328 bytes, exact PRE6 booted, BLE/cloud/telemetry returned, AWS job
`mot-remote-ota-dc404f63c5a7715eeea7` ended `SUCCEEDED`, and the maintainer
confirmed that the panel recovered without a power cycle. The separate Long
interruption/retry gate now also passes. The S3-specific first-block deadlock
was reproduced at exactly 4,080 bytes and corrected by availability-driven
1,024-byte reads. A
physical power cut at 33% retained the exact predecessor and a clean retry
booted exact PRE8. AWS job `mot-remote-ota-49ecd94278cd11f917c9` records
`SUCCEEDED` / `display_booted_reported_target_version`; job creation is again
disabled. DualEye transport qualification is deliberately deferred. The
repository side of the administrator/user portal-management boundary is
implemented and passes focused contracts. The closed-gate `/motbeta/`
interaction check and explicitly confirmed B.025 portal probe both pass. The
probe job `mot-remote-ota-529f472dbd960ae2e06a` completed
`SUCCEEDED` / `manifest_probe_valid` against exact PRE45 without download,
writing or reboot. A pagination defect found during final audit ingestion is
fixed and deployed; portal audit and IoT Jobs now agree. The gate is again
`false`. Controlled reconciliation with the productive firmware path is next.
Canary and rollout approval remain later gates.

The controlled reconciliation now also passes. A separate REV62 integrated
B.025/S3-Long environment builds without an embedded display image while
retaining the current productive feature sources. Exact RC1 was started in
`/motbeta/`, and job `mot-remote-ota-b8f710e5ef7c204af463` completed
`SUCCEEDED` / `activated_boot_confirmed`; live AWS state reports RC1 and
unchanged display PRE8. The portal's target-specific button and local ten-second
display-start instruction are hosted and byte-verified. The single-unit
REMOTE-OTA-001 implementation/integration package is complete. Explicit
production profiles now promote that implementation as adapter REV63, 1.85C
0.5.0 and S3 Long 1.0.0. Their exact private artifacts are uploaded and REV63
is prepared for B.025 with the AWS start gate still closed. The scoped
production-portal delta is ready for maintainer upload; FileZilla remains a
maintainer-only operation. The maintainer uploaded it on 2026-11-05 and observed
the function from at least two MOT accounts. Complete hosted verification is
temporarily pending during a reported DDoS incident at the web host; the AWS
start gate remains closed. Canary expansion, automatic pause behavior and fleet
rollout approval remain separate gates.

The subsequent B.001 production exercise also passes adapter activation: portal
job `mot-remote-ota-0338709ce0085f812a32` installed exact generic multi-display
REV65 and ended `SUCCEEDED` / `activated_boot_confirmed`. The gate is closed,
the used adapter release is superseded, and no job remains active. Live state
identified a paired S3 Long 1.0.0. Job
`mot-remote-ota-ef18a44b3a1e645cc2bf` then completed the exact encrypted 1.0.1
display update with `SUCCEEDED` / `display_booted_reported_target_version`.
Retained state reports 1.0.1; the used release is superseded, the gate is closed
and no job remains active. Adapter LED blinking remains limited to its artifact
download phase and is inactive while the display shows transfer progress.
S3 Long 1.0.2 additionally builds with a progress bar below its percentage and
status text. The exact private artifact is prepared as `READY` from 1.0.1, but
the maintainer deferred the physical visual acceptance. No job was created and
the administrative gate is closed until that later test.

### Add a compatible MOT Display position page

**Active firmware task:** [DISPLAY-POSITION-001 — Position and elevation on MOT
Display](../project/sprints/DISPLAY-POSITION-001.md).

**Objective:** Add current altitude, journey ascent/descent and fresh local GNSS
coordinates to all maintained display layouts without changing the existing
5 Hz telemetry or driving records.

**Current status:** The additive 20-byte `LocationV1` contract and capability
boundary are defined. Adapter publication, common display reception and physical
layout/build acceptance are in progress. Existing altitude consumers and older
adapter/display pairs remain compatible.

### Promote the physically accepted display BLE OTA candidate

**Release-ready adapter/display task:** [DISPLAY-BLE-OTA-001 — Display-initiated local
update](../project/sprints/DISPLAY-BLE-OTA-001.md).

**Objective:** Preserve the accepted faster additive transport and decide its
public WebFlash/product release promotion independently of the transport test.

**Current status:** Physical transport acceptance is complete. PRE39-to-PRE40
proved interrupted-transfer rollback and the v1 fallback. PRE41-to-PRE42 then
selected v2 with a 224-byte data payload in each 236-byte encrypted record and
MTU 517, transferred 1,545,888 bytes in about five minutes, passed record CRC and
complete ESP-image SHA-256 validation, activated the inactive slot and rebooted.
The display restored normal bonded telemetry and the maintainer confirmed PRE42
locally. REV60 is hash-verified in both B.025 slots, embeds the byte-identical
PRE42 target and retains AWS, TPMS and pairing state. Eleven focused contracts
and both firmware builds pass. Public WebFlash activation and the production
label are separate release decisions rather than OTA transport blockers.
The product build integration is complete: the display default selects PRE42,
and canonical `nanoesp32c6-n16` selects REV60 with the generated PRE42 bundle.
Both build, their standalone/embedded display images compare byte-identically,
and 12 OTA plus 21 TPMS contracts pass. Device flashing and public WebFlash
catalog activation remain separately approved release operations.

**Release operation update:** REV61 and stable
`MOT-DISPLAY-1.85-0.4.1` are now active in the private WebFlash catalog through
replacement-free Change Set
`webflash-rev61-display-185-0-4-1-20261030`. Artifact read-back, stack and Lambda
health checks pass; unrelated catalog slots were preserved. Exact-release
grants were not migrated. Renew the N16 grant, WebFlash B.025 to REV61 and then
exercise PRE42-to-stable local display OTA as the final physical acceptance
sequence.

### Qualify the assignment-gated TPMS production candidate

**Active firmware task:** C6 REV56 TPMS production promotion.

**Objective:** Keep both physically decoded BLE TPMS formats in the canonical
N16 production profile without automatic discovery, assignment or boot values.
Only explicitly assigned identities may reach Display, AWS or local MQTT.

**Current status:** Repository promotion complete. The second-family `138 kPa`
value was independently confirmed as `1.38 bar`, validating decoder and
conversion. REV56 includes the guarded receiver in `nanoesp32c6-n16`; 21 focused
tests plus canonical and B.025 builds pass at 24.3% RAM and 66.3% application
flash. B.025 now runs the canonical image with all assignments retained and AWS
healthy.
Mounted-wheel driving, long-term battery evidence, accessory mechanics and public
WebFlash activation remain separate acceptance steps.

### Add passive Pioneer ECU software versions to the next C6 firmware

**Planned firmware task:** `ECU-SW-001` in the engineering backlog.

**Objective:** Expose the already broadcast VCU, IPC and BDU software versions
without issuing any CAN request. The implementation must retain source bus,
identifier and raw payload, distinguish confirmed VCU evidence from IPC/BDU
candidates, and remain additive to the existing telemetry contract.

**Current status:** Repository implementation is complete for adapter decoder,
local UI, AWS and local-MQTT envelopes, responsive dashboard home page and the
additive encrypted BLE/display screen. B.025 physically confirmed VCU `7.23.1885` byte-identically
on Standard-CAN `0x700` and Display-CAN `0x606`. Display-CAN also repeatedly
carried the IPC `1.3.0` candidate on `0x604` and the BDU `1.1.0` candidate on
`0x0AC`. REV49 and MOT Display 1.2.0-RC9 builds pass; physical end-to-end
acceptance and deployment remain open. The
external `0x105` temperature candidate is explicitly excluded because a repeated
powered-vehicle capture saw zero such frames among more than 28,000 valid CAN1
frames.

**MOT Lite follow-up:** REV14 is repository-complete for the confirmed V1 VCU
subset. The original WiCAN now receives Standard-CAN `0x700` in listen-only
mode, reuses the shared Pioneer decoder and exposes the version locally and in
the retained cloud envelope. It does not add Display-CAN, MOT Display, IPC/BDU
candidate or temperature support. The OTA image builds at 74.1% flash and 13.1%
static RAM with 29 focused tests passing. Install it by authenticated local OTA,
then confirm `0x700` diagnostics and `vehicle/vcu_software_version` in AWS.

### Relay ml-pilot-027 SOC from AWS to ABRP

**Completed special sprint:** [AWS-ABRP-001 — vehicle-scoped AWS-to-ABRP SOC
bridge](../project/sprints/AWS-ABRP-001.md)

**Objective:** Send only fresh canonical SOC for `ml-pilot-027` from the
existing AWS VehicleState table to that vehicle's ABRP account without firmware
changes, shared-ingestion changes or effects on another vehicle.

**Current status:** The isolated stack is deployed and its schedule is enabled.
The corrected first send selected fresh `display/soc=39`, received ABRP HTTP 200
and stored its success checkpoint without exposing credentials. ABRP-side visual
confirmation passed. The maintainer authorized activation; the once-per-minute
rule is enabled and three scheduled invocations completed without errors. The
checkpoint advanced to fresh `display/soc=40` with HTTP 200. Extended observation
and the explicit direct-ABRP-disabled operating assumption remain ongoing.
The accepted follow-up also relays fresh authoritative plugged/charging state as
ABRP v2 `chargingState`. Its controlled live test sent SOC 41 plus
`CHARGING_UNKNOWN` with HTTP 200; firmware and shared ingestion remain unchanged.
ABRP visibly presented the charging case after the bridge also included fresh
signed vehicle power (`-2216 W` in the acceptance point). The maintainer accepted
active charging; plugged-idle and unplugged transitions remain field observation.
Following the owner's decision to leave the adapter inactive after a VCU
incident, the stack now runs in a separately flagged manual-SOC mode for this
vehicle. Only its active Cognito OWNER can write the value; a feature-gated
desktop/mobile menu opens a persistent form for repeated readings, and
transmission expires after 24 hours. The backend is deployed and fails closed
before the first entry. The maintainer uploaded and accepted the feature-gated
desktop/smartphone menu, persistent repeated-entry page and resulting ABRP
transfer. The special sprint is complete.

**2026-12-15 follow-up:** The retained `ml-pilot-027` deployment is disabled
(`EnableSchedule=false`, `EnableManualSocEntry=false`, EventBridge
`DISABLED`). The separate automatic `pioneer` stack for the confirmed OWNER
`news@muehlberg.ch` is now deployed and active. Its dedicated secret passed the
contract check, the direct adapter sender is disabled, and a controlled fresh
send delivered SOC 100, `PLUGGED_IN` and 64 W with ABRP HTTP 200. The stack and
one-minute EventBridge rule are healthy and enabled. Visible Pioneer reception
in ABRP from the MOT Portal/AWS path is maintainer-confirmed, closing the
end-to-end acceptance.

### Add MOT Display vehicle and 12-V board-network data

**Active adapter/display sprint:** [DISPLAY-VEHICLE-12V-001 — tyre pressure and
12-V board-network pages](../project/sprints/DISPLAY-VEHICLE-12V-001.md)

**Objective:** Add a compatibility-safe encrypted adapter record and local
display presentation for four wheel pressures plus current and bounded historic
12-V board-network voltage, without making AWS necessary.

**Current status:** The additive record, BM2/BM6 voltage/history source,
compatible display client, DualEye pages and one combined 1.85C candidate page
are implemented and build-qualified. REV53 replaces the simulation in the B.025
candidate with fresh, identity- and protocol-matched values from the four
persisted wheel assignments. All display variants and the portal source use red
at or below `1.70 bar`, normal through `2.00 bar` and amber above it. The compact
1.28-inch non-touch tyre/12-V page is implemented without history. Physical
TPMS lifetime semantics are consistent across adapter, Display and cloud: `--`
until the first post-boot observation, current for ten minutes, visibly retained
through one hour, then `--` again. Physical
fresh-value presentation after waking the installed wheels, portal deployment
and drive acceptance remain open. The 1.28-inch
non-touch and DualEye targets were flashed with write verification on 2026-10-20;
the DualEye display, touch/page input, GPIO0 input and BLE scan baseline passed
physical acceptance. B.025 subsequently read `13.42 V`, and after its final
restart `12.50 V`, repeatedly from the isolated AEG BM2 at
`9C:1D:58:12:74:6E` while its encrypted DualEye link stayed connected and
continued notifying. The adapter now repeats its bounded live/history capture
60 seconds after release. Two consecutive refresh cycles passed with six
two-minute samples, live values of `13.00–13.01 V` followed by `12.52 V`, and a
bounded `12.50–13.37 V` history range while display notifications continued.
The current B.025 candidate publishes the BM2 value after start, every detected
driving/off/charging transition and at least every five minutes. Its physical
restart test read `12.14 V` and 46 two-minute history records. AWS State and
bounded History read-back for `ml-pilot-025` contain that voltage and the
`bm2_ble` source; MOT Lite uses the distinct `adapter_adc` source. State-Ingest,
Vehicle API and Notifications are deployed and healthy. The general portal
source label and 12-V chart are repository-ready and await static upload.
The BM6 path is additionally physically qualified on B.025: live voltage,
temperature and charge decode correctly, and the read-only 1,438-sample,
30-minute-cadence history completes in oldest-to-newest order. The shared source
is part of the canonical N16 production build and feeds the existing generic
board-network snapshot; BM6 cloud-history backfill remains outside the accepted
BM2 two-minute backfill contract.

The cloud TPMS follow-up is deployed: a fresh red tyre value (`<=1.70 bar`) now
produces at most one email per Zurich calendar day through the existing day-end
scheduler. It is independent of the journey daily summary, does not send for the
`>2.00 bar` amber range and does not invoke SMS. `ml-pilot-025` is opted into
this email-only pilot; physical receipt after the first natural red observation
remains the acceptance gate.
REV48 now adds the first local device-management increment. The authenticated
adapter WebUI can start a bounded BM2/BM6 search, persist or remove exactly one
board-battery assignment, and ignores all non-assigned monitors during normal
capture. The common NVS registry owns four separate tyre positions and accepts
only the two physically decoded protocol families in the B.025 candidate.
Universal and B.025 migration builds pass. The B.025 transition image is installed and its one-time
assignment migration, `12.94–12.95 V` live capture, one-sample History and
uninterrupted DualEye notification stream pass physically. The maintainer also
accepted explicit WebUI unassignment, bounded rediscovery, reassignment, DualEye
presentation throughout the workflow and persistence across adapter and display
restarts. Display-side administration is deliberately deferred
to a separate encrypted management characteristic and explicit service action.
The user then enabled notifications and physically accepted the cloud alarm
path: a qualified `ml-pilot-025` undervoltage event at `11.36 V` was dispatched
once, AWS records email and SMS delivery evidence, and both messages arrived.
All SMS readiness gates now pass for `ml-pilot-025` and `pioneer`.

### Reconcile offline charging and driving

**Active cross-layer sprint:** [OFFLINE-ACT-001 — Offline charging and driving
reconciliation](../project/sprints/OFFLINE-ACT-001.md)

**Objective:** Infer only provable activity boundaries after telemetry gaps,
backfill measured offline charges from N16 firmware, keep incomplete offline
drives fail-closed and use one paired distance/energy basis in every unit system.

**Current status:** AWS and dashboard deployed; general portal inspection and
the REV38 N16 update/smoke test pass, and the guarded `ml-pilot-026` repair has
been applied and read back. Explicit metric/UK value acceptance and the physical
offline charge/reconnect replay remain open.

### Keep consumption-since-charge distance and energy paired

**Active backend sprint:** [DRV-CHG-002 — Paired distance and energy since
charging](../project/sprints/DRV-CHG-002.md)

**Objective:** Accumulate distance from the same journey measurements as energy
and refuse a consumption result when legacy or active evidence is incomplete.

**Current status:** Backend deployed. New aggregates are paired, the Vehicle API
fails closed for legacy mismatches, and the guarded migration updated five fully
verified aggregates while leaving incomplete evidence untouched. The live
`ml-pilot-026` API result is 18 km, 1.212 kWh and 6.73 kWh/100 km (about
9.23 mi/kWh). Metric/UK hosted presentation acceptance remains open.

### Enable controlled read-only vehicle sharing

**Active backend work package:** [SHARE-001 — Controlled read-only vehicle sharing](../project/sprints/SHARE-001.md)

**Objective:** Let an existing portal user see an additional vehicle as a
read-only `VIEWER` while preserving exactly one `OWNER` and the existing default-
deny REST/WebSocket boundary.

**Current status:** Repository candidate. Explicit role enforcement, guarded and
audited administrator grant/revoke, documentation and focused tests are complete.
The first live grant and revoke lifecycle is complete and audited. On 2026-10-17
the `xruser` assignment for `pioneer` was atomically changed to
`REVOKED/VIEWER`, leaving its owner unchanged. Exact read-back confirms
`xrpioneer2` is now the user's only active vehicle assignment. Deployment of the
stricter role checks remains open.

### Keep portal vehicle and screen state consistent

**Active portal sprint:** [NAV-STATE-001 — Gemeinsamer
Portalzustand](../project/sprints/NAV-STATE-001.md)

**Objective:** Synchronize the selected authorized vehicle across Dashboard,
Fahrt, MOT Lite and MOT Lite Fahrt and resume only the last of those four screens
once in a new browser session.

**Current status:** Repository candidate. The shared browser-local state is
scoped by Cognito subject, URL navigation carries the vehicle explicitly and
every page revalidates it against the current authorized list. Focused contracts
and syntax pass; hosted multi-vehicle and new-session acceptance remain open.

### Allow explicit personal dashboard ordering

**Active portal sprint:** [DASH-LAYOUT-001 — Persönliche
Dashboard-Anordnung](../project/sprints/DASH-LAYOUT-001.md)

**Objective:** Reorder the existing blocks on the same four operational screens
through an explicit edit mode, with independent desktop/mobile layouts and no
resizing.

**Current status:** Repository candidate. SortableJS is vendored locally and
activated only while editing; existing semantic containers remain grouped,
preferences are user/page/breakpoint scoped and reset/cancel plus keyboard
ordering are included. Hosted desktop, smartphone and touch-scroll acceptance
remain open.

### Capture journey and vehicle recuperation peaks

**Active firmware/backend/portal sprint:** [JNY-REGEN-PEAK-001 —
Rekuperationsleistung pro Fahrt und Fahrzeug](../project/sprints/JNY-REGEN-PEAK-001.md)

**Objective:** Add a charging-excluded maximum recuperation power to each
journey from existing AWS power samples, prefer a later higher-resolution local
firmware counter, and retain the vehicle maximum for later V1/V2 evidence without
storing high-frequency power history.

**Current status:** The N16 counter, state envelope, offline backfill,
Notification journey/event state and Fahrt API/presentation are implemented.
The three narrowly patched Lambdas are deployed code-only and healthy with
immutable rollback versions; no CloudFormation resource, IAM, table or IoT-rule
changed. The maintainer uploaded the portal assets and public read-back matches
the reviewed files byte-for-byte. Focused tests, language syntax and N16 build
pass. Existing firmware can now populate future AWS-observed peaks; firmware
rollout is optional quality/offline improvement. Physical online/offline journey
acceptance remains open. The hybrid source-labelled portal follow-up is hosted
and verified byte-for-byte. Exact N16 REV38 is active in WebFlash; existing
REV37 grants were not migrated and fail closed until separately renewed.

### Add optional UK presentation units

**Completed portal/backend sprint:** [UNIT-UK-001 — UK display units](../project/sprints/UNIT-UK-001.md)

**Objective:** Let each user choose metric or UK presentation for each vehicle,
defaulting safely to metric and retaining canonical metric firmware/backend data.

**Current status:** The delivered implementation adds the Settings preference,
shared distance/speed/reciprocal-efficiency conversion, dashboard/Fahrt/History
presentation and journey/daily email rendering. Focused regressions and the
rollback-protected code-only deployment of both affected Lambdas pass. MOTbeta
Settings/dashboard/Fahrt acceptance passes, the shared candidate is approved for
production and the first UK pilot preference is active. The sprint is complete.

### Deliver an authorized AWS-to-private-MQTT pull bridge

**Active work package:** [AWS-MQTT-001 — Authorized AWS snapshot to private MQTT bridge](../project/sprints/AWS-MQTT-001.md)

**Objective:** Run a fetch service on the ioBroker node so the private broker
needs no inbound Internet exposure and AWS stores no broker secret. Fetch only
server-authorized Vehicle API snapshots, relay the unchanged state envelope and
compose it with the existing local expander to preserve scalar object, History
and flow contracts.

**Current status:** The first repository slice implements bounded Cognito token
renewal, API/local vehicle authorization intersection, default-off location,
persisted ordering, QoS-1 retained publication, revocation tombstones, TLS broker
authentication and bounded retry. Focused tests pass. No productive service or
credential was created. Secure initial token enrollment plus physical broker,
ioBroker, revocation, reconnect, stale-data and 24-hour cost acceptance remain
open and will be run later by the maintainer.

The downstream local envelope expander is now physically accepted independently
with REV36/Pioneer and ioBroker `mqtt.2`: verified TLS, allowlist, enabled
systemd startup, duplicate suppression and continuing expansion into 31 scalar
objects pass. ioBroker server mode must forward `ack=true` states to continuously
connected subscribers. Its conversion of empty retained payloads into persistent
`NaN` means automatic revocation/omission tombstones remain an open compatibility
gate; use a standards-compliant broker where guaranteed cleanup is required.

### Bundle periodic C6 telemetry and adapt its cadence

**Active firmware/backend sprint:** [TEL-ENV-001 — bundled telemetry state and
adaptive transmission](../project/sprints/TEL-ENV-001.md)

**Objective:** Replace C6 scalar bursts on AWS and secure local MQTT with one
bounded versioned state envelope per transport, use independent base intervals
and a shared adaptive cadence, while AWS automatically accepts both new and
legacy firmware and preserves the existing portal/API/live/notification
contracts.

**Current status:** REV35 is being qualified. Firmware and both AWS ingestion
paths are implemented. The
backend was deployed narrowly and accepted on 2026-09-26: valid/invalid Envelope,
productive IoT Rule processing, unchanged scalar ingestion, canonical State
normalization and clean logs pass. Versioned encrypted rollback artifacts exist.
Real AWS coexistence was also confirmed with Pioneer on envelope firmware and a
legacy adapter. Firmware remains unreleased; physical adaptive-cadence and local
Envelope/reconnect/migration acceptance, the separate ioBroker unpacker and
byte-counter comparison remain open.

### Port envelope and scheduler to WiCAN Lite

**Active firmware/backend sprint:** [MOT-LITE-WICAN-001 — REV13 envelope and
adaptive cadence](../project/sprints/MOT-LITE-WICAN-001.md)

**Current status:** WiCAN AWS envelope, power-based cadence and ABRP scheduler
integration are implemented and build-qualified. The 12-V envelope allowlist is
deployed code-only with encrypted/versioned rollback artifacts. An isolated
State/Notification smoke test passed and its rows were deleted. Physical REV13
testing and ABRP/AWS reconnect-volume measurement remain open.

### Add MOT Lite 12-V board-network monitoring

**Active cross-layer sprint:** [MOT-LITE-12V-001 — 12-V-Bordnetzspannung und
Unterspannungswarnung](../project/sprints/MOT-LITE-12V-001.md)

**Objective:** Qualify the original WiCAN GPIO4 vehicle-supply ADC, publish a
decoder-independent voltage and sustained undervoltage state, show it under
Fahrzeug-Informationen, add the present value to the daily report and deliver
optional event-driven email/SMS warnings without polling.

**Current status:** REV12 is a repository candidate. Firmware, local diagnostics,
both retained topics, backward-compatible Settings presentation, daily-report
context and the event-driven email/SMS path are implemented. WiCAN builds at
73.6% application flash and 13.0% static RAM; 135 Notification and 71 focused
portal/firmware tests pass. Change Set `mot-lite-12v-001-20260925` deployed both
Lambdas and the Notification IoT Rule in place without deletion or replacement;
the stack and Lambda read-backs are healthy, and the dashboard is hosted.
External-meter calibration, firmware installation, physical threshold/transient
validation and controlled email/SMS acceptance remain open. Temperature is not
part of the WiCAN contract.

### Accept the bounded MOT Lite dashboard

**Completed portal sprint:** [DASH-LITE-001 — MOT Lite Dashboard](../project/sprints/DASH-LITE-001.md)

The repository candidate adds an authenticated, responsive four-language page
under `build/dashboard/current/lite/` and links it from the main dashboard. It
shows only values published by WiCAN REV11 plus adapter reachability and
configuration. Repository contracts pass; the desktop detail layout and the
separate Screen-Wake-Lock-enabled smartphone Fahrt view are accepted. The 12-V
board-network field remains isolated in MOT-LITE-12V-001.

### Complete MOT Lite REV11 acceptance

**Active firmware sprint:** [MOT-LITE-WICAN-001 — MOT Lite for WiCAN](../project/sprints/MOT-LITE-WICAN-001.md)

The independent `firmware/wican-lite` ESP32-C3 image is repository- and
field-qualified through REV10. V1 vehicle SOC, power, plugged, charging, AWS and
ABRP v2 are physically accepted. Build and OTA-install REV11, then confirm its
expanded decoder topics plus retained DeviceId, Board, Firmware, CAN1, disabled
CAN2 and IP fields in the MOT Lite and adapter-information cards.
OTA rollback and physical V2 vehicle acceptance remain separate open gates.

### Preserve anonymous multi-month usage distributions

**Active backend sprint:** [FLEET-STAT-001 — dauerhafte anonymisierte
Nutzungsstatistik](../project/sprints/FLEET-STAT-001.md)

**Objective:** Keep active vehicle-day counts, bounded distance/consumption
quartiles and energy/altitude coverage after individual journey events expire,
without retaining durable vehicle, journey, route or raw telemetry records.

**Current status:** Repository candidate. The existing idempotent monthly fleet
aggregate now carries fixed journey histograms and evidence coverage. A new
encrypted 93-day TTL table holds only hashed Zurich vehicle-day totals until
month close, when the finalizer writes anonymous day histograms and bounded
P25/median/P75 bin-edge estimates. Deployment, historical backfill policy and
the first natural monthly-close validation remain open.

### Recover completed journeys after Internet outages

**Active firmware/backend sprint:** [JNY-OFFLINE-001 — Offline-Fahrtenjournal
und nachträgliche Verarbeitung](../project/sprints/JNY-OFFLINE-001.md)

**Objective:** Preserve compact completed C6 journeys locally during Internet
gaps and process them exactly once after reconnect for journey email, daily
correction, since-charge totals, the journey view and efficiency statistics.

**Current status:** Implementation is under way in repository candidate REV33.
The existing local cache flag controls the unchanged History journal and the new
internally separate journey journal. Firmware rollout selects participating
adapters; AWS uses separate versioned topics/schemas and a global default-off
kill switch without a vehicle allowlist. N16 builds and focused backend,
  isolation and contract tests pass. The backward-compatible Notification code
  is staged in AWS with the global switch explicitly `false`; the stack and
  Lambda are healthy and a send-free smoke test passes. Topic/IAM activation and
  physical outage/restart field acceptance remain open.

### Add an authorized read-only USB diagnosis

**Completed portal/backend sprint:** [USB-DIAG-001 — Freigegebene lokale
Adapterdiagnose](../project/sprints/USB-DIAG-001.md)

**Objective:** Give support a bounded local view of adapter profile, WiFi, AWS
and offline-cache status without exposing credentials or changing configuration.

**Current status:** Repository implementation, focused validation and the
reviewed no-replacement AWS deployment are complete. Change Set
`usb-diag-001-20260917` added only the five JWT routes and updated the existing
Lambda/integration; stack and authorization smoke checks pass. Hosted physical
grant/read/copy acceptance initially passed with two users on 2026-09-17. A later
macOS Chrome/Edge retest reproduced a CH343/C6 reset caused by the portal's
post-open DTR/RTS request. The correction leaves both signals untouched, matching
a stable independent Web Serial terminal. Physical retesting passed with a stable
adapter and the requested filtered support data; the sprint is complete again.

### Keep the journey screen awake

**Active portal sprint:** [DRV-WAKE-001 — Bildschirm im Fahrt-Screen aktiv
halten](../project/sprints/DRV-WAKE-001.md)

**Objective:** Prevent supported mobile browsers from dimming or locking while
the visible journey screen is being used.

**Current status:** Repository implementation is complete. The journey-only
control requests Screen Wake Lock, supports explicit release/retry, reacquires
after returning to the visible tab and degrades safely when unavailable. All 18
focused portal tests pass. Hosted iPhone Safari behavior, including release on a
tab change, is accepted; Android acceptance remains open. The access-state chip
uses the selected vehicle ID to distinguish vehicle locking from screen locking.

### Publish GNSS altitude and derive journey elevation

**Completed firmware sprint:** [GPS-ALT-001 — GNSS altitude telemetry](../project/sprints/GPS-ALT-001.md)

**Completed backend/portal sprint:** [JNY-ALT-001 — Höhenmeter in Fahrten und
Zusammenfassungen](../project/sprints/JNY-ALT-001.md)

**Objective:** Publish raw `location/altitude_m` for C6/local integrations and
derive separately filtered ascent/descent for journey email, daily summary and
the compact journey screen.

**Current status:** GPS-ALT-001 is complete: C6 N16, XIAO and both maintained
LilyGO AWS builds pass, and physical C6 publication of plausible altitude through
AWS and secure local MQTT is accepted. A second indoor observation showed that
REV21 could still accept five-satellite multipath. REV22 then proved too strict
on a road test despite confirmed vehicle motion and a strong later fix. REV23
restored moving altitude, but REV24 still accepted a severe drop before the
vehicle reached zero speed in the garage. REV25 adds a six-satellite minimum and
a stateful horizontal-distance/grade plausibility filter without publishing a
validity flag. Its first field test exposed an unconditional initial-anchor path;
REV26 now requires two plausible moving points before the first publication. Its
short-drive and subsequent stationary-garage test passed on 2026-09-16, closing
firmware field acceptance. The
Notification and Vehicle API suites plus dashboard syntax checks pass. WROOM is
excluded because its existing 4 MB AWS image is already over the OTA slot. The
exact NotificationRule-only Change Set and both Lambda code updates are deployed
and healthy; the post-deployment concurrency correction passed a clean live-log
window, send-free probe and API authorization check. The hosted portal
presentation is accepted, including the high-contrast live altitude label in the
journey power card. JNY-ALT-001 is complete.

### Suppress repetitive high-SOC top-up emails

**Active backend sprint:** [CHG-MAIL-001 — Ruhige Ladezusammenfassung bei oberen
Nachladungen](../project/sprints/CHG-MAIL-001.md)

**Objective:** Keep plugged-in standby/BMS top-ups near full charge from sending
charging-summary emails every few hours without losing their accounting data.

**Current status:** Repository implementation is complete. The individual email
is suppressed for starts at 98 percent or higher, or starts above 96 percent
with a gain below 2 SOC points. Events, daily summaries and dashboard charge
balance remain unchanged. All 127 Notification tests pass. The isolated
Notification-Lambda update is deployed and healthy; natural field acceptance
remains open.

### Fill the Vehicle trip values since the last charge

**Active portal/backend sprint:** [VEH-TRIP-001 — Tripwerte seit letzter
Ladung](../project/sprints/VEH-TRIP-001.md)

**Objective:** Show real distance, cumulative net kWh/100 km and driving time for
one consistent period beginning at the latest qualified charging completion.

**Current status:** Repository implementation is complete. The isolated Journey
item accumulates each finalized odometer-valid drive once and the protected
current-journey API adds an active drive provisionally. A changed charge identity
logically resets stale totals without a cross-item transaction. The existing
desktop/smartphone fields render the minimized response. No firmware, table,
route, IAM or preference change is required. The authorized code-only deployment
updated only the two existing Lambdas; both are healthy, API authorization and
the send-free Notification probe passed. Hosted accumulation across several
journeys and the 5 km qualification boundary passed field acceptance. Dashboard
and notification kilometre values are presented as whole kilometres while the
underlying aggregation remains unchanged. The final isolated Notification code
update is deployed and healthy; its send-free rejection probe passed.
The first productive drive exposed and verified a bounded compatibility case in
which a legacy charge balance finalized its reference 75 seconds after movement
began. The deployed two-minute movement-confirmation allowance has regression
coverage, and that drive's exact recorded totals were conditionally restored.

### Aggregate the dashboard charge balance until the next drive

**Active portal/backend sprint:** [CHG-BAL-001 — Ladebilanz zwischen
Fahrten](../project/sprints/CHG-BAL-001.md)

**Objective:** Keep individual charging-summary emails unchanged while the
dashboard separately aggregates every qualified charge, top-up and measurable
standby discharge until actual vehicle movement.

**Current status:** Repository implementation and the authorized code-only
backend deployment are complete. A new additive
`chargingDisplay` map shares the existing session item but has no dependency on
email delivery state. It retains the pre-qualification SOC, gross input,
measurable discharge, net energy, peak/final SOC, coverage and session count.
Odometer movement closes the block, with sustained speed as fallback. The
protected existing endpoint prefers this balance and retains legacy fallback;
both dashboards present the same localized record. Only the existing Vehicle API
and Notification Lambdas were updated; both are `Active`/`Successful`, and the
send-free rejection probe passed. Portal upload and physical multi-session
acceptance remain open.

### Show the last completed charge in both dashboards

**Active portal/backend sprint:** [CHG-DASH-001 — Letzte Ladeenergie im
Dashboard](../project/sprints/CHG-DASH-001.md)

**Objective:** Fill the existing main-dashboard charging-energy field and add the
same last-charge evidence to the adjusted journey view, including measured
minimum, SOC estimate and coverage semantics from CHG-COV-001.

**Current status:** Repository implementation is complete and the backend is
deployed. Qualified unplug and
ten-minute completion retain an additive last-charge snapshot in the existing
session item; the protected current-journey route returns it without a new table
or authorization surface. Main and journey dashboards use the same nullable
record, clear it on vehicle changes and localize the presentation in all four
languages. The complete focused notification, Foundation and dashboard suites,
syntax checks and both AWS template validations pass. The maintainer uploaded the
frontend to the MOT beta portal; the authorized code-only backend rollout updated
only the existing Vehicle API and Notification Lambdas, both now
`Active`/`Successful`. Natural post-deployment acceptance in both beta views
remains open.

### Add distance and since-charge range to the journey view

**Completed portal/backend sprint:** [DRV-CHG-001 — Fahrstrecke und Reichweite seit
letzter Ladung](../project/sprints/DRV-CHG-001.md)

**Objective:** Show current/last journey distance, the real vehicle odometer and
a conservative zero/reserve projection based on SOC consumed since the last
qualified charge ended.

**Current status:** Repository implementation is complete. It reuses the existing
charging session table and protected current-journey API, persists the same
reference on unplug and ten-minute charging timeout, and requires 5 km plus 5
consumed SOC points before projection. No firmware, new table, battery-capacity
calculation or authorization change is introduced. Isolated code updates of the
two existing Lambdas are deployed and healthy; authorization and send-free
smoke tests pass. Hosted production acceptance passed after a qualified charge
and 74 km of driving; the journey card also displays the backend-derived
7.45 kWh/100 km net average between distance and the two projections. The sprint
is complete.

### Make charging-summary energy coverage explicit

**Active backend sprint:** [CHG-COV-001 — Transparent Charging Energy and Data
Coverage](../project/sprints/CHG-COV-001.md)

**Objective:** Preserve directly measured pack energy while showing its power-data
coverage and a separate SOC-based estimate from the declared vehicle capacity.
When coverage is below 95 percent, label measured energy as a minimum rather than
presenting an incomplete value as precise.

**Current status:** Backend deployed. Charging state now
tracks covered power duration, largest gap and sample count; persisted events and
localized emails receive additive coverage, capacity and SOC-estimate fields.
The Notification Lambda gains read-only access to the existing vehicle-profile
table. All 106 notification tests, Python syntax and CloudFormation validation
pass. Two broad drift-affected Change Sets were deleted unexecuted; the exact
tested code was deployed only to the existing Notification Lambda with a separate
least-privilege profile-table policy. Read-back and the send-free smoke test pass.
Natural continuous/interrupted-session acceptance remains open.

### Localize MOT notifications

**Completed portal/backend sprint:** [NTF-I18N-001 — Multilingual Notifications](../project/sprints/NTF-I18N-001.md)

**Objective:** Let each user/vehicle preference select German, English, French
or Italian for MOT-generated emails and SMS independently of the portal language.

**Current status:** Complete. Missing and legacy
preferences resolve to German; five email types and both existing SMS event types
use centralized localized templates, and Settings exposes the vehicle-scoped
selector. SMS remains bounded to approved `+41`/`+49` destinations and one ASCII
segment. The reviewed broad Change Set was rejected; an isolated code-only update
of the two existing Lambdas is deployed and healthy without resource replacement.
Hosted preference persistence and productive account updates passed technical
acceptance. Native-language copy review is a non-blocking editorial follow-up.

### Isolate notification email confirmation by account

**Completed backend sprint:** [NTF-EMAIL-002 — Account-isolierte
E-Mail-Bestätigung](../project/sprints/NTF-EMAIL-002.md)

**Objective:** Confirm an independently selected notification address once per
portal account, reuse it for additional vehicles of that account, require a new
confirmation for a different address and never infer confirmation from another
account using the same endpoint.

**Current status:** Complete. An account/email GSI,
account-isolated SNS topics for new confirmations, same-account subscription
reuse and per-preference topic delivery retain legacy central subscriptions.
All 137 Notification tests pass. The isolated AWS deployment is healthy and the
controlled repair of `mot-lite-c429d6` reused the already confirmed address from
the same account without modifying its existing notification switches. Encrypted
pre-deployment Lambda and IAM backups provide the rollback path.

### Add a dedicated current-journey live view

**Completed portal/backend sprint:** [DRV-001 — Fahrtenbezogene Live-Ansicht](../project/sprints/DRV-001.md)

**Objective:** Present current power, a large mode-specific bar, range to zero
and personal SOC reserve, plus Speed/Power for the exact running journey in a
glanceable smartphone-first page.

**Current status:** Complete. Repository implementation and backend deployment are accepted. A minimized,
JWT-protected Vehicle API route projects the canonical active journey boundary
and native Speed/Power History; the separate read-only portal page resumes that
same journey after reload. Reviewed Change Set
`drv-001-current-journey-20260910` reached `UPDATE_COMPLETE` without replacement
or deletion; route, Lambda and anonymous authorization read-backs pass. Hosted
layout acceptance, productive smartphone road test, active/completed transition,
retained last journey and subsequent new-journey transition passed.

### Preserve anonymized long-term fleet efficiency evidence

**Active work package:** [FLEET-EFF-001 - Anonymized Long-Term Fleet
Efficiency](../project/sprints/FLEET-EFF-001.md)

**Objective:** Preserve privacy-minimized monthly distance, energy and efficiency
totals beyond the 31-day notification-event TTL, with no durable user, vehicle,
adapter, journey or location identifiers.

**Current status:** The additive backend and time-critical backfill are deployed.
Seven declared vehicle-capacity profiles and 190 unique logical-journey markers
produced separate August and September anonymous monthly totals before TTL loss.
A repeated complete backfill recorded zero new journeys and 190 duplicates; a
deployed-Lambda duplicate smoke test also left totals unchanged. The event-table
stream, dedicated Lambda, encrypted/PITR durable tables and TTL marker table are
active. Three later natural journeys were already present through the live
stream, and all 102 focused backend tests pass. Onboarding capture, multi-sample capacity
plausibility and the versioned data-use/consent decision remain subsequent
slices; missing or conflicting capacity will exclude SOC comparison without
discarding direct distance and net energy.

FLEET-EFF-001.G is deployed in the backend and implemented in the repository
dashboard. It uses the previous finalized month, stored personal and community
averages, both absolute kWh/100 km values and a 5 percent `+ / = / -` tolerance.
It excludes SOC and battery capacity, subtracts the requesting vehicle's
contribution and suppresses small or insufficient cohorts. Productive validation
returned six privacy-safe August comparisons and anonymous HTTP returns 401.
Hosted desktop and smartphone acceptance passed on 2026-09-10; the shared
dashboard assets were revalidated together with the parallel DRV-001 additions.
FLEET-EFF-001.G is complete. Its private 400-day monthly record remains subject
to the consent, retention and deletion wording required for production go-live
after the MOT pilot.

### Show currently valid administrator grants

**Completed portal sprint:** [ADM-GRANT-001 — Active administrator grant inventory](../project/sprints/ADM-GRANT-001.md)

**Objective:** Give authorized administrators a responsive read-only inventory
of valid WebFlash and local-password recovery permissions.

**Current status:** Complete. Repository tests and CloudFormation validation pass;
the reviewed no-replacement Change Set is deployed, JWT/admin denial smoke tests
pass, and the maintainer accepted the portal and AWS backend on 2026-09-09.
Diverse productive WebFlash and password-recovery grant/revoke tests subsequently
passed as the final acceptance gate.

### Show MOT adapter information in portal settings

**Completed portal sprint:** [ADP-INF-001 — MOT Adapter Information in Portal Settings](../project/sprints/ADP-INF-001.md)

**Objective:** Display DeviceId, Board, firmware version, CAN1/CAN2 decoder
assignments and the adapter's local IP address for the selected assigned vehicle
without adding a new backend interface.

**Current status:** Repository implementation reads the six retained State
topics through the existing JWT-protected vehicle snapshot and tolerates missing
values. REV18 emits the previously absent retained `system/board` topic.
Maintainer acceptance of firmware, retained AWS State and dashboard presentation
passed together on 2026-09-07. Desktop and smartphone presentation also passed
with empty data fields from older firmware.

### Add an optional daily journey and charging summary

**Completed work package:** [DAY-SUM-001 — Daily Journey and Charging Summary](../project/sprints/DAY-SUM-001.md)

**Objective:** Send one optional email per user, vehicle and Zurich calendar day
with totals from completed journey and charging events, while waiting for active
sessions until a bounded 08:05 deadline.

**Current status:** Complete. The additive default-off
preference, event aggregation, `Europe/Zurich` Scheduler, retry/idempotency
boundary and portal control are implemented. Reviewed Change Set
`day-sum-001-20260903` reached `UPDATE_COMPLETE` without replacing a table or
Lambda function; scheduler and JWT-protection read-backs pass. Hosted portal
acceptance passed, and the 2026-09-04 overnight run delivered correctly prepared
daily emails whose journey and charging data the maintainer verified.
The following overnight run exposed a short journey-to-charging transition gap at
00:05. A repository follow-up now defers for real movement observed during the
preceding 30 minutes even if both formal sessions are temporarily inactive;
zero-speed and online messages do not extend it. All 91 notification tests pass.
The isolated Notification Lambda update is deployed and reports
`Active`/`Successful`; its invalid-topic smoke probe passed. The maintainer
accepted the remaining low-risk midnight/connectivity transition on 2026-09-10;
the follow-up is closed without changing the 00:05 schedule.

### Validate the optional charging-summary email

**Active backend/portal sprint:** [CHG-SUM-001 — Email Charging Summary](../project/sprints/CHG-SUM-001.md)

**Objective:** Send an optional email-only charging summary based exclusively on
standard notification telemetry, with the same 45-second start qualification as
charging-stop detection and completion on unplug or after ten stopped minutes.

**Current status:** Backend deployed and preference migration complete. All 9
existing profiles with both email notifications and journey summaries enabled
now also have the charging summary enabled; no other profile was modified. The
repository portal includes the checkbox and translated wording. Hosted portal
release and acceptance of the first naturally completed charging session remain
open. The implementation does not query the debug table.

### Capture bounded raw telemetry for the xruser charging diagnosis

**Completed backend sprint:** [DBG-001 — Bounded Vehicle Telemetry Debug Capture](../project/sprints/DBG-001.md)

**Objective:** Preserve short-lived five-second Display, charging and BMS scalar
telemetry for the explicitly approved `xrpioneer2` identity so Microlino can
diagnose the observed 75%-to-45% SOC reset with pack and cell context.

**Current status:** Complete. The fail-closed path
uses a separate encrypted on-demand table, exact vehicle allowlist, absolute
automatic deadline, seven-day TTL, dedicated write alarm and CSV exporter. GPS,
structured payloads and unrelated vehicles are excluded. Local targeted tests
pass. Replacement-free Change Set `dbg-001-xrpioneer2-20260901` deployed to
`mot-aws-3-1`; the first live query returned 221 `xrpioneer2` rows across the
expected electrical and vehicle signals, while `pioneer` returned zero and no
debug-ingest error appeared. A parameter-only, replacement-free update extended
capture through 2026-09-10 23:59:59 CEST while retaining seven-day per-row TTL.
The capture/export tools remain reusable for future bounded operational
diagnostics, which no longer reopen this implementation sprint.

### Deliver a controlled portal Web Flasher

**Active portal/firmware sprint:** [WEBFLASH-001 — Controlled Portal Web Flasher](../project/sprints/WEBFLASH-001.md)

**Objective:** Let an explicitly approved portal user update a locally connected
nanoESP32-C6-N16 or XIAO ESP32-C6 from Chrome or Edge before onboarding, without
choosing a file and without erasing NVS, LittleFS or AWS credentials.

**Current status:** Started on 2026-09-01. The accepted security contract uses a
server-side expiring grant, private immutable application artifact, SHA-256 and
target-specific ESP32-C6/flash preflight, fixed `0x10000` application-only write
and bounded audit. Factory images, arbitrary binaries/offsets and erase controls
remain excluded. The AWS backend is deployed with private versioned
S3, TTL grants, admin grant/revoke, authenticated access/download/result routes and
five-minute direct-download authorization. The bounded catalog now serves XIAO
to Gino and N16 to `info@muehlberg.ch` in parallel with exact target grants.
Portal integration is repository-
complete: admin grant/revoke, authorization-gated German/English/French UI,
vendored Web Serial flasher, exact hardware and SHA-256 preflight, fixed write
range, progress and result audit. The physical B025 N16 update passed. Hosted
portal upload and physical XIAO acceptance remain open. The REV15 release-integrity
follow-up corrected stale embedded REV14 version strings in both catalog targets,
activated exact new object hashes without replacement and added a packaging gate
against manifest/binary version mismatch. `xruser` now has a bounded audited
grant for the corrected XIAO image associated with `xrpioneer2`.
REV16 was not published because its embedded runtime identity remained REV15.
The consolidated REV17 N16 and XIAO artifacts are now active through reviewed,
replacement-free Change Set `webflash-rev17-20260907`; exact S3 and Lambda
read-back passed. Existing REV15 firmware grants intentionally fail closed and
must be reissued explicitly when a user should receive REV17.
REV18 is now active for both WebFlash targets with retained Board identity and
the V1 Pioneer/Gen1-Mid-Range decoder designation. The replacement-free Change
Set and exact S3/Lambda read-backs pass; older REV17 grants fail closed.

An additive local-password recovery extension is repository-complete. It uses a
separate expiring admin grant, JWT-protected access/start/result routes and bounded
audit events. The authorized browser sends the already supported `admin recover`
command over local 115200-baud USB serial; the new random password remains local
and only the password key changes. A firmware grant does not authorize recovery.
Physical USB console access can invoke the same firmware command directly and is
therefore documented as a parallel physical-access boundary, not prevented by a
portal-side adapter check. Reviewed Change Set
`webflash-password-recovery-20260907` deployed the five new JWT routes and the
existing Lambda/integration in place without replacement or deletion. The stack
reached `UPDATE_COMPLETE`; anonymous access and portal-origin CORS pass. A
controlled `xruser` grant/access/start/result/revoke smoke test succeeded and left
the temporary grant revoked. Productive acceptance passed on 2026-09-07 with a
real password change, accepted GUI and successful administrator grant revocation;
the password-recovery extension is complete.

### Add controlled portal installation for MOT Display

**Completed portal/firmware sprint:** [DISPLAY-WEBFLASH-001 — Portal installation
for MOT Display](../project/sprints/DISPLAY-WEBFLASH-001.md)

**Objective:** Let an authenticated pilot install approved MOT Display firmware
on a self-purchased Waveshare ESP32-C6-LCD-1.28-B over USB from Chrome or Edge,
without PlatformIO or a locally selected binary.

**Current status:** Complete. The controlled factory-install and marker-gated
application-update paths are deployed and physically accepted on the supported
Waveshare ESP32-C6-LCD-1.28-B. Both active catalog paths serve the reviewed
`MOT-DISPLAY-1.2.0-RC6` build through private immutable artifacts and exact
target-bound grants. First installation writes the complete reviewed layout at
`0x0`; later updates write only at `0x10000` after the browser verifies the MOT
layout marker and partition-table hash. The adapter WebFlash contracts remain
unchanged. Later display releases retain the release-1 compatibility baseline:
new records and screens are additive, older display firmware ignores or rejects
unsupported extensions, and incompatible fixed-record changes require a reviewed
paired rollout.

### Reject OTA images built for incompatible adapter hardware

**Completed firmware sprint:** [OTA-HW-001 — Hardware-aware local OTA guard](../project/sprints/OTA-HW-001.md)

**Objective:** Validate the standard Espressif application-image chip ID and
declared flash size before the first OTA flash write, primarily preventing N16
and XIAO images from being interchanged.

**Current status:** Complete. REV13 implements the corrected guard before
`Update.begin()` in the shared C6/WROOM OTA path and LilyGO's local route. A
matching N16 image installed successfully; the XIAO image was rejected for 4 MB
versus 16 MB and the LilyGO image for ESP32 versus ESP32-C6, both before writing.
N16, XIAO, LilyGO AWS and WROOM base builds pass; XIAO remains below its gate at
83.50%. The current WROOM AWS aggregate exceeds its already constrained slot by
3,344 bytes and remains a separate release blocker. Boards with identical chip
and flash geometry remain outside this guard and would need a future signed MOT
manifest.

### Localize the pilot portal and user handout

**Active portal work package:** I18N-001

**Objective:** Keep German as the project language and dashboard default while
making the pilot-facing portal available in English, French and Italian. The
one-page handout remains available in German, English and French, and the local
firmware wizard remains English-only.

**Current status:** Repository implementation and visual desktop/smartphone
acceptance are complete for the established languages. The portal now persists a
`de`/`en`/`fr`/`it` selection, updates
locale-sensitive dates and History charts, and retains German as fallback. The
reproducible one-page generator produces German, English and French A4 PDFs.
Hosted upload and native-speaker review of French wording remain open.
The public root landing page now also carries the persisted four-language
selector and links to the dedicated interactive `/onboarding/` page. Static contracts,
JavaScript checks and local desktop/390 px browser acceptance pass; hosted upload
and maintainer acceptance remain open.

### Complete guided C6 local onboarding

**Completed firmware sprint:** [ONB-UX-001 — Guided C6 Local Onboarding](../project/sprints/ONB-UX-001.md)

**Objective:** Let a standard user complete protected local setup, connectivity,
CAN selection, optional-service configuration and validation through one coherent
flow with one consolidated apply-and-restart boundary.

**Current status:** Repository implementation and physical acceptance completed
on 2026-08-25. B025 passed repeated factory-first-run walkthroughs; B021, B023 and
B024 received configuration-preserving firmware updates. The onboarding guide and
one-page handout reflect the accepted flow. Optional History, email and SMS
activation stays in the future administrator-tool work package.
The repository also contains the first pilot-feedback refinement: clickable local
URLs, visible action progress, a compact GPS control and fixed Display-CAN
presentation for the hard-wired CAN2 input. Physical acceptance remains pending.
The 2026-09-01 N16 refinement also removes the intermediate WiFi, CAN and service
restarts: the user reviews all non-secret settings, applies them once, then sees the
real WLAN/IP state and performs runtime validation after the single restart.

### Make range basis and SOC reserve configurable

**Active portal sprint:** [RNG-SET-001 — Personal Range Settings](../project/sprints/RNG-SET-001.md)

**Objective:** Use explicit per-user/per-vehicle full-range and reserve settings
for both fixed and learned range forecasts while retaining 140 km / 0% defaults.

**Current status:** Repository API, persistence, calculation and compact settings
fields are implemented. The isolated Preference Lambda update is deployed and
healthy; the matching dashboard is hosted and the maintainer confirmed that both
values persist and affect the displayed result. Cross-vehicle validation remains
open. A dedicated settings page with an explicit return-to-dashboard button is a
documented follow-up.

### Mark stale charging and power values

**Completed portal sprint:** [PWR-FRESH-001 — Charging and Power Freshness](../project/sprints/PWR-FRESH-001.md)

**Objective:** Keep retained charging and power values visible while making it
immediately clear in the overview and net-power History when their source topics
have stopped updating.

**Current status:** The repository implementation uses mode-specific topic
timestamps, dims stale contents after the existing 120-second boundary and shows
`Nicht aktuell · letzter Messpunkt hh:mm`. All 185 portal/tool tests pass and
hosted desktop and smartphone acceptance of overview and net-power History
completed on 2026-08-24. The sprint is closed.

### Restore Lambda capacity and isolate interactive APIs

**Active work package:** [OPS-001 — Lambda Capacity and Portal Resilience](../project/sprints/OPS-001.md)

**Objective:** Remove the exceptional regional ten-concurrency bottleneck, keep
interactive Vehicle/History/Notification APIs responsive during telemetry bursts
and make the portal retain independently successful data when one read fails.

**Current status:** A live incident on 2026-08-24 reached the full 10/10 regional
Lambda concurrency pool for at least seven consecutive minutes and produced
385–620 throttles per minute. State ingest and notification processing were the
principal consumers; DynamoDB was not throttled. The repository portal now
retries only transient GET failures and uses independent preference/SMS results,
so one failed read is no longer presented as several empty or unconfirmed
settings. AWS initially rejected a request for 100 because the Service Quotas
workflow compared the effective value 10 with a nominal default of 1,000. Live
read-back on 2026-08-25 now reports the effective regional quota restored to
1,000; the queue/isolation design and hosted acceptance remain open. Two
account-level CloudWatch alarms use the confirmed operations topic, notify only
on `ALARM`, and the concurrency warning is aligned to 800. The repository
Notification Rule now filters irrelevant topics before
Lambda invocation. Its first packaged Change Set was deliberately not executed
and removed because packaging drift also proposed unrelated Lambda, integration
and journey-finalizer modifications.
After explicit approval, AWS accepted the 1,001-concurrency request and opened
support case `178759663200182`; the restored effective value of 1,000 closes the
capacity gate. A second Change Set derived from the live template modified only the
Notification IoT Rule. Its first SQL form rolled back safely on an AWS IoT syntax
error; the corrected array-literal form then reached `UPDATE_COMPLETE` with no
replacement. Live SQL read-back passes. The first full post-filter minute reduced
notification invocations from 187–206 to 4, notification throttles from 115–139
to 5 and account throttles from 225–265 to 18. State-ingest isolation and hosted
portal acceptance remain open.

### Activate controlled SMS notifications

**Active work package:** [SMS-001 — Controlled SMS Notification Pilot](../project/sprints/SMS-001.md)

**Objective:** Deliver the existing SOC-target and qualified charging-stop events
through a bounded SMS pilot only after AWS service activation, administrator
approval, Swiss destination and sender allowlisting, an enforced spend limit and
an operational alarm are deployed as one fail-closed package.

**Current status:** Analysis is complete and AWS has approved End User Messaging
SMS production access in `eu-north-1` with a maximum monthly text quota of USD
50. The project deliberately enforces a lower USD 10 monthly override and a USD
6 CloudWatch warning. A deletion-protected account-default Protect configuration
blocks 244 countries and allows only CH; it is also associated with the fixed
`mot-dev-sms` configuration set. The deletion-protected transactional `MOT`/CH
sender has zero monthly lease cost but is reported by AWS as unregistered. Alarm
subscriptions for `info@muehlberg.ch` and
`support@microlino-open-telemetry.ch` are independently confirmed. A controlled
CloudWatch test exercised the operations topic, reached `ALARM` and returned to
`OK` without sending an SMS or incurring SMS spend; the maintainer confirmed
receipt at both destinations. SMS-001.C is now deployed additively: encrypted
approval and 90-day audit tables plus an exact-principal, table-only admin role.
The non-echoing plan/apply CLI stores only the destination fingerprint and writes
approval plus audit atomically with optimistic version checks. The reviewed
Change Set added exactly those three resources without modification, replacement
or deletion; an unauthorized probe failed before write.
Current AWS list price remains USD 0.05124 per Swiss message part;
estimated total implementation and acceptance effort remains 6.5–12 engineering
days. SMS-001.E backend deployment is complete: the portal source can
self-register and verify a Swiss number through a least-privilege API, reuse its
fingerprint across users or vehicles and expose activation only for the exact
approved association. Both reviewed, replacement-free Change Sets reached
`UPDATE_COMPLETE`; unauthenticated probes fail. The hosted portal subsequently
delivered and accepted the first
verification code after two least-privilege corrections: unnecessary creation
tags were removed and the implicit send permission was restricted to the exact
`MOT/CH` sender. AWS now reports the controlled destination `VERIFIED`, and its
exact Pioneer association has a 30-day version-1 administrator approval with an
atomic audit record. SMS-001.D is now deployed and activated after a disabled
staging pass: it gates SOC-target and qualified charging-stop SMS on exact
approval, verification, fixed `MOT/CH` sender, USD 10 live limit, `OK` spend alarm,
single-part format, idempotency and ten-per-destination/day rate state. Journey
summaries remain email-only. The old SNS wildcard permission was removed, the
Pioneer opt-in is restored and the new rate table is empty. Physical delivery and
cost reconciliation remain pending.

The first live reconciliation measured USD 0.61488 and correctly tripped the
initial USD 0.60 alarm while email delivery continued. AWS later approved
production access with a USD 50 maximum. On 2026-08-29 provider override and
Lambda expectation were aligned to USD 10 before the alarm was raised to USD 6.
All three controls now pass live read-back, the alarm is `OK`, recovery emails
remain disabled and current measured spend is USD 0.92232.

On 2026-12-15 the time-bounded pilot approval was replaced by an explicit
permanent-until-revoked mode while retaining every independent user, access,
verification, country, sender, daily-rate, spend-limit and alarm gate. Six
currently valid confirmed associations were migrated; the stale `xrpioneer2`
approval was revoked because its vehicle access was already revoked. The
dispatcher now checks exact `ACTIVE` vehicle access before every provider call.
`news@muehlberg.ch`/`pioneer` passes the complete privacy-safe readiness check
with no expiry. The front-door SMS uses a new ASCII-only, single-segment template
and no longer fails the format gate. No test SMS was sent.

### Detect charging interruption and prepare controlled SMS

**Completed work package:** [NTF-002 — Charging Interruption Notifications](../project/sprints/NTF-002.md)

**Objective:** Detect a persistent transition from charging to still-plugged below
the configured target, deliver one idempotent email after a durable 60-second
validation and place any later SMS delivery behind explicit administrator approval
and spend controls.

**Current status:** The independent default-off Ladestopp checkbox and SOC target
are repository-complete. The email backend is deployed with an encrypted durable
60-second SQS validation, DLQ, falling-edge/cancellation state and idempotent
per-user delivery. Live read-back confirms unchanged existing preferences plus the
new default-off fields, and an invalid delayed probe produced zero deliveries.
The static portal was uploaded and the controlled owner enabled a separate 100%
Ladestopp target. A first brief startup-charge/stop sequence produced exactly one received
email at 89% against a 100% target. That evidence triggered a deployed 45-second
continuous-charging qualification and a hard one-delivery-per-user/vehicle/session
idempotency boundary. The final controlled session charged for longer than 45
seconds, stopped at 91% against the independent 100% target, remained plugged and
produced exactly one stored event and one received email after the 60-second
validation; the queue emptied and Lambda logs remained error-free. The email
scope is closed. The AWS account remains unsubscribed from End User Messaging SMS
in `eu-north-1`; SMS activation remains a separate work package.

### Combine binary charging History

**Completed portal sprint:** [HIS-BIN-001 — Combined Binary Charging History](../project/sprints/HIS-BIN-001.md)

**Objective:** Combine charging and plugged state in one compact chart and render
both as discrete steps without diagonal interpolation across missing samples.

**Current status:** The combined chart passed hosted desktop/smartphone
acceptance. The 7-day refresh correction also passed hosted acceptance. A 30-day
follow-up found confirmed Vehicle API timeouts/throttling and an unintended full
History reload every five seconds. The repository fix removes that polling load,
retains the last successful charts on transient failures and increases Vehicle API
runtime capacity. Hosted 24h/7d/30d testing passed across different users on
desktop and smartphone. The live Vehicle API runs at 256 MB/25 seconds, a direct
authorized 30-day request passed with 51 points, and the reviewed CloudFormation
reconciliation reached `UPDATE_COMPLETE`. The sprint is closed.

### Add synchronized History hover tooltips

**Completed portal sprint:** [HIS-HOVER-001 — Gekoppelte History-Tooltips](../project/sprints/HIS-HOVER-001.md)

**Objective:** Expose exact chart values on mouse-operated dashboards while
keeping all History diagrams aligned to one selected timestamp and leaving
touch-only devices unchanged.

**Current status:** The portal synchronizes SoC, speed, net-power and combined
charging/cable guide lines and tooltips from any hovered diagram. Numeric values
use the nearest real point, binary states remain explicit `Ein/Aus`, and
synthetic gap-closing points are excluded. JavaScript syntax and 44 focused and
existing dashboard contracts pass. The maintainer uploaded the assets to the
production dashboard and accepted the desktop behavior on 2026-09-21. The
sprint is closed; no backend, AWS or firmware change was required.

### Complete Cognito SES sender rollout

**Active work package:** [SES-001 — Cognito Domain Email Delivery](../project/sprints/SES-001.md)

**Objective:** Send administrator-controlled Cognito account mail from the
DKIM-authenticated MOT domain with a monitored, reply-capable support identity.

**Current status:** SES identity, Hosttech DKIM publication, direct delivery and
AWS transactional production access pass. Cognito is deployed in `DEVELOPER`
mode using the verified MOT sender, and a renewed demo invitation was accepted
for delivery. Receipt and the first-password flow pass; validate password-recovery
delivery before closing the sprint.

### Correct the net-power History sign presentation

**Active portal sprint:** [HIS-SIGN-001 — Signed Net Power History](../project/sprints/HIS-SIGN-001.md)

**Objective:** Display consumption as negative and charging/regeneration as
positive without rewriting stored History or changing firmware/API semantics.

**Current status:** Repository implementation and responsive local acceptance
pass. `xrpioneer2` is already History-enabled and actively assigned to the
confirmed `xruser` account, so existing data is covered without migration. Hosted
desktop and smartphone acceptance after portal upload remains open.

### Complete unified C6 environment hardware gate

**Active work package:** [C6-ENV-001 — Unified C6 Build Environments](../project/sprints/C6-ENV-001.md)

**Objective:** Maintain one AWS-capable environment per C6 board and prove that
an unprovisioned device remains fully functional locally without AWS credentials.

**Current status:** Repository consolidation, both canonical builds, the XIAO
80.85% flash gate and 117 tests pass. The three deployed C6 devices are not
modified; physical unprovisioned acceptance waits for a spare board or the next
delivery.

### Execute HIS-001 bounded telemetry history pilot

**Active work package:** [HIS-001 — Bounded Telemetry History Pilot](../project/sprints/HIS-001.md)

**Objective:** Measure normal publish volume, then introduce a disabled-by-default,
31-day SOC/charging/plugged/speed history service with existing vehicle authorization,
fixed API ranges, portal charts and measurable AWS guardrails.

**Current status:** Repository implementation, local tests, AWS baseline
measurement and fail-closed deployment are complete. The controlled `pioneer`
and `xrpioneer` identities are enabled. Live, authorized portal and History
operation passed with fresh traffic. After road-test review, a repository update
now samples Speed and signed power per active minute, records immediate zero
transitions, suppresses continuous zero writes and averages both into the fixed
API resolutions. Speed reception gaps are closed at zero in the portal instead
of linearly interpolated. The AWS backend deployment and hosted portal upload
passed. The first moving-road-test/TTL/cost observation remains open. The existing
live state and WebSocket path remain the release boundary and must not regress.

A 2026-08-11 follow-up adds changed-odometer history and an
automatic personal range forecast with a fixed-SOC fallback and transparent
journey basis. Local tests, responsive visual checks and the controlled AWS
deployment pass. Hosted portal upload and live journey accumulation evidence
remain part of the open HIS-001 work.

### Execute JNY-001 journey summary and energy email pilot

**Completed work package:** [JNY-001 — Journey Summary and Energy Email Pilot](../project/sprints/JNY-001.md)

**Objective:** Add an optional qualifying-journey email centered on consumed net
battery energy, while preserving explicit user consent, bounded AWS cost and
measured firmware resource margins.

**Current status:** The deployed preference API and hosted portal expose the
default-off `journeyEmailEnabled` opt-in. The repository backend now implements
a backward-compatible telemetry estimate, stable delayed journey completion,
idempotent email delivery and an additive firmware-counter priority path. The
backend and matching portal wording are deployed, and physical journey emails
with plausible telemetry-estimate values were received. The new hard
Standard-CAN charge boundary exposed one false split during continuous movement.
The deployed backend now rejects plug/charge assertions while movement is newer
than two minutes unless speed zero was observed. The matching REV8 firmware makes
Standard-CAN V1/V2 exclusively authoritative by suppressing Display-CAN `0x603`
and `0x604`; N16 and XIAO builds pass, while OTA installation and a repeat road
observation remain open. An independent
30-minute inactivity fallback for a missing terminal signal is also deployed;
its physical no-coverage garage observation remains open. Multi-journey energy
calibration and cost evidence remain open. REV11 now implements the RAM-only
drawn/regenerated Wh counter for nanoESP32-C6-N16 with 60-second and journey-end
checkpoints. The final N16 build uses 58,600 bytes RAM and 1,377,732 bytes flash;
XIAO keeps the counter disabled and passes its 85% OTA-slot gate at 83.40%.
Backend freshness fallback, physical runtime-heap observation and a controlled
road comparison remain the rollout gates. The first REV13 comparison showed that
the final firmware checkpoint can follow the charge-boundary topic. The
repository backend now seals immediately, waits at most 15 seconds for a complete
fresh counter and otherwise retains the telemetry-estimate fallback for older
firmware. The isolated Notification Lambda update is deployed and healthy;
positive road validation remains open. A following 10 km journey delivered its
final firmware checkpoint about 5 minutes 40 seconds after the telemetry summary.
The repository now gives normal `speed_zero` completions a further bounded
ten-minute firmware wait after stop confirmation, without delaying timeout or
exclusion decisions. The isolated Notification Lambda update is deployed and
healthy. A later 47 km journey exposed a separate payload-contract defect:
REV13 published the counter ID as bare text although the Notification Lambda
required JSON. REV14 publishes a quoted JSON string; the deployed backend also
accepts the narrowly validated legacy ID only on that topic, so already deployed
REV13 devices are immediately compatible. Both C6 builds, 74 notification tests,
six firmware counter contract tests and a live REV13-format probe pass. Physical
journey validation remains open.

A subsequent REV14 drive isolated the remaining fallback cause as DynamoDB
session contention during a burst after weak/mobile-to-Home connectivity. The
Journey state previously shared one optimistic record with charging and summary
updates, and some counter fields exhausted four lockstep retries. The repository
now migrates Journey state into a namespaced per-vehicle item within the same
table and uses twelve bounded jittered retries among Journey topics. Existing
active/cache state remains compatible and the scheduler can migrate it without a
new signal. All 81 notification tests and syntax validation pass; AWS deployment
is complete and a synthetic isolated-session create/read/cleanup smoke test
passes. Physical recovery validation remains open.

A later short REV14 trip followed by immediate charging showed that its complete
firmware checkpoint arrived about 6 minutes 45 seconds after the email during
the mobile-to-Home transition. The former 15-second charge-boundary grace is now
ten minutes: sealing remains immediate, complete fresh counters finish early,
and older or delayed firmware retains the telemetry fallback after the bound.
All 82 notification tests pass. The isolated Notification Lambda update is
deployed and reports `Active`/`Successful`; road validation remains open.

The 49 km History also showed a 13-minute 52-second intermediate stop that was
incorrectly reopened because the optional firmware wait extended beyond the
ten-minute journey boundary. The repository now finalizes the old journey before
accepting resumed movement after ten stop minutes, then applies the same movement
sample to a new journey. The extra counter wait remains available only while the
vehicle stays stopped. All 80 notification tests pass; the isolated Notification
Lambda update is deployed and healthy. Road validation remains open.

Three Pioneer summaries on 2026-09-07 exposed the remaining firmware-side
boundary mismatch: two journeys entered charging before a final local checkpoint
was available, while another was finalized when the next real journey began.
REV17 now seals and prioritizes the N16 counter immediately on fresh Standard-CAN
plug or charging state. `Speed = 0` only starts a candidate; sealing occurs after
ten continuous stopped minutes. A sealed final triplet must publish successfully
before later movement replaces its counter identity. N16 and XIAO builds pass;
the deployed firmware/backend path is accepted for the MOT pilot. A rare
mobile-to-Home connectivity transition may delay or reorder the final counter and
charging boundary; this documented residual risk is accepted and any material
recurrence becomes a separate reliability work package.

### Execute SPR-0005 beta readiness and portal onboarding

**Active sprint:** [SPR-0005 — ESP32-WROOM Beta Readiness and Portal Onboarding](../project/sprints/SPR-0005.md)

**Execution model:** Credential safety and WROOM build/device evidence run in
parallel with ONB-001 authorization/onboarding. Both lanes converge at the beta
release gate; neither substitutes for the other.

### Prepare the ESP32-WROOM beta release

**Objective:** Deliver a small number of ESP32-WROOM devices, with or without GPS,
to beta testers with the essential setup, diagnostics, recovery and support
documentation.

**Dependencies:** Reproducible firmware builds, supported firmware-environment
definition, device provisioning procedure, security review and a beta support
runbook.

**Expected outcome:** Individually identifiable devices can be provisioned,
recovered and supported without sharing credentials.

**Current workstream:** SPR-0005.A through SPR-0005.D.

### Implement portal user and device onboarding

**Objective:** Add secure account onboarding, device claiming and per-user vehicle
authorization to the portal website and backend.

**Scope boundary:** This is a portal/backend capability. It must not be implemented
as an Internet-facing extension of the firmware's local WebUI.

**Required design work:**

- canonical identity model for user, vehicle, device, Thing and certificate;
- server-side `UserVehicleAccess` or equivalent authorization store;
- authorization on REST list/snapshot routes and WebSocket subscriptions;
- invitation or controlled beta account creation;
- one-time device claim/bootstrap mechanism;
- recovery, replacement, ownership transfer and revocation;
- audit events and support-safe diagnostics.

**Current status:** Authentication, telemetry APIs, controlled ownership and the
B2 claim flow are deployed and two-user validated through the hosted pilot portal.
Transfer/replacement, public registration and production release controls remain
open.

**Current workstream:** ONB-001 within SPR-0005.

**Active slice:** ONB-001.B2 is deployed and functionally validated. B3 lifecycle
implementation remains open and is explicitly outside `v1.0.0-rc.1`. Retained legacy
ownership still uses the bounded compatibility guard until a reviewed migration
is required by fleet growth.

## Medium priority

### Restore secure local MQTT and Smart-Home integration

**Completed private-pilot work package:** [MQTT-001 — Secure Local MQTT Integration](../project/sprints/MQTT-001.md)

Restore local MQTT as an optional transport only with verified TLS and dedicated
broker authentication. Plaintext MQTT, anonymous access, trust bypass and reuse
of AWS IoT credentials are prohibited. The implementation must remain independent
from MOT Cloud and ABRP, publish only to the exact vehicle namespace and preserve
CAN/runtime operation during broker failure.

Implement and physically qualify C6 N16 first. ioBroker is the primary real test
consumer; Home Assistant must use the same state schema, with optional Discovery
topics treated only as a later metadata layer. Location topics require a separate,
default-off opt-in performed by the owner through the authenticated local adapter
UI, including retained-topic cleanup when consent is revoked.

Preserve the same shared client for the intended 16 MB T-SIM7670G-S3 target and
require secure MQTT over both WiFi and the mobile network. Its implementation and
acceptance are parked until the hardware decision is final and are not an initial
C6 completion gate. The first C6 repository slice now implements default-off
TLS-only MQTT, dedicated username/password or mTLS authentication, separate
credential storage, canonical retained telemetry and local owner-controlled
location consent. All 60 focused C6 tests and both maintained C6 builds pass; the
XIAO compatibility image remains below its 85% gate. The first real
username/password connection through verified TLS to an ioBroker broker and
receipt of vehicle telemetry passed on 2026-09-15. Adapter restart, broker
stop/start, online/retained/freshness inspection, wrong-credential/trust negative
checks and automatic reconnect subsequently passed. Full topic/location consumer
acceptance for the private ioBroker/MySQL/Grafana workflow was accepted on
2026-09-16, closing the bounded sprint scope. Exact namespace denial, mTLS,
location-consent cleanup, certificate/OTA recovery, extended outage isolation,
Home Assistant mapping and soak acceptance remain deferred follow-up gates. The
LilyGO/mobile extension remains parked.

### Execute the bounded LilyGO mobile dual-CAN pilot

**Active work package:** [LG-CAN2-001 — LilyGO Mobile Dual-CAN Pilot](../project/sprints/LG-CAN2-001.md)

Retain the three available LTE-capable LilyGO adapters for flexible field pilots
by adding an Adafruit MCP2515 receive-only CAN2 input. Repository implementation
and the `T-A7670X-AWS` build pass at 77.4% of each enlarged OTA slot. Controlled
USB partition migration and bench discovery pass; simultaneous dual-bus vehicle
reception remains a hardware gate and WiFi/LTE switching passed on a road test.
The measured OTA margin supports a bounded, default-off 128 KiB SOC/Speed cache
follow-up under the separate `pioneer-lilygo` identity. This sustain-only package
does not change the C6 strategic target.

**Active bounded extension:** [LG-S3-001 — T-SIM7670G-S3 Firmware Pilot](../project/sprints/LG-S3-001.md)

Prepare the newly available N16R2 board using the shared full LilyGO feature set,
an isolated `pioneer-sim7670` default identity and board-specific SIM7670/GNSS/CAN
integration. Source/build qualification is complete; perform the listed bench and
vehicle gates before treating LTE TLS, GNSS or dual-CAN as physically accepted.

### Simplify maintained firmware environments

Maintain one firmware line per board. The standalone GPS test environment is
retired and removed. Continue by stopping treatment of pre-AWS environments as
separate product firmware generations. Preserve AWS IoT as a normal configurable
feature while keeping local standalone operation.

### Revalidate the current repository revision

Run controlled offline builds first, followed by isolated static/backend tests,
read-only AWS inventory and explicitly approved hardware tests. Record evidence
against the exact commit and environment.

## Completed reference

- [DASH-SCROLL-001](../project/sprints/DASH-SCROLL-001.md) keeps the desktop
  sidebar fully reachable in short Safari viewports through an independent
  scroll region; hosted desktop and smartphone acceptance passed on 2026-09-28.
- [NTF-FIX-001](../project/sprints/NTF-FIX-001.md) reconciled the stored
  notification email-confirmation state with SNS and passed hosted portal
  acceptance on 2026-08-20.
- [C6-SVC-001](../project/sprints/C6-SVC-001.md) completed shared ABRP and local
  onboarding parity, N16-AWS OTA/runtime acceptance and the strict XIAO 4 MB
  compatibility gate on 2026-08-11. XIAO vehicle/AWS hardware equivalence remains
  explicitly outside that completion claim.
- [WIFI-001](../project/sprints/WIFI-001.md) completed preferred Home-WiFi,
  Mobile fallback, automatic Home return and protected-AP recovery on C6.
- [NTF-001](../project/sprints/NTF-001.md) completed the bounded charging/SOC
  email and authenticated portal-settings pilot; SMS is deferred.
- [FW-SEC-001](../project/sprints/FW-SEC-001.md) completed the unique local
  administration, protected recovery and authenticated OTA boundary on WROOM and
  LilyGO. C6 carries its separately validated successor implementation.
- [C6-PH-001](../project/sprints/C6-PH-001.md) completed N16 local administration,
  recovery/OTA and runtime hardening plus XIAO compatibility validation on
  2026-08-07. Extended soak and production hardware qualification remain backlog.
- [C6-001](../project/sprints/C6-001.md) closed the bounded N16 dual-CAN
  WiFi/AWS pilot qualification on 2026-08-06.
- [WEB-001](../project/sprints/WEB-001.md) delivered the repository-owned public
  landing page; the maintainer deployed and validated it on desktop and smartphone
  on 2026-08-05.
- [WEB-002](../project/sprints/WEB-002.md) refreshed that public landing page and
  poster for the MOT Platform/MOT Lite product family, secure local MQTT and the
  local journey journal; manual deployment and desktop/smartphone acceptance
  completed on 2026-09-24.
- [`v1.0.0-rc.1`](../project/sprints/V1.0.0-RC.1.md) completed the repository and
  documentation consolidation and was published on 2026-08-04.
- REL-001 is complete and forms the validated predecessor baseline for
  [`v1.0.0-rc.1`](../project/sprints/V1.0.0-RC.1.md).
- DOC-001 is complete. Current owner pages now replace its intermediate migration
  and classification records.

## Parked reference

- [LTE-001](../project/sprints/LTE-001.md) preserves the functionally validated
  LilyGO A7670 WiFi/LTE baseline. Extended production qualification is parked;
  near-term firmware development is limited to the shared ESP32-C6 line.

## Completion policy

Work only moves to `CURRENT_STATUS` when it is present in the current code and has
appropriate validation evidence. Deferred opportunities move to
`ENGINEERING_BACKLOG`; historical implementation detail belongs in Git history.

## Related documents

- [CURRENT_STATUS.md](CURRENT_STATUS.md)
- [ENGINEERING_BACKLOG.md](ENGINEERING_BACKLOG.md)
- [SELF_REVIEW.md](SELF_REVIEW.md)
