# Backup, Restore and Factory Reset

> **Status:** Current local capability with approved target contract for managed devices
>
> **Decision date:** 2026-09-26
>
> **Audience:** Firmware, cloud, portal, support and security developer

## Purpose

This document separates the current local JSON export from future managed backup
and disaster recovery. A backup is not a firmware image, an OTA rollback slot or
a substitute for physical recovery.

## Current local capability

The authenticated local WebUI can export configuration JSON and restore a
compatible JSON document. Restore requires a reboot followed by verification of
device identity, network, CAN profile and enabled services. Factory Reset clears
configuration in Preferences/NVS, does not remove the installed firmware, and
returns the device to initial local setup.

The effective C6 implementation already keeps several secrets outside the normal
export:

- AWS CA, device certificate and private key remain in the `/aws` LittleFS
  namespace;
- secure local MQTT trust and client credentials remain in `/mqtt`;
- ABRP API key and user token are omitted from normal exports;
- cached telemetry, runtime counters, CAN frames, GPS fixes and connection state
  are never configuration backup data.

This field-level behavior is the security baseline. Older documentation that
described a general secret-bearing JSON export must not be used as a cloud-backup
contract. Before the schema is promoted, focused tests must record the exact
included and excluded fields for MOT, MOT Pro and MOT Lite.

## Backup classes

### Support backup

The normal backup is portable only within its declared compatible product target.
It contains non-secret configuration needed to diagnose or reconstruct normal
operation, for example:

- schema version and firmware target;
- device display name and non-authoritative diagnostic identity;
- CAN profile and hardware-service selections;
- service enablement and bounded intervals;
- non-secret broker, namespace and network hints where explicitly approved;
- onboarding/configuration progress needed for safe restore.

It must not contain plaintext passwords, private keys, access tokens, client
certificates or cached telemetry. The portal may display or store this class only
with vehicle-level authorization and an audit record.

### Disaster-recovery backup

Recovery of device identity or credentials is a separate administrator operation,
not an expanded support JSON export. If implemented, the package must be:

- encrypted before leaving the controlled provisioning boundary;
- bound to one inventory device and firmware target;
- versioned, integrity-protected and access-audited;
- stored with explicit retention and deletion rules;
- restorable only through a least-privilege administrator workflow;
- unable to create two simultaneously operational copies of one device identity.

Prefer re-provisioning and certificate rotation over copying an existing private
key. Ownership transfer, adapter replacement and certificate recovery follow the
device lifecycle and are not ordinary configuration restore.

## Versioned schema

Every export must contain at least:

```text
schemaVersion
firmwareTarget
partitionSchemaVersion
createdAt (when trustworthy UTC is available)
deviceInventoryId or a non-secret binding reference
configuration
```

The importer must reject an unknown target or newer unsupported schema before
changing persistent state. Cross-product restore is prohibited between:

```text
mot-c6-n16
mot-pro-lilygo-s3-n16
mot-lite-wican-c3-4mb
```

Migration must be explicit, deterministic and tested from every supported source
schema. Unknown fields are not silently converted into enabled services. Missing
consent or secret state defaults to disabled and requires a new local action.

## Atomic restore procedure

1. Authenticate and authorize the operator.
2. Parse the complete document without writing persistent state.
3. Validate schema, target, sizes, ranges and cross-field constraints.
4. Show a non-secret change summary.
5. Save the previous-known-good configuration in a bounded rollback record.
6. Write the candidate atomically and reboot when required.
7. Validate local startup, CAN initialization and the configured network path.
8. When MOT Cloud is enabled, confirm AWS reconnection without exposing secrets.
9. Mark the candidate applied or restore the previous-known-good configuration.
10. Export a new support backup after successful validation.

A failed restore must not leave partially updated settings. Restoring non-secret
connection hints never enables secure local MQTT, restores location consent or
asserts that separate credential files exist.

## OTA interaction

Normal OTA writes only the inactive application partition and preserves NVS and
credential filesystems. Before remote OTA, the device should retain a bounded
local snapshot of the current configuration schema and non-secret state. The
snapshot is used only if the new firmware cannot migrate or validate the existing
configuration.

Firmware rollback and configuration rollback are related but independent:

- firmware rollback selects the previous application slot;
- configuration rollback restores the previous-known-good schema/state;
- neither restores missing device credentials or repairs physical flash failure;
- local WebFlash and physical USB remain required recovery routes.

## Remote backup and configuration rules

- Upload only after successful AWS device authentication.
- Encrypt transport and storage; never log full backup payloads.
- Authorize by user, vehicle, adapter and Thing rather than vehicle text alone.
- Record creator, schema, target, digest, time and every restore outcome.
- Rate-limit snapshot creation and retain only the defined bounded history.
- A remote desired configuration is not automatically a backup.
- Local owner choices and centrally managed values require documented precedence.
- Account deletion, ownership transfer and device replacement must define whether
  each stored support snapshot is deleted, retained for audit or transferred.

## Factory reset

Factory Reset clears normal NVS configuration and returns to initial setup. The
exact treatment of LittleFS credentials must remain explicit per product and may
not be inferred from the phrase "factory reset". A remotely triggered factory
reset is prohibited in the initial managed-device scope. It requires a later,
separately authorized recovery design with proof of physical ownership.

## Release gates

- exact include/exclude contract tests for all three product targets;
- proof that exports contain no plaintext secrets or cached telemetry;
- wrong-target, corrupt, oversized and unsupported-schema rejection;
- power-loss tests around atomic persistence and rollback;
- supported old-schema migration and failed-migration recovery;
- preservation of AWS and local-MQTT credential namespaces during normal OTA;
- portal authorization isolation, encryption, retention and audit tests before
  any cloud-hosted backup is enabled.

## Related documents

- [Firmware configuration](configuration.md)
- [Firmware OTA](ota.md)
- [Remote device management](../architecture/remote-device-management.md)
- [Device lifecycle](../architecture/onboarding-device-lifecycle.md)
