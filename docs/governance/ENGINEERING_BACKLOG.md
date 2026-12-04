# Engineering Backlog

**Project:** Microlino Open Telemetry (MOT)

**Status:** Active

**Audience:** Maintainer and contributor

**Governance Version:** 1.0

**Last reviewed:** 2026-11-09

This backlog contains relevant work that is not part of the immediate active
delivery. Moving an item into `WORK_ORDER` requires an explicit priority decision.

## C6 N16 BLE, Wi-Fi and TLS resource interaction

Investigate intermittent AWS connection failures and potential interactions
between BLE display traffic, sensor scanning, Wi-Fi transitions and TLS.
Track heap allocation and lifetime, fragmentation, and concurrent access
to shared network clients and buffers across tasks.

Pioneer on REV74/REV77 and B.025 on REV77 showed repeated `rc=-2` and TLS
`-1` failures after about 18 seconds, including attempts with the display
disconnected. B.025 also completed cold starts and both hotspot transitions
with the display connected. A restart restored AWS in some runs. The logs
do not establish a BLE, heap or TLS root cause. ABRP TLS heap stability is
tracked separately in [Work Order](WORK_ORDER.md).

Capture Runtime Diagnostics before a reboot or opening USB serial. Compare
successful and failed runs on the same adapter and network. Record BLE scan
and connection timing, Wi-Fi and DNS/TCP/TLS/MQTT milestones, total free heap
and largest allocatable internal block at each stage, and which task owns
each network client. Include cold start and repeated reconnect tests.

If the measurements point to a limitation of the current Arduino-ESP32
stack, evaluate a bounded prototype using native ESP-IDF on the same hardware
and compare reconnect reliability, memory use and BLE/Wi-Fi coexistence.
Assess parity for receive-only CAN, MOT Display, AWS/MQTT, WebUI, OTA and
persistent data before deciding whether to migrate.

## Production data-use and privacy terms

Before the production/public go-live after the MOT pilot phase, define and publish a versioned
data-use/privacy disclosure for MOT. It must identify the responsible party and
contact path and explain purposes, lawful/consent basis as applicable, telemetry
categories, recipients/processors, storage regions, security, retention,
aggregation/anonymization limits, user rights, withdrawal and deletion behaviour.

Onboarding must present the applicable version before activation of optional
cloud analytics and record the user's decision and timestamp without bundling it
silently into unrelated email or service settings. A changed material purpose or
retention rule requires a new version and an explicit migration/re-consent
decision. The wording must distinguish truly anonymous monthly fleet totals from
pseudonymous or small-cohort data that can still be linked in practice.

Coordinate this gate with
[FLEET-EFF-001](../project/sprints/FLEET-EFF-001.md), account deletion,
vehicle/adapter reassignment and the future production onboarding flow. No
production fleet-efficiency claim may rely on activity collected outside the
accepted disclosure/policy boundary.

The deployed pilot option `Deine Fahreffizienz im Vergleich zur Community` needs
explicit post-pilot opt-in, retention and account-withdrawal deletion wording
because its private monthly user total remains personal data even when the
comparison baseline is anonymous. The pilot already enforces at least three
other active vehicles, ten journeys and 100 km, a 5 percent neutral band and
leave-one-out community totals. Reassess those thresholds before production.
The API and UI expose only both absolute kWh/100 km values, their difference,
period and availability state; SOC and battery capacity remain excluded.

## Cloud-managed firmware updates

The accepted product boundary, target identities, rollout order and release gates
are defined in [Remote device management and product firmware targets](../architecture/remote-device-management.md).
New platform work targets MOT/C6 N16, MOT Pro/LilyGO S3 N16 and MOT Lite/WiCAN;
WROOM, XIAO and the older 4 MB LilyGO are excluded from this new scope.

[REMOTE-OTA-001](../project/sprints/REMOTE-OTA-001.md) is now the active first
implementation slice. It is limited to one controlled MOT/C6 N16 reference unit
and its bonded A/B-capable 1.85C display. AWS control-plane resources remain an
isolated, default-disabled element, while device work proceeds under separate
experimental build identities until a later integration gate. This moves the
N16 mechanism into `WORK_ORDER`; expansion to MOT Lite, MOT Pro or fleet rollout
remains backlog scope.

[FW-CHECK-001](../project/sprints/FW-CHECK-001.md) is a proposed, not-started
informational portal check. It would add an exact platform/board/firmware-target
identity contract and compare the installed version with a target-specific,
versioned release manifest. It deliberately excludes downloads, portal-triggered
updates and remote OTA. Start requires a separate prioritization decision and a
defined owner/generation step for the manifest.

The firmware already supports local WebUI OTA, but remote OTA additionally
requires signed artifacts, integrity verification, rollout controls, rollback,
device status reporting and recovery procedures. REMOTE-OTA-001 evaluates AWS
IoT Jobs without authorizing a productive rollout.

## AWS IoT fleet operations

Design fleet provisioning, certificate rotation, revocation, device replacement
and ownership transfer. Continue to prohibit a shared operational certificate for
multiple deployed devices.

## GPS-derived UTC for offline History cache

Validate and harden the existing GPS system-time path as an optional independent
UTC source for the SOC/Speed offline cache. `MotGps` already accepts valid GNSS
date/time, calls `settimeofday()` and thereby feeds the same system clock consumed
by the cache. GPS remains recommended rather than required: NTP and uninterrupted-
power operation are valid for no-GPS adapters such as B025.

The Pioneer offline cold-start proof passes: GNSS set system UTC before any
network connection and the resulting SOC/Speed cache replay completed. Remaining
hardening requires rejection of stale or implausible receiver time plus
deterministic precedence and drift handling between
NTP and GPS, and cold-start/outage tests. The cache interface may receive only
validated UTC and validity metadata. Coordinates, routes and raw location fixes
must never enter the local journal or History Backfill envelope.

## Notification follow-ups

The bounded email/portal work was completed in
[NTF-001](../project/sprints/NTF-001.md). Preserve the following later extensions
outside that completed cloud pilot:

- charging-stop-before-target detection and controlled SMS rollout are now active
  in [NTF-002](../project/sprints/NTF-002.md);
- observe whether the deployed 45-second continuous-charging qualification is
  sufficient across vehicles and chargers. The first real startup oscillation
  justified the gate; collect further traces before changing its duration;
- retain a hard server-side rate boundary for any later SMS rollout. Ladestopp is
  limited to one delivery per user, vehicle and plugged session; SMS additionally
  needs spend limits and alarms before activation;
- web push and application-native channels;
- direct SMTP or another notification path for modules intentionally operated
  without AWS;
- an optional GPIO target-SOC output for external local automation;
- fleet-wide policies and support/operator notification administration;
- automatic per-user cost allocation, chargeback, invoicing, tax handling and
  payment collection.

AWS continues to bill the project account. NTF-001 may retain provider message IDs,
delivery counts and actual SMS costs so later allocation remains possible, but it
must not imply that end-user billing is implemented.

### Offline journey completion and delayed delivery

[JNY-OFFLINE-001](../project/sprints/JNY-OFFLINE-001.md) is an active
firmware/backend reliability sprint. It addresses journeys that occur while the
C6 adapter has CAN data but no Internet connection. A separate bounded local
journey journal would upload compact completed summaries after reconnect; an
idempotent AWS path would then apply current authorization and notification
preferences before updating journey email, daily corrections, dashboards and
long-term statistics exactly once.

The existing `CACHE-001` SOC/Speed Backfill remains History-only and must not be
replayed through the live notification state machine. The existing local cache
flag controls both internally separate journals. Rollout follows firmware
distribution; AWS distinguishes versioned topics/schemas and uses one global,
default-off Journey-backfill kill switch without a vehicle allowlist.

## Local-first adapter and display product scope

**Priority:** Medium.

Evaluate which MOT core functions are useful and feasible in a self-contained
product consisting only of the vehicle adapter and a local MOT Display. Review
which functions currently calculated or coordinated in AWS could instead run
authoritatively on the adapter and be supplied to the display over the existing
encrypted local connection. The evaluation must distinguish live vehicle
functions, bounded local history and derived values, settings, alarms and
functions that inherently require cloud identity, cross-device aggregation or
remote administration.

