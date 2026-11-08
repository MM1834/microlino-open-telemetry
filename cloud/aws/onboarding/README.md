# AWS Onboarding Boundary

> **Status:** Deployed controlled-beta onboarding and WEBFLASH-001 backend

AWS CloudFormation `validate-template` accepts `template.yaml` in `eu-north-1`.
The controlled development stack is deployed as `mot-dev-onboarding` and owns the
claim boundary plus the WEBFLASH-001 server foundation.

This directory owns the future ONB-001.B2 claim and B3 lifecycle packaged backend
boundary. It is separate from `cloud/aws/foundation/template.yaml`, which is at the
CloudFormation inline template-size limit.

Current contents include the logical record schemas, a separate CloudFormation
template and a packaged Python handler. The template creates the protected
administrator group but does not add any user to it. WEBFLASH-001 additionally
owns an encrypted TTL grant table, private encrypted/versioned firmware bucket,
admin grant/revoke routes, authenticated access/download/result routes and bounded
audit events. Firmware downloads use five-minute presigned S3 URLs; Lambda never
proxies the binary.
The deployed password-recovery extension uses a separate reserved grant target,
five JWT-protected grant/access/start/result routes and the adapter's existing
local USB console command. It never sends the generated password to AWS.

USB-DIAG-001 adds another independent reserved target and five JWT-protected
grant/access/start/result routes. Its browser module sends only existing
read-only `profiles`, `wifi status`, `aws status` and `cache status` commands and
shows only allowlisted status-line prefixes. Diagnostic output remains local;
AWS receives only bounded grant and operation outcomes. Repository implementation
is complete. Change Set `usb-diag-001-20260917` added the five JWT routes and
updated the existing Lambda without deletion or replacement; stack, Lambda,
anonymous-denial and ungranted-subject smoke checks pass. Hosted portal and
physical USB acceptance passed with two users on 2026-09-17.
ADM-GRANT-001 adds an administrator-only inventory route over the same encrypted
grant table. It evaluates status, expiry and current WebFlash release identity on
the server and returns only the fields required by the Administration page. The
route was deployed through no-replacement Change Set `adm-grant-001-20260909` and
passed anonymous, non-admin and administrator smoke tests on 2026-09-09.

Schemas:

- `schemas/claim-record.schema.json`
- `schemas/vehicle-ownership-record.schema.json`
- `schemas/audit-event.schema.json`
- `schemas/lifecycle-operation-record.schema.json`

Create the deterministic local ZIP with:

```sh
tools/aws/package_onboarding_lambda.sh
```

Packaging does not upload or deploy the artifact by itself. Every update still
requires an immutable uploaded Lambda package, explicit stack parameters and a
reviewed no-replacement Change Set. Firmware releases are separately packaged by
`tools/package_n16_webflash_release.py` (N16 default or explicit
`--target xiao-esp32c6`), uploaded to the private stack bucket and activated only
through exact target, flash geometry, version, size, SHA-256 and object-key
parameters. The backend exposes an exact bounded release catalog; each user grant
selects one target. An untargeted request with multiple active releases still
fails closed, while the portal may request one exact granted target explicitly.

DISPLAY-WEBFLASH-001 extends the repository catalog with an optional third target,
`waveshare-esp32-c6-lcd-128-b`. It is a `factory-install` release at offset `0x0`,
not an adapter application update. Its merged image is produced and checked by
`tools/package_display_webflash_release.py`; the packager verifies the reviewed
bootloader, partition table, display application and embedded version marker.
Change Set `display-webflash-001-20261010` activated the private
`MOT-DISPLAY-0.2-PRE1` artifact on 2026-10-10 without resource replacement or
changes to the existing XIAO/N16 releases and grants. Display grants remain
explicit and none was created by deployment. Physical first installation from
the hosted portal passed. PRE1 remains factory-install-only; a later
application-only display release requires positive MOT layout-marker,
partition-table and target verification before writing at `0x10000`.
Change Set `display-webflash-pre2-20261010` activated the physically accepted
PRE2 factory artifact without replacement. Existing PRE1 display grants are not
migrated and therefore do not authorize PRE2 until explicitly renewed. After
renewal, the hosted PRE2 factory flow was physically accepted on both supported
Waveshare displays.

PRE3 adds the separate `waveshare-esp32-c6-lcd-128-b-update` release. It writes
only the application at `0x10000` and never replaces the PRE2 factory target.
Its release metadata carries the required marker and partition hashes; the
browser validates both live regions before writing. Factory and update grants
remain distinct and are never migrated automatically.
The PRE3 catalog entry is active in AWS without resource replacement; XIAO
REV36, N16 REV38 and display factory PRE2 remain active with their prior hashes.
No PRE3 grant is created by deployment.

Review [the claim data model](../../../docs/architecture/onboarding-claim-data-model.md)
and [the lifecycle design](../../../docs/architecture/onboarding-device-lifecycle.md)
before deployment or lifecycle extension.

The active adapter catalog retains `C6-001-REV36-AWS` for `xiao-esp32c6` and
serves the official N16 production release
`C6-001-REV74-BLE-SCAN-MEMORY-GUARD` for
`nanoesp32c6-n16`. Both 1.28-inch C6 display
targets serve `MOT-DISPLAY-1.2.0-RC8`. Grants remain bound to exact target,
version and SHA-256 and are not migrated automatically.

The N16 catalog promotion used replacement-free Change Set
`n16-webflash-rev74-prod-20261109`. The exact 2,091,344-byte application has
SHA-256 `f3e2206331716e8956113b0fc3e8df052b159e87dabe351ba2b3f0f966e1a905`;
S3 full-object read-back confirmed the digest, AES256 encryption and versioned
object. Stack parameters and the effective Lambda environment resolve to the
same artifact. Existing REV71 grants remain unchanged and unauthorized for
REV74 until explicitly renewed.
The separate private recovery object contains the complete accepted N16 layout,
is 2,156,880 bytes and has SHA-256
`2d357c3f6a2b34d73e5521f07068d08de718330166a4d005c754904594c539b6`.
It is not exposed by WebFlasher and is reserved for maintainer-controlled USB
recovery.

The independent `waveshare-esp32-s3-touch-lcd-185c-v2` factory-install target
serves stable `MOT-DISPLAY-1.85-0.4.1` as a full 16 MB-layout image at offset
`0x0`. It is an ESP32-S3-only product path and does not share grants or flashing
workarounds with the existing ESP32-C6 targets.

Active successor `MOT-DISPLAY-1.85-0.5.1` closes the first-install/application
version gap. Its full image is 2,283,392 bytes with SHA-256
`8441dadf60722acf35b7d1d6e71b01851586ae5ee0c0a6b19211f1947496bc24` and
contains the exact OTA application whose SHA-256 is
`c12ecceaa4cb798e800f61ff0a10e6981f87bbdac8db09c9bbf85d0bb6a77b83`.
Change Set `webflash-display-185-0-5-1-20261106` replaced the quinary catalog
parameters and exact-object IAM permission in one replacement-free CloudFormation
update. Existing grants remain bound to their old version/hash and were not
migrated automatically.
