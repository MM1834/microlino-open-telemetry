# Remote Device Management and Product Firmware Targets

> **Status:** Controlled N16 production artifacts prepared; fleet rollout disabled
>
> **Decision date:** 2026-09-26
>
> **Last reviewed:** 2026-11-04
>
> **Audience:** Maintainer, firmware, cloud, portal and release developer

## Purpose

This document defines the hardware product lines for future managed firmware and
configuration work. It also records the minimum architecture and release gates
for portal-initiated remote OTA and remote configuration.

It does not authorize a fleet deployment. Local WebUI OTA, controlled USB
WebFlash and physical USB recovery remain supported recovery paths. The
qualified single-unit N16 implementation has explicit production build profiles
and private release artifacts, while its AWS job-creation gate remains closed.

[REMOTE-OTA-001](../project/sprints/REMOTE-OTA-001.md) is the active first
implementation slice. It keeps additive AWS resources isolated and disabled by
default in the productive account and develops device behavior under separate
experimental build identities. This separation permits normal production fixes
to continue; reconciliation with the then-current canonical source is an
explicit gate before integration.

The implementation evidence remains intentionally narrower than remote OTA:
the isolated AWS Jobs path, exact-target manifest validation, KMS-backed
ECDSA/SHA-256 verification, authenticated artifact download and complete digest
match pass on B.025, with a mutated signature failing before download. Job
creation is disabled afterward. PRE13 writes only the inactive slot and
re-hashes the bytes from flash. After PRE12 safely exposed an interrupted
transfer, PRE13 completed the exact PRE8 image with bounded retry; device-side
SHA-256, AWS terminal status and an independent ROM full-slot comparison all
agree. PRE14 extends that path with a persisted activation record, selects only
the fully verified slot, boots under ESP-IDF pending verification, and marks the
image valid only after AWS reconnect. B.025 reported
`activated_boot_confirmed` under the exact PRE14 identity, retained PRE14 over a
subsequent reboot, and matched the target through an independent full-slot ROM
comparison. PRE16 subsequently failed its pending health check deliberately,
called the ESP-IDF invalid-image rollback path and returned to the previous
confirmed slot; AWS recorded the rollback reason. USB application recovery then
restored PRE14 without changing NVS or credentials. The isolated control plane
now reuses Cognito JWT plus the authoritative ACTIVE OWNER assignment and binds
requests to the exact vehicle, Thing, confirmation, prepared release and expiry.
A scheduled reconciler persists final IoT Jobs state and details in the audit
table. This evidence still does not enable productive remote OTA or its portal UI.
PRE17 additionally proves that a reset after 262,598 staged bytes causes a full
fresh-slot retry and can still reach the exact accepted PRE14 image. PRE19
observed NEW selection and PENDING_VERIFY boot. The bounded PRE20 attempt
explicitly reported `confirmation_interruption_not_observed`, so interruption
between pending boot and confirmation remains a release gate rather than an
accepted behavior. B.025 was restored to exact PRE14 afterward.
PRE24 then exercised that physical window with an external serial watcher: the
watcher observed PENDING_VERIFY and asserted RTS before stable AWS confirmation.
The exact PRE24 image remained bootable and its job succeeded, but its retained
reason did not recognize the external reset. PRE29 repeats the same physical
window and closes that audit defect: the second boot reports `SUCCEEDED` /
`activated_boot_confirmed_after_interruption`. PRE30 made the Jobs response
receive window deterministic, and PRE31 closes the remaining adapter network
case: a partial transfer is abandoned while offline and a fresh, fully verified
slot write begins after connectivity returns.
PRE32 extends the canonical signed release contract to V2 with exact chip,
physical flash size and predecessor identity. The control plane rejects wrong
target, board, chip, flash size and partition schema before job creation; the
adapter rejects a signed predecessor mismatch before artifact transfer.

## Product and hardware decision

Future remote-management development targets exactly these product lines:

| Product | Canonical hardware | Flash and OTA layout | Role |
|---|---|---|---|
| **MOT** | nanoESP32-C6-N16 | 16 MB; two 5 MB application slots | Primary WiFi/dual-CAN reference target |
| **MOT Pro** | LilyGO T-SIM7670G-S3-Standard N16R2 | 16 MB; two 5 MB application slots | WiFi/LTE, integrated-GNSS and mobile dual-CAN target |
| **MOT Lite** | Original MeatPi WiCAN, ESP32-C3 | 4 MB; two 1,740 KiB application slots | Compact WiFi Standard-CAN target |