Define a credible product boundary in which the adapter and display remain
useful without continuous AWS or MOT Portal access. As an optional reduced-cloud
variant, assess whether AWS and the MOT Portal are needed only for configuring
and sending alarms through channels such as SMS and email. Document the required
local storage, time source, calculation ownership, recovery and update behavior,
resource limits, privacy implications and user-visible degradation during an
Internet outage. Avoid duplicating competing calculations across adapter and
cloud without an explicit authority, versioning and reconciliation contract.

The result should be a prioritized function matrix for local-only, optional-cloud
and cloud-required operation, together with the adapter/display resource and
protocol impact and a recommendation for a bounded implementation work package.
Do not weaken the existing receive-only CAN boundary, authenticated local
administration, encrypted display link or notification destination verification
and rate/spend controls.

## Portal user and administrator settings

Build a coherent authenticated portal settings area as user-configurable services
grow. NTF-001 is the first bounded self-service slice: each user manages notification
preferences and separately verified destinations for each authorized vehicle.

Later user settings may include account presentation preferences, time zone,
privacy/retention choices and other per-vehicle services. Define one versioned API
and storage model rather than adding unrelated settings to Cognito attributes or
static portal configuration.

RNG-SET-001 adds the first non-notification preferences to the existing compact
settings card: full-range basis and desired SOC reserve. As a follow-up, move the
growing settings surface to a dedicated authenticated page with preserved vehicle
selection and an explicit button back to the standard dashboard page. Keep the
same versioned per-user/per-vehicle storage contract during that layout change.

Before changing the personal range-learning formula, collect comparable field
evidence from several pilot vehicles with different battery capacities and usage
profiles. Record configured full-range basis and SOC reserve, distance and SOC
consumption per accepted segment, learned and fixed-SOC forecasts, temperature
and relevant heating/air-conditioning use. The first `xrpioneer2` review produced
151.2 km over 93 consumed SOC points and therefore a fully learned 162.6 km
100%-equivalent despite its configured 120 km basis; one short 8 km / 3 SOC-point
segment was noisy but did not explain the overall result. Keep the deployed
formula unchanged while gathering evidence. After the cross-vehicle review,
decide explicitly whether small segments need stronger weighting limits, whether
confidence should increase more slowly, or whether the learned value needs a
vehicle/battery-specific bound relative to the configured basis.

### Cloud-derived range profile on MOT Display

Return the optional learned range forecast to an AWS-connected adapter as a
small vehicle-scoped profile rather than repeatedly sending one SOC-specific
kilometre value. The versioned payload should contain an effective kilometres
per SOC point, target/reserve SOC, confidence, calculation timestamp, expiry and
monotonic revision. The adapter validates vehicle identity, bounds, revision and
age, persists only a last-known-good profile, and combines it with the current
local SOC. Missing, expired or rejected cloud state falls back immediately to
the current fixed local calculation.

The portal resolves these values through the active OWNER-to-vehicle mapping,
but the resulting operational profile belongs to that vehicle and adapter, not
to a display. The adapter therefore persists the last validated profile in its
own NVS and supplies it to whichever compatible display is currently bonded.
The display keeps only the fresh BLE record in RAM. AWS Device Shadows remain a
candidate for a later general remote-configuration model; this bounded first
increment uses one retained, vehicle-scoped topic instead.

Carry the accepted result to displays in a new optional BLE record instead of
changing fixed `TelemetryV1`. Include range, target SOC, source and bounded age.
New displays prefer a fresh cloud record and render its fine `bis N%` source
label in green; older displays and mixed-version pairs continue using the local
estimate. This work needs cloud/adapter/BLE/display tests and is independent of
the portal OTA transport sprint.

Add a canonical vehicle profile for technical metadata that survives claims,
owner changes and adapter replacement. Its first field should be the declared
traction-battery capacity in kWh (`batteryCapacityKwh`), with schema version,
source and update timestamp. Capture it during administrator vehicle
provisioning or claim issuance and expose it in the later onboarding admin UI.
The one-time claim may carry a snapshot for audit, but must not be the only
storage location because it expires; the per-user range basis likewise remains a
separate preference. A local CAN wizard may suggest or report the value, but CAN
profile selection alone must not silently infer battery capacity unless that
mapping is explicitly validated for the vehicle variant.

Administrator functions must remain a separate least-privilege surface. A future
admin UI may expose inventory, invitation/claim state, roles, delivery health and
bounded support actions, but must not reveal device credentials or plaintext user
contact destinations by default. Every administrative mutation requires explicit
authorization and an audit record.

### Service entitlements, subscriptions and isolated staging

Implement the service-freigabe model defined in
[Service entitlements and automatic activation](../architecture/service-entitlements.md)
together with the future subscription model and central administration portal.
An administrator or subscription may grant History, cache Backfill, email, report
or SMS services before the user has supplied a destination. A granted service
must activate automatically only after its user/device configuration and all
technical verification, country, rate and spend prerequisites are satisfied.

Do not retrofit this as an incomplete preference or destination record in the
running pilot. `/motbeta/` is not a fully isolated backend. The first delivery
slice is therefore a genuine staging environment with separate identity, data,
API, notification and IoT test boundaries. The current pilot procedure remains
authoritative until staged entitlement evaluation, migration, rollback and
cross-user delivery-isolation tests pass.

### Language-aware verification and notification messages

Extend the portal's supported German, English, French and Italian locales to the
complete transactional communication path. Store an explicit preferred
communication locale per user or notification preference instead of relying on
the browser language present during one session. Apply it consistently to account
and destination verification, email and SMS confirmation flows, SOC/range and
charging-stop alerts, and journey, charging and daily summary emails.

Localize subjects, message bodies, action labels, expiry and support text, dates,
times, decimal formatting and units without mixing languages inside one message.
Define and test one deterministic fallback when the requested locale or template
version is unavailable. A locale change must affect future messages without
invalidating an existing verified destination, and queued/retried deliveries must
have an explicit policy for whether they retain the original locale snapshot or
use the current preference.

Review provider-owned messages separately. In particular, determine whether the
AWS-managed SNS email-subscription confirmation can meet the localization and
branding requirements; if not, replace that user-facing verification step with a
tokenized MOT-controlled flow using the approved email-delivery architecture.
Keep verification tokens single-purpose, expiring and non-disclosing, preserve
recipient isolation and rate limits, and add per-locale rendering, delivery and
fallback tests in the isolated staging environment before production rollout.

### Pilot handoff and vehicle presentation

Turn the controlled beta onboarding procedure into a short user-facing handoff
flow while preserving the administrator security boundary. The pilot package
should include a one-page setup guide, a protected support route and an explicit
handoff checklist for local AP setup, administrator password, WiFi, CAN1 profile,
first AWS publication, account invitation, claim consumption, History enablement
and notification opt-in.

The handoff must spell out **AP** once as **WLAN/WiFi Access Point** and give the
non-technical local connection sequence explicitly: connect a laptop, smartphone
or tablet to `MOT-xxxx` using the protected inventory password, open
`http://192.168.4.1`, then authenticate as `setup` with that password. Account
invitation may run before or in parallel with device preparation; the workflow
must present an account without a vehicle as a valid intermediate state.

### Unified local setup and first-run wizard

**Completed (2026-08-25):** Implemented for both C6 targets and accepted through
repeated factory-first-run testing on B025 plus configuration-preserving firmware
updates on B021, B023 and B024. The reproducible onboarding guide and one-page
pilot handout describe the resulting workflow. See
[ONB-UX-001](../project/sprints/ONB-UX-001.md).

Harden the C6 local first-run journey around one coherent WebUI shell. Today the
one-time `setup` page establishes the `admin` credential, while the wizard links
to a separate full configuration form. Saving WiFi there reboots the device; a
successful station connection then stops the fallback AP and removes the known
`192.168.4.1` route before the user has completed the wizard. Reconnecting later
also changes the required username from `setup` to `admin` without enough
in-product guidance. The implementation works technically but is not suitable as
a standard-user handoff.

Required behavior:

- keep `setup` as a one-time credential transition and explain before reboot that
  all subsequent authentication uses `admin` plus the newly chosen password;
- render first-run steps and later configuration from the same settings sections
  and save handlers, rather than sending the user into a disconnected initial
  configuration screen;
- automatically launch the wizard only while onboarding is incomplete, persist
  the last completed step across every required reboot and resume there;
- keep the WPA2-protected AP and `192.168.4.1` available while onboarding remains
  incomplete, even when Home or Mobile WiFi connects; stop that extra AP after
  explicit completion under the normal bounded stability rule;
- explain on the WiFi step that the protected `MOT-xxxx` hotspot remains active
  during onboarding, normally becomes inactive after completion when Home or
  Mobile/WiFi2 is connected, and automatically returns when neither configured
  station network is reachable;
- after every network-changing save, show what will reboot, which credential to
  use, and all available reconnection routes without displaying a secret;
- show a dynamic handoff notice on the final wizard page. When the station is
  connected, identify the active profile as Home or Mobile/WiFi2, display its
  escaped SSID and current local IP address, and state that future access normally
  uses that network. Never render a configured-but-inactive SSID as the current
  connection and never display either WiFi password;
- on that same page, explain the fallback: if neither Home nor Mobile/WiFi2 is
  available, the protected `MOT-xxxx` hotspot becomes active and local
  configuration is reachable again at `http://192.168.4.1` using the `admin`
  credential;
- after completion, route `/` to normal status/configuration and offer an
  explicit, authenticated **Run setup wizard again** support action without
  reverting the local administrator credential.

Acceptance must cover first Home WiFi, first Mobile/WiFi2 profile, an unavailable
configured network, station success during onboarding, reboot/resume at every
network-changing step, explicit completion and a later configuration change. It
must confirm that the temporary AP extension ends after completion and does not
weaken the existing authentication or same-origin mutation checks. UI acceptance
must additionally verify correct active-profile/SSID/IP display, the offline
fallback wording and suppression of all stored network secrets.

Add a user-editable portal display name or alias for each authorized vehicle.
Changing it must not alter `vehicleId`, Thing name, device identity, certificate
scope or authorization records. Until this exists, keep the readable name in the
protected inventory and show the stable `vehicleId` where ambiguity matters.

Improve onboarding feedback so an administrator can distinguish, without exposing
telemetry values, between an unknown inventory record, missing first publication,
an existing owner and a claim that is ready to issue. Review the generic Cognito
invitation/verification mail text and brand it only through supported, maintained
configuration rather than instructions that could weaken account verification.

Define a repeatable acceptance-test cleanup for temporary pilot accounts and test
adapters. It must preview and separately handle Cognito identity, ownership/access,
claims, notification subscriptions/preferences, History, live State, inventory,
Thing/certificate and local device configuration. A factory reset alone must never
be described as cloud-account or ownership cleanup.

### Unified onboarding administration tool

Replace the current combination of AWS CLI procedures, the B1 helper and the
small portal claim form with one reviewed least-privilege administrator tool. It
may be a separate portal surface backed by dedicated administrator APIs, but must
not extend the firmware WebUI or expose AWS credentials to the browser.

Required capability slices:

- invite a Cognito user, show confirmation state and safely resend or cancel an
  unconfirmed invitation;
- display `sub`-based account identity without treating the email address as an
  authorization key;
- register and inspect the relationship between inventory `deviceId`, logical
  `vehicleId`, IoT Thing, certificate ID and firmware/hardware profile;
- show whether real telemetry state exists before enabling claim issuance, with a
  clear explanation for the current `vehicle_not_provisionable`/404 condition;
- issue, expire and revoke single-use claims while never logging or retaining the
  plaintext proof after its one-time display;
- show canonical ownership and access projections, detect legacy B1 records and
  prevent a second active `OWNER`;
- support reviewed email change on the same Cognito `sub` separately from a true
  new-account ownership transfer;
- implement B3 replacement, loss, recovery, retirement and ownership transfer
  with certificate rotation and resumable lifecycle checkpoints;
- provide a narrowly scoped test-data cleanup preview by topic class and time
  window, including separate State/History counts, explicit confirmation and a
  post-delete republish check;
- terminate revoked live sessions and run REST/WebSocket isolation checks;
- produce privacy-safe audit evidence and an exportable support summary without
  email addresses, tokens, claim proofs, private keys, WiFi secrets or telemetry
  values.

The definitive workflow must remove routine user–MOT ping-pong: after the
administrator has prepared inventory and policy approvals, the tool guides the
user through account confirmation, local device setup, claim consumption and
optional notification verification without requiring a separate administrator
message between ordinary steps. It must track prerequisites independently so
account activation can precede device onboarding and History, email or SMS can
be enabled later without restarting the process. Only exceptional, security-
relevant or failed states are handed to an administrator.

The tool must plan read-only by default, require an explicit apply step for every
mutation, use conditional writes, remain idempotent across retries and expose
effective AWS state rather than trusting stale stack parameters. Destructive
actions must resolve exact records first and must not offer an unrestricted
free-form DynamoDB deletion surface.

### Portal-led adapter management and self-service claim

Replace static portal mappings such as `vehicleId -> Thing name` with one
authoritative server-side adapter registry. This is the missing management layer
between the existing user/vehicle authorization, physical inventory and AWS IoT
identity. It must represent the relationship between `deviceId`, `vehicleId`,
Thing, certificate, hardware/firmware target and lifecycle state, and permit at
most one active operational adapter per vehicle. Portal APIs resolve the active
Thing from the authorized `vehicleId`; browsers must not supply or authorize a
Thing name. Adapter replacement, loss, recovery, revocation and ownership
transfer remain conditional, audited lifecycle operations.

Use that registry to make onboarding of a prepared adapter as portal-led and
self-service as possible. Factory or provisioning work may establish the device
identity, individual certificate, inventory record, supported product profile
and a sealed, expiring, single-use activation proof in advance. After account
confirmation, the user should be able to enter or scan that proof, select or
create the permitted vehicle, complete local network and vehicle setup, and
consume the claim without a routine administrator action or a separate message
between normal steps. The backend must atomically verify unused proof, inventory
state, Thing/certificate binding and ownership uniqueness before creating the
OWNER assignment. An administrator is required only for exceptional states,
policy approval, conflict, transfer, loss/recovery or failed security checks.
Do not place a reusable credential, private key or non-expiring ownership token
on a device label or in the portal.

Adapter management should also provide a versioned settings synchronization
model instead of moving every local setting unconditionally into the cloud:

- adapters without MOT Portal/AWS remain fully usable and locally configurable;
- local administrator and WiFi secrets, device private keys, certificates and
  unrestricted endpoints never synchronize through the portal;
- approved non-secret settings are classified as local-only, portal-syncable or
  centrally managed, with explicit authority and deterministic conflict rules;
- syncable settings use desired/applied/reported revisions, validation, an
  acknowledgement and a previous-known-good value; offline local changes remain
  valid and reconcile after a later connection rather than blocking operation;
- the portal shows last applied revision, freshness, source and conflicts, and
  never implies that an offline or local-only adapter has accepted a change;
- ownership/Thing reassignment and certificate provisioning are lifecycle
  operations, not ordinary settings synchronization.

Initial sync candidates may include bounded reporting intervals, optional-service
choices, cache limits, release channel, display preferences and validated vehicle
metadata. WiFi credentials, the local admin credential, ABRP/MQTT secrets and
other sensitive local configuration stay local unless a later separately
reviewed encrypted provisioning design explicitly adds them. Align this work
with the remote-configuration contract in
[Remote device management and product firmware targets](../architecture/remote-device-management.md)
and the unified onboarding administration tool above. Delivery should be split
into bounded increments: registry/read API, portal resolution and removal of
static mappings; prepared-device self-service claim; then optional settings
synchronization and lifecycle administration.

### User-controlled vehicle deactivation and deletion lifecycle

Add an authenticated owner workflow that clearly separates reversible visibility
from authorization revocation and irreversible data deletion. The current portal
does not let a user deactivate, unlink or delete a vehicle; controlled beta
operators can only revoke an access projection. A `REVOKED` assignment removes the
vehicle from the normal list but does not delete ownership, telemetry, History,
notification settings, the IoT Thing or device credentials.

Required product semantics:

- **Hide:** a per-user presentation preference that removes a vehicle from the
  default selector without changing ownership, live access or device ingestion;
- **Deactivate/unlink:** an owner-confirmed, reversible lifecycle transition that
  removes REST/WebSocket access and notification delivery, terminates live
  sessions and defines whether the device may continue ingesting telemetry;
- **Delete data:** a separately confirmed request with an explicit preview for
  current state, History, locations, notification preferences/events and audit
  retention; never infer this from hiding, logout, factory reset or unlinking;
- **Retire device/vehicle:** an administrator-reviewed B3 operation that deactivates
  certificates, preserves required audit evidence and prevents silent identity
  reuse;