The ESP32-WROOM, Seeed XIAO ESP32-C6 and older 4 MB LilyGO T-A7670X are legacy or
compatibility targets. They may receive bounded maintenance where explicitly
required, but they are not targets for new remote-OTA or remote-configuration
platform work.

Four megabytes is not by itself an exclusion criterion. The WiCAN remains a
valid managed product while its deliberately compact firmware retains both OTA
slots and a controlled growth margin. At the decision date its application uses
approximately 74 percent of a 1,740 KiB slot and leaves approximately 465 KB.
MOT Lite releases should normally remain at or below 80 percent of one slot; an
exception up to 82 percent requires explicit release review and a documented
reason. A build that exceeds 82 percent is not remotely releasable until scope or
partitioning has been reconsidered.

## Release identities

The portal and release catalog must never treat all ESP32 firmware as one
interchangeable image. The initial stable target identities are:

```text
mot-c6-n16
mot-pro-lilygo-s3-n16
mot-lite-wican-c3-4mb
```

Every release record must bind an immutable artifact to:

- firmware target, chip family and supported chip revision;
- board identity and physical flash size;
- partition-schema version;
- firmware version and configuration-schema version;
- artifact byte length and SHA-256 digest;
- cryptographic signature and signing-key identity;
- minimum supported predecessor and allowed update path;
- rollback artifact and release notes.

The existing private WebFlash catalog is the precursor to this release catalog.
Remote OTA must reuse one authoritative artifact identity and must not introduce
an independently maintained version source.

## Delivery sequence

Remote management is introduced by target, not as a simultaneous fleet switch:

1. Prove the complete mechanism on one controlled **MOT C6 N16** reference unit.
2. Qualify **MOT Lite WiCAN** independently with its ESP32-C3 boot, power-loss and
   flash-budget gates.
3. Qualify **MOT Pro LilyGO S3 N16** first over WiFi, then separately over LTE
   with bounded data use, interruption, weak-signal and reconnect tests.
4. Expand only through canary groups with an automatic rollout pause on failures.

A final public `v1.0.0` tag is not a prerequisite. The feature should be proven
on a clearly identified release candidate in an isolated staging environment
before general production approval. Git promotion, portal deployment, AWS
mutation and device flashing remain separately authorized operations.

## Remote-OTA architecture

The portal authorizes and observes an update job; it does not proxy firmware
bytes to a device. AWS IoT Jobs is the preferred candidate but remains subject to
implementation review. Any alternative must preserve equivalent device identity,
authorization, audit and rollout controls.

For a compatible bonded display, the adapter downloads the independently
released display artifact at update time and relays it over the encrypted BLE
OTA transport. The display application is not embedded in the future adapter
image. Adapter self-update and display update remain separate jobs and rollback
domains even if the portal later presents one guided maintenance sequence.

### Device requirements

Before remote OTA can be enabled, each target must:

- download only over authenticated TLS;
- verify target identity, partition schema, size, digest and signature before
  activation;
- write only to the inactive OTA slot;
- tolerate interrupted downloads and power loss without damaging the running
  image;
- boot a new image as pending verification;
- confirm it only after bounded health checks;
- automatically roll back after boot failure, reset loop or failed validation;
- retain local WebUI/USB flashing and physical USB recovery.

AWS IoT Jobs access is supplied by one shared policy whose resources use
`${iot:Connection.Thing.ThingName}`. The policy may be attached to the C6
fleet, but each certificate can subscribe, receive and publish only on the Jobs
topics of the Thing used by its authenticated connection. Jobs permissions are
not added to the already size-constrained per-device telemetry policies.

The C6 client also contains a telemetry-preserving guard: two consecutive
broker disconnects immediately after `start-next` cause Remote OTA to be
persistently disabled while normal AWS telemetry remains available. An
operator can re-enable it locally after the policy assignment has been fixed.

Firmware signing, on-device signature verification and functional rollback are
release gates. The current header/flash guard and aborted-upload handling are
useful preconditions but do not satisfy those gates alone.

### Post-boot validation

The new image may be confirmed after all applicable checks pass:

1. Firmware completes startup without a reset loop.
2. NVS configuration can be loaded or safely migrated.
3. Required LittleFS credential namespaces remain readable.
4. Required CAN drivers initialize.
5. A configured network path starts successfully.
6. When MOT Cloud is enabled, the device reconnects to AWS and reports the job
   and firmware state.

Live CAN frames must not be mandatory for confirmation: a parked or powered-down
vehicle is a normal update condition. Target-specific hardware failures may add
stricter checks.

### Job, portal and operational requirements

The controlled service must provide:

- explicit authorization for the exact user, vehicle, adapter and AWS Thing;
- idempotent jobs with expiry, cancellation and bounded retry;
- states for scheduled, downloading, verified, installing, booted, validated,
  failed and rolled back;
- installed and target version, artifact digest and failure reason reporting;
- canary rollout, pause thresholds and cohort limits;
- prevention of update start while driving or on unsuitable power;
- an immutable audit record of actor, device, source/target version and result;
- a documented recovery procedure for a device that remains offline.

The first production slice is administrator-prepared and user-confirmed. Silent
or compulsory fleet updates require a later policy decision.

## Remote configuration

Remote configuration is useful for every AWS-connected product, but is a
separate lifecycle from firmware OTA. It uses a versioned desired/applied/reported
contract, monotonic revisions, validation before persistence, atomic activation
and acknowledgement by the device. AWS Device Shadows are the preferred
candidate; they are not yet implemented.

An initial allowlist may include bounded reporting intervals, diagnostic level
with an expiry, approved optional services, cache limits, release channel and
the desired firmware version. Product-specific options may be added only with
their own validation and recovery rules.

Remote configuration must not normally carry:

- AWS private keys or device certificates;
- local administrator, WiFi, ABRP or MQTT secrets;
- unrestricted endpoint or topic changes;
- vehicle, Thing or ownership reassignment.

Every remotely mutable setting needs a safe range, authorization policy,
previous-known-good value, audit record and deterministic precedence between a
local owner choice and a centrally managed policy. A configuration that removes
the device's only management path must automatically revert or require a local
operation.

Remote configuration is an optional capability, not a condition for using an
MOT adapter. A local-only adapter remains functional and configurable without an
AWS identity or portal assignment. For a connected adapter, the management
service may synchronize only explicitly classified non-secret settings through
a versioned desired/applied/reported contract. Local changes made while offline
remain effective and reconcile after reconnect according to the setting's
declared authority; the portal must display freshness and conflicts instead of
silently overwriting either side.

The server-side adapter registry is authoritative for the active relationship
between physical `deviceId`, logical `vehicleId`, IoT Thing, certificate and
product target. The portal resolves this relationship through an authorized API;
static browser configuration must not be the long-term source of a device
mapping. Registry lifecycle operations and ownership claims are separate from
ordinary settings synchronization. The planned self-service flow for a prepared
adapter is recorded under **Portal-led adapter management and self-service
claim** in the engineering backlog.

## Backup and recovery boundary

OTA normally preserves NVS and credential filesystems. A pre-update configuration
snapshot protects against schema and migration defects; it is not a replacement
for dual-slot firmware rollback or physical recovery. The authoritative backup
classes, secret handling and restore gates are defined in
[Backup, Restore and Factory Reset](../firmware/backup-restore.md).

## Acceptance evidence required per target

- exact release artifact and manifest validation;
- wrong-chip, wrong-board, wrong-flash and wrong-partition rejection;
- corrupt, unsigned, truncated and replayed-release rejection;
- network loss and power interruption during every update phase;
- successful pending-image confirmation and intentional rollback;
- configuration preservation and supported schema migration;
- local and USB recovery after a forced failure;
- portal authorization isolation, audit and status accuracy;
- canary pause behavior and recovery runbook exercise;
- for MOT Pro, separate WiFi and LTE download/reconnect/data-volume evidence;
- for MOT Lite, the release flash-budget gate and ESP32-C3 physical acceptance.

## Related documents

- [Release process](../development/release-process.md)
- [AWS IoT and portal architecture](aws-iot.md)
- [Firmware OTA](../firmware/ota.md)
- [Hardware overview](../hardware/overview.md)
- [Engineering backlog](../governance/ENGINEERING_BACKLOG.md)