- **Restore:** a conditional, audited reactivation path that rejects a new owner,
  retired identity or unresolved transfer instead of overwriting lifecycle state.

The portal must explain consequences and retention before confirmation, require
recent authentication for destructive requests, use generic non-enumerating
errors, and remain safe under retries. Ownership, access, device ingestion,
History allowlisting and notification delivery must use one coherent lifecycle
contract so a vehicle cannot disappear from the selector while continuing
unexpected emails or remain visible through an existing WebSocket connection.

## Portal roles and vehicle sharing

The first controlled `VIEWER` sharing slice is implemented in the repository:
REST and WebSocket read paths accept only explicit active `OWNER` or `VIEWER`
roles, while a guarded administrator tool atomically grants/revokes viewer access
with an audit record and preserves exactly one owner. Deployment and the first
hosted two-vehicle acceptance remain open.

Later evaluate owner self-service, temporary sharing and least-privilege support
access. Avoid encoding vehicle ownership solely in Cognito attributes.

Manual duplicate ACTIVE owner assignments remain prohibited.

## Authentication session lifecycle

Add a reviewed refresh-token and reauthentication strategy. The current portal
clears expired sessions and requires a new login.

## Portal hosting migration

Before public self-registration, material pilot growth or a general-public portal
release, evaluate migration of only the static dashboard from shared hosting to a
controlled AWS static-hosting path, initially a private S3 origin behind
CloudFront. Retain the landing page and unrelated website content on the existing
hosting unless a separate need justifies moving them.

The objective is to remediate CLOUD-017 without purchasing a vServer subscription
solely for a low-volume pilot. The design must keep access logging disabled or
privacy-safe, preserve exact Cognito and API origins, include rollback and hosted
authorization regression tests, and operate under a small AWS budget alert. This
is a deferred option, not an active migration or a claim that the risk is already
resolved.

## Additional Microlino model decoders

Extend OBD/CAN decoding to additional vehicle models after obtaining verified
traces and choosing the required hardware interface. Preserve passive monitoring
and record signal confidence.

For every supported model and battery variant, validate SOC, traction,
regeneration, charging power and range scaling against controlled vehicle
observations. Standard-CAN V2 `charging/plugged` and `charging/is_charging` passed
the required large-battery capture across unplugged, plugged-idle, active 6 A/8 A
charging, charge stop and unplug transitions and received subsequent V2 field
confirmation. That bounded decoder portion is closed. A V2 traction/regeneration
comparison remains a separate decoder follow-up.

### BAT-DEC-001 — additional battery-data decoder

**Status:** Open decoder task. Capture and decode further passive traction-battery
and BMS signals when verified CAN traces or manufacturer information become
available. Candidate outputs include a confirmed internal/BMS SOC, pack voltage
and current, gross charge/discharge direction, usable and total energy counters,
SOH, battery temperatures, charge limits and cell minimum/maximum/delta values.

Do not promote a candidate PID from diagnostic observations alone. For each signal,
record CAN channel, arbitration ID, byte/bit layout, scale, offset, unit, update
rate, signedness, invalid values and confidence, and validate it against controlled
charging, rest, driving and regeneration traces on more than one compatible
vehicle where possible. Keep Display-CAN SOC explicitly separate from internal
BMS SOC and do not silently replace the current standard telemetry contract.

### ECU-SW-001 — passive VCU, IPC and BDU software versions

**Status:** Implemented in the repository for REV49; physical end-to-end
acceptance remains open. Add the
passively broadcast software versions for the tested Pioneer: confirmed VCU
`7.23.1885` from Standard-CAN `0x700`/Display-CAN `0x606`, IPC candidate `1.3.0`
from the stable trailing bytes of Display-CAN `0x604`, and BDU candidate `1.1.0`
from Display-CAN `0x0AC`. Preserve bus, CAN ID and raw bytes as evidence and keep
candidate confidence explicit until IPC and BDU are independently compared with
the vehicle display or a second software level. Do not send OBD, UDS, PID or any
other CAN request.

The external `0x105` temperature layout is excluded from this increment. A fresh
powered-vehicle B.025 capture received more than 28,000 error-free Standard-CAN
frames without a single `0x105` occurrence, so no temperature field, telemetry
contract or display value may be added from that candidate.

### Consent-bound remote CAN diagnostic capture

**Priority:** High. Add a safe, remotely configurable diagnostic mode so distant
pilot vehicles can contribute passive CAN evidence without receiving an ad-hoc
diagnostic firmware build. The production firmware may contain the dormant
capability, but each capture must require an explicit, authenticated user consent
for the named vehicle plus a separate time-limited administrator authorization.

The command and capture contract must be fail-closed and define the selected CAN
channel, an allowlist of frame IDs or a deliberately bounded discovery mode,
maximum runtime, maximum frame and byte counts, sampling/rate limits and an
absolute expiry. Capture must remain listen-only, stop automatically on every
limit, survive connectivity loss without unbounded storage, and expose a visible
active/stopped state to the user. Do not collect GPS, WiFi credentials, tokens,
certificates or unrelated device configuration. Encrypt transport and storage,
apply short retention with automatic deletion, scope download to administrators,
and audit consent, authorization, start, stop, expiry, access and deletion.

Use the next suitable V2 drive to complete the traction/regeneration comparison;
the implemented `0x60D` plug and `0x610` charging states are confirmed and no
longer discovery targets.
Keep battery capacity, production year, BMS supplier/generation, motor generation
and selected decoder profile as separate evidence fields; do not infer the CAN
generation from battery size alone. Before enabling this remotely for a pilot,
validate command authentication, replay protection, resource bounds, automatic
shutdown, privacy controls and rollback in an isolated test environment.

Hardware options previously requiring evaluation:

- rewire pins 1 and 9 of the current module to standard CAN;
- add another CAN transceiver/interface;
- use an ESP32-C6 generation board for the affected hardware variant. This option
  was promoted into active [C6-001](../project/sprints/C6-001.md) qualification on
  2026-08-05; it remains unapproved hardware until that sprint's gates pass.

The decision must consider electrical safety, isolation, connector compatibility,
available CAN controllers, firmware portability and support burden.

## ESP32-C6 production hardening

The local WebUI, protected AP, backup/reset, local OTA and cooperative reconnect
slice was completed in [C6-PH-001](../project/sprints/C6-PH-001.md). Production
hardware still requires controlled cross-channel
injection, simultaneous retained GPS/CAN/WiFi soak, stable regulated power,
termination review, strain-relieved wiring and enclosure qualification. Signed
rollback remains a later remote/fleet-OTA concern. The XIAO remains a 4 MB
compatibility target until it passes the same vehicle dual-CAN/AWS path.

[C6-SVC-001](../project/sprints/C6-SVC-001.md) completed shared ABRP and local
wizard parity with N16-AWS hardware acceptance. [C6-ENV-001](../project/sprints/C6-ENV-001.md)
now removes the duplicate C6 non-AWS/AWS environment pairs while retaining AWS as
a runtime-optional capability. Physical operation without provisioned credentials
remains the rollout gate because all three current C6 boards are deployed. The
XIAO remains a 4 MB compatibility target and still lacks N16-equivalent vehicle/AWS
qualification.

### C6 Home-WiFi startup latency

Preserve the field-tested Home/Mobile/fallback-AP switching logic for the current
pilot. At boot the C6 immediately attempts the preferred Home profile for up to
15 seconds. If that attempt fails it connects to the configured Mobile profile;
while Mobile is active, the first asynchronous Home scan occurs approximately
60 seconds after boot and later scans retain the 60-second interval. Consequently
a temporarily slow Home association can make the adapter appear to prefer Mobile
for about one minute even though Home remains the configured priority.

If field evidence later justifies optimization, evaluate one early retry or Home
scan roughly 15 seconds after Mobile connects, followed by the existing
60-second interval. Do not change this timing without repeating the tested
Home-to-Mobile, Mobile-to-Home, no-uplink hotspot, fallback-AP, weak Home link and
mesh-node transition scenarios. Runtime diagnostics must remain sufficient to
identify the sequence through `profile`, `reason`, `transitions`, BSSID and RSSI.

### Pilot-adapter power and status indication

Evaluate a low-current indicator for the next ESP32-C6 adapter carrier or custom
PCB. A simple power LED may be connected to the regulated supply through a
dimensioned series resistor and therefore does not require a GPIO. If field
diagnostics justify a controllable status LED, reserve and validate a suitable
GPIO separately without conflicting with dual CAN, GPS, USB boot/diagnostics or
future peripheral assignments. Measure the standby-current impact and define the
LED meanings before adding it to unattended pilot hardware.

## ESP32-C6 operating power modes

**Priority:** High. Define and qualify an explicit energy-management policy for
the nanoESP32-C6-N16 vehicle adapter before treating it as an unattended
installation. The supply alternatives, sleep criteria, wake sources, standby
budget and 12-V monitoring constraints are consolidated in
[Vehicle board-network power and 12-V battery monitoring](../hardware/vehicle-board-power.md).
The policy must distinguish at least these states:

- **Driving/active:** CAN, GPS, WiFi, AWS and local diagnostics operate normally.
- **Charging:** the vehicle's separate 12-V board-network battery is expected to
  be replenished and more energy is available, so live telemetry and connectivity
  may remain active at a higher duty cycle. Charging must be detected from
  authoritative, debounced signals rather than assumed merely from the presence
  of 12 V.
- **True parked standby:** protect the separate 12-V board-network battery from
  long-term discharge by putting the ESP32-C6 and controllable peripherals into
  an appropriately low-power state. GPS, WiFi and any external mobile hotspot or
  modem must not remain fully active without a measured reason.

Define wake sources and failure behaviour for vehicle/CAN activity, charging,
timer-based reporting, local service access and manual recovery. Measure the
complete adapter current in every state, including both CAN transceivers, the
L76K main and backup rails, the 12-V-to-5-V converter's quiescent current and any
external connectivity hardware. Establish battery-protection thresholds,
transition debounce, maximum wake duration and a fail-safe mode for missing or
contradictory CAN signals. Verify that sleep/wake transitions preserve
configuration, do not create CAN traffic, do not lose completed telemetry and do
not cause reconnect storms.

### Optional local BLE vehicle sensors

The nanoESP32-C6-N16 now has a controlled, explicit local-device workflow. One
BM2/BM6-family 12-V monitor and, on the B.025 pilot image, four real TPMS sensors
can be discovered, assigned and removed in the authenticated local UI. Wheel
assignments are persistent and bounded to front-left, front-right, rear-left and
rear-right. Fresh assigned values are available to MOT Display, AWS and local
MQTT; the portal exposes state, History and separate notification settings.

Keep assignment local and authenticated, keep unassigned nearby devices ignored,
and preserve freshness/unavailable semantics. Before general TPMS release,
complete fresh mounted-wheel presentation, drive acceptance and broader sensor/
vehicle qualification. The daily email pilot may send at most one qualifying
red-pressure notification per user, vehicle and Europe/Zurich day; SMS remains
a separate opt-in. Evidence and boundaries are documented in [Local vehicle
sensors](../hardware/local-vehicle-sensors.md) and [Vehicle board-network power
and 12-V battery monitoring](../hardware/vehicle-board-power.md#optional-ble-battery-monitor).

### MOT Display vehicle information and 12-V board-network pages

[DISPLAY-VEHICLE-12V-001](../project/sprints/DISPLAY-VEHICLE-12V-001.md) is the
active cross-layer sprint for the optional MOT Display pages. Its first
repository increment adds the encrypted record, the diagnostic BM2/BM6 12-V
source and one combined 1.85C page. Do not enlarge or reinterpret any released
telemetry, status, extended or driving record.

- **Vehicle information:** show four individually validity-gated, locally
  assigned tyre pressures and the current 12-V board-network voltage. Do not
  substitute traction-pack voltage for the separate 12-V system. B.025 is the
  controlled TPMS pilot; broader qualification remains a release gate.
- **12-V board network:** show current, most recent bounded minimum and maximum
  voltage plus a compact history graph. Source it only from the explicitly
  enabled BM2/BM6 integration after its history format, freshness, sample order
  and coexistence with MOT Display BLE are accepted.
- Keep the adapter authoritative for acquisition and summary generation. Send a
  bounded display-ready history rather than the monitor's complete raw history;
  old adapters omit the new characteristic and old displays ignore it.
- Reuse the same canonical 12-V summary in the authenticated portal only after
  the local opt-in, privacy, freshness and unavailable-state contract is
  defined. The display must remain fully useful without AWS.

This remains a separate cross-layer sprint because the controlled B.025 sensor
path is not yet a general adapter release. Placeholder-only presentation is no
longer the current state: real assigned sensor values traverse the complete
local and cloud path, while the remaining physical acceptance gates stay open.

### Original WiCAN/MOT Lite local sleep mode

Track the original WiCAN separately from the ESP32-C6 power-mode work. After
`MOT-LITE-12V-001` has qualified GPIO4 supply-voltage measurement, prototype a
bounded local sleep state for the ESP32-C3 adapter:

- enter only after completed setup and approximately 30 minutes without CAN
  reception; do not sleep during OTA, active local administration or setup AP;
- stop AWS/ABRP/WiFi work cleanly, disable the status LEDs and preserve the
  listen-only CAN safety boundary;
- wake periodically at a configurable multi-hour interval, measure the 12-V
  supply, publish `system/supply_voltage`, `system/supply_undervoltage` and a
  heartbeat when connectivity is available, then return quickly to sleep;
- require wake on vehicle/CAN activity. First qualify Light-sleep by temporarily
  routing CAN RX GPIO3 to an edge-counting wake source, then restore TWAI after
  wake. The triggering frame may be lost and must be followed by sufficient
  repeated vehicle traffic;
- keep timer wake bounded when neither WiFi profile is reachable and never start
  the fallback AP merely for an unattended report;
- retain CAN wake in the qualified undervoltage state while reducing expensive
  network retries. A critical hardware cutoff remains outside firmware scope.

Measure complete-adapter current rather than ESP32-C3 data-sheet current,
including regulator, ADC divider, transceiver and LEDs. Record repeated sleep,
timer-wake, CAN-wake, charging and brownout cycles before enabling the feature by
default. Deep sleep remains a later option only if the existing raw CAN-RX path
can wake reliably; short 500-kbit/s CAN pulses must not be assumed to satisfy a
deep-sleep GPIO wake requirement.

## Vehicle adapter position and cable layout

Select and document the installation position as a combined RF, electrical,
thermal and serviceability decision. Compare at least the short-cable position
near the vehicle connector with a remotely placed adapter using an optional
longer OBD-II connection cable.

The evaluation must cover GPS sky visibility, WiFi reach to the driver's mobile
hotspot or home network, reception for any external mobile-network device,
shielding by metal/bodywork, antenna separation, temperature, moisture,
accessibility, secure mounting and strain relief. For a longer OBD-II cable,
retain separately twisted CAN-H/CAN-L pairs for both buses, control stub length,
verify conductor assignment and voltage drop under peak load, and avoid routing
along interference sources. Record the selected cable length and adapter position
as part of pilot-installation evidence rather than assuming one position suits
all vehicles.

For the small-series enclosure, define a keyed GNSS-antenna pocket or bracket
that makes reverse installation difficult: the free ceramic patch face must be
parallel to the horizon and face the windscreen/sky, while the documented
ground-plane/PCB/cable or adhesive face points into the enclosure. Do not encode
orientation as a colour rule because supplier batches and adhesive pads can
change. Incoming inspection must identify the antenna part/revision; first-article
validation must compare time to first fix, satellite count and reception quality
in the intended enclosure and vehicle location. Mark the enclosure drawing with
`GNSS SKY SIDE` and keep metal, metallized coatings, batteries, PCBs and cable
bundles outside the required clearance volume.

The next enclosure/carrier revision must also remove the reproduced
DA37+DA10 short-circuit geometry: the cable-side u.FL shield can rotate onto the
adjacent exposed backup-battery edge and severely heat the receiver. Prefer a
receiver with a protected or differently placed antenna connector; otherwise
provide a rigid separator, defined connector orientation, cable strain relief
and clearance in every assembly tolerance. Until that revision is qualified,
pilot builds require Kapton/polyimide protection over the battery top and side
edge, heat-shrink insulation over the cable-side connector transition and a
closed-enclosure thermal soak. Every future MOT wiring instruction and diagram
that includes an affected GNSS module must depict or explicitly call out this
isolation; omission is a documentation release blocker.

## Vehicle adapter power supply

Turn the existing pilot wiring guidance into a qualified unattended power-input
design for the separate 12-V board-network battery. Select and validate an
automotive-suitable 12-V-to-5-V stage with input fuse, reverse-polarity and
transient protection, adequate peak-current margin, low quiescent current and
defined undervoltage behaviour. The shared option and qualification criteria are
documented in
[Vehicle board-network power and 12-V battery monitoring](../hardware/vehicle-board-power.md).
Measure the actual vehicle voltage range during standby, wake, driving and
charging instead of relying on nominal 12 V.

Define connector pinning, wire gauge, fuse placement, grounding, isolation or
common-ground requirements and the interaction with USB servicing. Prevent
backfeed between external 5 V and USB VBUS using a reviewed disconnect or
power-mux arrangement. Qualification must include cold start, brownout, repeated
power cycling, charging-voltage operation, standby drain and recovery after an
undervoltage cutoff. Keep this hardware work aligned with the operating-power-mode
policy above; an efficient converter alone does not provide battery protection.

## Optional local power display

Evaluate a small local ESP32 display as a non-essential enthusiast extension. The
initial use case is a directly visible signed power display for traction
consumption, regeneration and charging power, using the already decoded Pioneer
Standard-CAN battery/vehicle power values without another CAN interface or cloud
dependency. Prefer a separately powered display unit coupled to the N16 over a
bounded, read-only BLE stream instead of adding display wiring and load to the
vehicle adapter.

Prefer a small SPI TFT for a responsive display at a bounded refresh rate. An
ePaper display may be reconsidered for slow-changing parked or charging summaries,
but is not the preferred technology for rapidly changing driving power because of
its update latency, flashing and ghosting. Before implementation, verify free and
boot-safe GPIOs for each board profile, SPI/GPS/Dual-CAN pin coexistence, available
3.3 V regulator margin, display-backlight load, decoupling, cable length, EMC,
strain relief and enclosure placement. Keep display updates cooperative so CAN,
GPS, WiFi, AWS and local services do not regress. Treat the nanoESP32-C6-N16 as
the likely evaluation target; do not assume the pin-constrained XIAO can support
the same option.

Prototype update 2026-10-10: a Waveshare `ESP32-C6-LCD-1.28-B` with GC9A01A,
16 MB flash and CNC enclosure passed USB, chip/flash, factory-display and first
custom-firmware bring-up. Its complete original flash was backed up locally before
the separate `firmware/mot-display-c6` prototype was installed. The first screen
uses simulated signed power, a segmented state-coloured power ring, SOC, distance
to target SOC and an explicit consumption/regeneration/charging/ready label. The
current build uses 347,868 bytes of application flash and 16,376 bytes of static
RAM. A full-screen RGB565 canvas avoids visible clear/redraw flicker; runtime
reported 314,548 bytes free after its allocation. A first bounded BLE test
candidate now uses a separate N16 build environment and a read-only 5 Hz GATT
notification: its 16-byte protocol-v1 packet carries sequence, canonical signed
power, state, SOC, target range, source age and CRC-16. The display discovers and
reconnects automatically, rejects stale/invalid packets and retains about 228 kB
free heap with framebuffer plus BLE active. The B.025 N16 test adapter and display
now pass the physical BLE transport test: service discovery, connection,
subscription, CRC-valid packets, automatic sequence progression and 5 Hz delivery
all run continuously; observed display receive age was about 100--200 ms with
232,888 bytes free heap. With both CAN inputs disconnected, the adapter correctly
sent invalid-data flags and the display retained its explicit no-data state. Live
CAN-to-display presentation now also passes in the Microlino. Field feedback
keeps traction consumption positive, driving regeneration negative and changes
charging to a positive display magnitude without changing the canonical BLE
sign. Extended reconnect/range testing remains open. This is not yet a production
display.

Display-role decision 2026-10-13: the speed, direction-indicator, power, SOC and
range page is the standard driving page for the round 1.28-inch C6 display. A
future larger touch display should use that complete page only as a user-selected
emergency fallback for a failed Microlino instrument. Its normal operating page
must omit speed and direction indicators so they do not distract from the native
vehicle display. Define the touch selection, persistence and safe return to
normal mode when that hardware work package starts.

### MOT Display dimming and standby policy

Define one shared, configurable power/display policy for charging and parked or
adapter-standby operation across the maintained MOT Display variants. Evaluate
reduced backlight, panel sleep and full display standby separately; BLE pairing,
telemetry reception and state detection should remain available unless a deeper
sleep mode is explicitly selected. Wake must be deterministic through touch or
key input and immediately when the adapter changes back to driving. Consider
panel burn-in, vehicle-night brightness, USB power use and variant-specific
backlight hardware.

The intended state contract is:

- **Driving:** display and backlight remain on; no automatic blanking while the
  vehicle is driving.
- **Emergency mode:** display remains on continuously, independent of the normal
  inactivity policy.
- **Charging:** optionally reduce the backlight first and, after a configurable
  period without a relevant value or state change, allow the panel to become
  fully black. A relevant charging or vehicle-state change must wake it again.
- **Parked/idle:** allow a configurable inactivity timeout followed by dimming,
  a black panel or supported display standby, without losing the bounded BLE
  state required for deterministic wake-up.

Expose the feature in the local display settings. At minimum, make automatic
display sleep enable/disable, inactivity timeout and charging brightness or
blanking configurable. Defaults and available depth may vary by display hardware,
but driving-always-on and emergency-always-on are safety invariants and must not
be weakened by user configuration.

The LILYGO Long PROD REV01, 1.85C and DualEye candidates already implement a
two-minute charging-backlight reduction with wake-only first touch and automatic
restore on return to driving. Treat this as accepted initial behavior, not yet
as the final cross-display standby contract. Remaining work includes parked or
adapter-standby detection, user-selectable timeout/brightness, true panel sleep
where supported, and physical regression on every released display variant.

### S3 Long MOT Status swipe reliability

Improve touch gesture handling on the LILYGO T-Display-S3 Long specifically on
the **MOT Status** page. Physical use on 2026-11-09 found that a swipe is often
not recognized or is executed only after a noticeable delay. The behavior is
intermittent but occurs in most attempts on this page; equivalent swipes in the
main menu normally respond as expected and provide the comparison baseline.

Before changing global touch thresholds, reproduce both paths with bounded
touch-down, movement, release and page-render timing diagnostics. Check whether
the status page's periodic BLE/network value refresh, redraw work, service-hold
detection for pairing/OTA or page-specific hit handling delays or consumes the
gesture. Preserve short taps, the three-second re-pair action and the ten-second
OTA action. Acceptance requires prompt, repeatable swiping on MOT Status without
accidental page selection, pairing reset or OTA start, plus a regression check of
the existing main-menu swipe behavior.

### 1.85C speed-warning speaker output

Keep the visual speed warning and its current mute interaction accepted, but
qualify the physical speaker path separately before claiming audible warning
support. On the Waveshare ESP32-S3-Touch-LCD-1.85C V2 the ES8311 responds and
firmware startup reports `Speed warning audio: ready`; the warning state and
beep call are reached, including a test with PA GPIO15 held high for the queued
I2S playback interval, but the attached speaker remains silent. Verify the
exact BOX/speaker hardware, speaker connection and impedance, ES8311 clock and
DAC routing, NS4150B amplifier enable timing and codec volume registers against
the matching Waveshare V2 example. Add a local explicit speaker-test action and
serial diagnostics before revisiting user-adjustable volume. Audio failure must
remain fail-soft and must not affect the visual warning.

### MOT Display BLE advertising recovery

Investigate and correct a REV44 adapter state in which Display BLE remains
reported as enabled but the adapter no longer advertises the MOT Display service.
On 2026-10-15 the 1.85-inch S3 display could see adapter `MOT-B0A2D9` at normal
signal strength, but only the unrelated service
`0140802a-d440-82e1-7000-000000000000`; it therefore could not reconnect. A
controlled adapter restart restored advertising as `MOT-MOT-B0A2D9`, the display
connected immediately and notification counters advanced normally. Confirm the
trigger around disconnects, prior clients and extended runtime, then make the
adapter re-establish the service and advertising without requiring a reboot.
Add a health check that distinguishes enabled, advertising and connected states,
plus a bounded self-recovery path that does not disturb CAN, WiFi or cloud work.

### MOT Display warning-code interpretation

Preserve the locally decoded Display-CAN warning byte and warning bits as raw,
bounded emergency-instrument evidence. Field testing confirms that distinct
vehicle faults produce distinct displayed codes, but their meanings are not yet
qualified. Before replacing generic warning text with detailed diagnoses,
capture controlled examples, identify the responsible arbitration ID/bit or byte
combination, document invalid and recovery states and confirm the mapping on
more than one compatible Microlino where practical. Keep these values local to
the adapter/display link; do not add them to AWS or MQTT merely for discovery.

### MOT Display light-position and high-beam decoding

Complete the local Display-CAN light decoder from controlled captures. Physical
testing on 2026-10-14 established that the first current raw state corresponds
to the vehicle switch label `Licht 0`. The second decoded state is active for
both higher switch positions, so the present two bits cannot distinguish those
positions. Operating Fernlicht produced no change in either decoded bit. Locate
and validate the missing position and high-beam signals before assigning semantic
icons or names. Until then retain only the raw local `LICHT 0`, `LICHT 2` and
combined presentation, and keep these candidates out of AWS and local MQTT.

The same test increment adds a separate 1 Hz adapter-status packet and second
screen for bounded WiFi 1/2 names and configured/active state, RSSI, active local
station or fallback-AP IP, setup-AP state and MOT Cloud/AWS connection state; no password or credential
material is included.
The onboard QMI8658 is physically detected and sampled without interrupt pins.
A provisional two-knock gesture selects the status screen and returns to the
power screen. Physical desk acceptance confirms that screen switching works and
that typography, layout and colours are suitable; WiFi correctly transitions
from the explicit `BEREIT, NICHT AKTIV` reserve state to active with RSSI. The
original detector reacted more readily to a short movement than to a distinct
knock, so false positives under road vibration remain an explicit field-test
item for its calibrated replacement.
The new firmware candidate replaces the software movement classifier with the
QMI8658 hardware tap engine at 250 Hz. Dedicated peak, quiet and double-tap
windows are configured through the sensor's CTRL9 protocol and tap status is
polled without an interrupt GPIO. Matching display and N16 display-BLE adapter candidates were
installed successfully on the USB-connected development devices on 2026-10-10;
serial acceptance confirms ready IMU, connected BLE and fresh packets.
The first hardware-engine test produced no tap events on the received board. A
follow-up candidate keeps that path for diagnostics while using a 250 Hz raw
sample-edge fallback for the actual gesture decision.
Live serial acceptance confirms that the fallback recognizes enclosure taps and
switches pages. The calibrated roughly 0.098 g edge and 120 ms minimum gap
exclude the measured 0.087 g after-ring while accepting two deliberate
double-knock sequences exactly. An extended test sequence also exercised pairing
reset and automatic reconnect. Its confirmation is held visibly for two seconds
while BLE reconnects in the background. Road-vibration false-positive acceptance
remains open.
The current pre-release candidate now uses bonded encrypted BLE Secure
Connections and a fixed adapter address. First boot exposes a two-minute pairing
window; a triple knock on the status page deliberately clears the assignment and
reopens that window. The capability-v1 record requires protocol v1 telemetry,
status and bonded-encryption support while ignoring future additive bits. Both
firmware targets compile; physical first-pair, reboot/reconnect, wrong-neighbour
rejection and triple-knock reset acceptance remain open. As the boards have no
pairing I/O, this is BLE `Just Works` encryption without MITM authentication and
initial pairing must occur near the intended adapter.

The pilot self-installation path has been promoted into the planned
[DISPLAY-WEBFLASH-001](../project/sprints/DISPLAY-WEBFLASH-001.md) work package.
It adds a separate authenticated portal flow for a complete first installation
on a factory-state board and marker-gated application-only updates thereafter.
Its isolated AWS catalog and private factory artifact are deployed without
replacement; XIAO/N16 releases and grants remain unchanged. The hosted portal
read-back is byte-identical to the reviewed candidate. PRE2 has replaced PRE1 in
the active catalog and its marker-bearing factory flow is physically accepted on
both Waveshare displays, including restart and BLE connection to the existing
MOT test adapter. PRE3 is implemented locally as a separate application-update
target. Its browser guard checks the exact marker, schema, base target,
self-hash and live partition-table SHA-256 before any write. The 844,720-byte
candidate was written at `0x10000` on one marker-bearing display, read back
byte-identical and left the marker unchanged. AWS activation is complete without
resource replacement and preserves XIAO REV36, N16 REV38 and factory PRE2.
Shared-hosting upload/read-back and a second-display portal acceptance remain
open.

After display firmware release 1, treat its BLE data and screen behavior as a
supported compatibility baseline. Every later MOT value, screen or protocol
extension requires an old-display/new-adapter compatibility check. Extensions
remain additive; release-1 displays ignore or reject unsupported values and
screens until compatible display firmware is installed, while retaining their
known release-1 functions.

The PRE4 road-test candidate adds an optional extended-data characteristic and
three pages: traction battery (SOH for V2, pack voltage/current and cell delta),
active journey (distance, duration, net average and recuperation maximum), and
charging (power and integrated energy). Do not expose individual cell voltages.
Target SOC and remaining charge time remain blank until authoritative adapter
inputs exist. PRE4.2 implements and physically confirms the state-aware page
order, 15-second return to the SOC/drive or charging home page, and direct
status-page check for pairing reset. The rejected cross-page
`pairingResetArmed` latch is removed. Road vibration nevertheless produced 53
false double-knocks and 11 pairing resets on one return drive, so status-only
authorization is not an adequate physical guard. Disable gesture navigation in
the mounted release or replace it with touch/another explicit input; a future
stationary-only gesture would require independently reliable stationary evidence.
Keep alternating range to zero versus a configured target SOC open until the
adapter has an authoritative target and can carry both values without inference.
Do not promote PRE4 to WebFlash before this input decision and renewed physical
acceptance.

## Decoder profiles and compatibility data

Create a versioned vehicle-profile model with traceable signal evidence, firmware
compatibility and safe fallback behaviour for unknown models.

### Display unit setting and canonical distance units

Determine whether selecting miles in the Microlino instrument display changes
only the visible cluster presentation or also changes the raw Display-CAN `0x602`
speed and odometer values. The current decoder unconditionally interprets byte 1
as `km/h × 2` and the odometer field as `km × 1024`; the Standard-CAN profiles do
not currently provide an independent speed or odometer signal.

Record matched passive traces with the vehicle set once to kilometres and once to
miles, including stationary odometer samples and a GPS-referenced drive. Compare
the complete `0x602` payload and scan Standard-CAN for a stable kilometre-based
speed/odometer source if the display bus changes units. Keep the canonical MOT
contract in `km/h` and `km`: any unit-dependent source must be detected and
normalized before telemetry, History, range learning or ABRP consumption. Do not
infer the unit from the numeric magnitude alone. Preserve the raw-frame evidence,
vehicle/display setting and firmware revision with the acceptance record.

## Beta support tooling

Evaluate privacy-conscious support bundles, device health summaries and audit-safe
diagnostics. Support tooling must redact WiFi passwords, tokens, certificates and
private keys by default.

## Automated verification

Introduce CI for documentation links, configuration/schema tests, firmware compile
checks and isolated tests for inline backend handlers. Hardware-in-the-loop tests
may be added later where they provide repeatable value.

## Cloud infrastructure modularization

Consider extracting inline Lambda code from the monolithic CloudFormation template
when the backend begins changing frequently. Keep infrastructure and deployable
code versioned together.

## Local credential protection

Move beyond ignore-only storage toward an explicit encrypted or OS-protected local
workflow once beta onboarding no longer depends on the temporary credential
directories.

## Future transports and integrations

Reassess Device Shadows, ABRP over the shared LilyGO LTE/TLS transport and other
external services only after the beta identity, authorization and connectivity
foundations are reliable. SOC notification processing is tracked separately above
because it is a plausible bounded pilot feature.

### CarPlay status access

**Priority:** Low. Revisit a driver-safe way to expose a deliberately small MOT
status summary through Apple CarPlay only after the current portal, onboarding and
operations work is stable. A first evaluation should prefer an iOS Siri Shortcut
that calls a narrowly scoped read-only summary endpoint and speaks SOC, personal
range, charging state and data freshness on request. It must not embed a reusable
portal access token in a shared shortcut or disclose location or other sensitive
telemetry without an explicit product and privacy decision.

The existing bounded SMS events may remain useful as exceptional CarPlay-announced
notifications, but periodic telemetry must not be converted into messages. If a
persistent visual presentation later becomes worthwhile, evaluate a minimal iOS
companion containing a small WidgetKit widget or Live Activity. Treat that as an
iPhone application deliverable even when it needs no dedicated CarPlay app or
CarPlay entitlement. A PWA or the existing browser portal is not a CarPlay display
surface. Define supported iOS versions, authentication and token refresh, freshness
presentation, update frequency, driving-distraction limits, distribution and
maintenance ownership before promotion into `WORK_ORDER`.

### Cloud-side Smart-Home integration

The local secure MQTT scope was promoted on 2026-09-08 into prepared work package
[MQTT-001](../project/sprints/MQTT-001.md) and is now owned by `WORK_ORDER`.

Separately evaluate a cloud-side Smart-Home adapter for users who cannot reach the
vehicle's LAN broker. It should consume the authenticated Vehicle REST API for
snapshot/history and the authorized WebSocket API for live updates through a
documented OAuth/Cognito flow; copying a portal access token into long-lived
configuration is not an acceptable product interface. Decide whether to publish
an official Home Assistant integration, a small user-operated bridge, or a
versioned external API only after token refresh, revocation, rate limits, data
minimization and support ownership are defined.

## LilyGO cellular-path replacement

Evaluate how the sustain-only LilyGO/A7670 path should eventually be replaced in
the C6-centered hardware direction. WIFI-001 covers only flexible use of an
external LTE/GSM WiFi hotspot as the immediate connectivity option; it does not
select a new integrated modem, carrier board or cellular transport architecture.

Any later replacement decision must compare external-hotspot operation with an
integrated modem path, including power control, antenna placement, reconnect and
coverage behaviour, TLS ownership, field recovery, enclosure/wiring burden and
long-term module availability. Do not create a second C6 firmware architecture
until hardware evidence justifies it.

## Parked LilyGO A7670 qualification

The functionally validated LilyGO WiFi/LTE path is retained as a sustain-only
baseline. LTE-001 already covers configured APN use, bounded reconnect/backoff,
modem recovery, AWS IoT X.509 fallback, return to preferred WiFi and successful
field recovery after coverage loss and a full power cycle.

Long-duration soak, controlled weak-signal thresholds, SIM removal/restore,
repeated transition cycles and removal of the remaining bounded WiFi wait are
parked. Do not resume this qualification or add LilyGO-only features without a
new priority decision. Near-term firmware feature work belongs in the shared C6
line; the existing LilyGO implementation remains available for maintenance and
regression fixes.

The maintainer's 2026-09-02 decision authorizes LG-S3-001 as a bounded exception
for the available 16 MB T-SIM7670G-S3 hardware. It reuses the LilyGO feature line
and does not alter the C6 strategic direction. Its remaining physical acceptance
gates are tracked in the work-package record rather than reopening LTE-001.

## Telemetry service groups and bundled state envelopes

Introduce two independent configuration dimensions before material C6/AWS pilot
growth:

1. **Transport services:** local-only, legacy MQTT, AWS IoT, ABRP and future
   consumers can be enabled independently. Existing WROOM service booleans are a
   partial board-specific implementation, not yet a shared cross-board model.
2. **Telemetry groups:** core/display, charging, BMS, location and diagnostics can
   be selected per transport with bounded intervals, change thresholds and
   immediate state-transition publication.

Replace the AWS scalar-topic burst with a versioned state envelope such as
`mot/<vehicleId>/telemetry/state/v1`. The current C6 full cycle can issue up to 18
individual telemetry publishes every five seconds, each causing a separate IoT
Rule invocation, ingest Lambda request, DynamoDB state write and possible live
fan-out. One sub-5-KB envelope at the same interval would reduce message/rule/
Lambda operations by up to roughly 18:1 for a complete C6 sample.

The optimization must be end-to-end. Merely unpacking one envelope into the same
number of DynamoDB writes would save IoT/Lambda requests but not state-write
volume. Prefer one current-state envelope item plus only the existing bounded,
selected history writes. Preserve immediate plug/charge/online transitions and
avoid waiting for the next periodic envelope.

Required migration work:

- versioned envelope schema with sequence, device timestamp, validity/age and
  optional groups;
- payload-size guard below one AWS IoT 5-KB metering unit;
- adaptive cadence for moving/charging versus parked/unchanged state;
- automatic backend format detection by exact topic: existing scalar topics and
  `telemetry/state/v1` must coexist without a per-vehicle operator switch. The
  maintainer can coordinate early envelope firmware only for owned adapters and
  B027; other pilot adapters may remain scalar for an extended period;
- normalize both formats behind the existing authorized Vehicle REST snapshot,
  History and live-consumer contracts so the portal and API clients do not depend
  on the firmware transport representation. Internal DynamoDB layout may evolve,
  but the external JSON contract requires an explicit versioned change if it ever
  changes;
- initially normalize envelope input to the existing WebSocket live-event
  contract so the deployed portal remains unchanged. A later WebSocket envelope
  requires an explicit versioned client migration rather than an implicit format
  change;
- retained-state, offline/stale-data and out-of-order semantics;
- publish, Rule, Lambda, DynamoDB and WebSocket counters before/after rollout;
- no productive dual-publish or device-side scalar fallback in the new firmware;
  rollback uses the previous signed firmware while AWS continues to accept both
  topic formats automatically.

Before selecting the envelope design, quantify the productive roaming case that
exhausted a nominal 1 GB German/EU allowance in roughly five to six days while
AWS and secure local MQTT were both enabled. First exclude other hotspot clients,
then record over identical bounded intervals the provider/router byte delta and
each firmware transport's `publishCount`, `payloadBytes`, `mqttPublishBytes`,
connect and disconnect counters. The firmware counter excludes TLS, TCP/IP and
lower-layer mobile overhead and therefore must not be compared as if it were the
provider billable total.

The current five-second scalar cycle can produce roughly 18–30 publishes per
enabled transport, or approximately 311,000–518,000 MQTT publishes per day before
Birth, heartbeat, reconnect and backfill traffic. Treat simultaneous AWS and
local-MQTT scalar publication as a credible data-volume multiplier. Evaluate, in
this order, separate per-transport cadence, publish-on-change with bounded refresh,
adaptive parked/moving/charging intervals, and the versioned envelope. Preserve
immediate safety-neutral state transitions and freshness semantics. A cloud-side
REST/WebSocket-to-Smart-Home bridge may remove the duplicate roaming uplink, but
must not be selected until Cognito refresh/revocation, API rate/cost, supported
signal coverage and bridge ownership are defined.

Implementation update 2026-09-26: AWS-MQTT-001 promotes that bridge question to
an active pull-based work package. The ioBroker node fetches the existing
authorized Vehicle API and publishes unchanged envelopes to its private broker;
it does not expose the broker to AWS or store broker secrets there. The first
repository slice defines refresh/revocation, rate/cost, signal/Location and
ownership boundaries. Physical and 24-hour acceptance remain in the sprint.

Do not enable both scalar and envelope publication indefinitely on the same
adapter: that doubles traffic and makes state precedence ambiguous. A short
comparison build may dual-publish, after which each firmware instance emits one
format. The backend may need to retain scalar ingestion much longer for adapters
whose upgrades cannot be coordinated. Route by received topic rather than
guessing from firmware version; record the last accepted format and reject or
deterministically resolve mixed-format overlap using sequence/sample time. Remove
scalar ingestion only after inventory evidence shows that no active adapter still
depends on it.

Implementation update 2026-09-26: REV35 implements the envelope without a
device-side scalar mode for both AWS and secure local MQTT. The transports have
separate base intervals and share the adaptive moving/charging/parked state
machine. AWS legacy acceptance remains backend-only for older adapters. The
remaining backlog is physical cadence/migration measurement and the separately
owned ioBroker envelope-unpacking consumer.

## Cloud cost controls

Grant a billing-only maintainer view or provide regular exported cost evidence,
create a small AWS Budget alert, and measure MQTT publishes per device. CloudWatch
observed roughly 2.78 million state-ingest Lambda invocations between 2026-07-01
and 2026-08-04. Evaluate batching/coarser state envelopes before fleet growth; do
not optimize the low-frequency onboarding claim path ahead of telemetry ingestion.

## Related documents

- [CURRENT_STATUS.md](CURRENT_STATUS.md)
- [WORK_ORDER.md](WORK_ORDER.md)
- [SELF_REVIEW.md](SELF_REVIEW.md)
