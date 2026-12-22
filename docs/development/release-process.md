# Release process

> **Status:** Current release workflow
>
> **Audience:** Release maintainer

## Branch and environment model

- Feature branches contain reviewed increments.
- `develop` is the integration branch for release candidates.
- `main` contains accepted repository releases.
- There is no `deploy` branch. A deployed environment must be recorded against an
  exact commit; deployment state is not inferred from a branch name.

Portal paths such as `/motbeta/` identify hosted environments, not Git branches.
Pilot users are operationally supported early users, not a separate account type.

## Feature integration

1. Commit and push the feature branch.
2. Run the full tests and document external validation against the exact commit.
3. Open a pull request from the feature branch to `develop`.
4. Review scope, secrets/ignored artifacts, release notes and deferred behaviour.
5. Merge only after the active sprint gates pass.

Prefer the repository host's pull-request merge controls. Do not merge an active
feature branch directly into `main`.

## Release candidate

After integration into `develop`:

1. verify the exact deployed commit and effective cloud configuration;
2. run the controlled pilot and rollback checks;
3. create release notes listing included, deferred and known-risk behaviour;
4. use a prerelease tag only when the maintainer has approved its version and
   evidence.

## Main release

1. Fetch the current remote branches and confirm that `develop` contains every
   intended change from `main`.
2. Resolve divergent history through a reviewed integration branch or pull
   request; do not discard either side.
3. Open and review a pull request from the accepted `develop` state to `main`.
4. Re-run release gates on the exact merge candidate.
5. Merge, create the approved annotated release tag, and push the tag.
6. Record deployment commit, configuration, smoke-test evidence and rollback
   point.

Firmware upload, device credential mutation, cloud deployment and public portal
promotion remain separately approved operations. A Git merge alone authorizes
none of them.

## Firmware production dependency gate

A firmware build must not be labelled or promoted as `PROD` until its complete
delivery chain has been reviewed. For every new adapter or display production
version, the release record must mark each item below as updated, unchanged and
verified, or not applicable with a reason:

1. **Application artifact:** exact target, version, flash/partition contract,
   size and SHA-256 are immutable and reproducible.
2. **First installation and recovery:** a target-specific factory/provisioning
   image contains the exact released application plus the accepted bootloader
   and partition table. The canonical WebFlash first-install pointer must not
   remain on an incompatible predecessor.
3. **MOT OTA:** release catalog, predecessor/successor binding, downloaded
   artifact, signature, rollback and device-reported running version agree with
   the production application.
4. **WebFlash and portal:** manifests, catalog entries, cache/version markers,
   administrator grants and user-facing version text resolve to the same
   immutable artifact. Existing grants are never migrated implicitly.
5. **Adapter/display compatibility:** BLE protocol, supported target identity,
   pairing, telemetry and recovery behaviour are regression-tested against the
   oldest supported counterpart.
6. **Cloud permissions:** every required AWS IoT topic, IoT Job action, exact S3
   object permission, Lambda/IAM policy and KMS/signing permission is reviewed.
   Policy extensions remain least-privilege and target-specific; an application
   release is not complete while its required policy is absent.
7. **Operations and rollback:** deployment order, rollback artifact, monitoring,
   audit record and owner are recorded before promotion.

This is a dependency-closure gate, not a requirement to change every component
for every release. An unchanged dependency still requires explicit compatibility
evidence. A newer OTA application without a matching first-install path is a
candidate, not a complete production release.

### WebFlash qualification for new chips and boards

Before enabling a new WebFlash target, compare the browser ROM-loader sequence
with the supported vendor CLI on the exact board and USB interface. Perform
any chip-specific flash-bus initialization **before** the first JEDEC flash-ID
read. On the supported ESP32-C6 and ESP32-S3 ROM paths this means SPI_ATTACH with
the default routing (eight zero bytes); do not assume other chips use the same
command or payload.

On physical hardware, verify that the browser detects the expected chip and
flash size and, where a RAM stub is used, that the flash ID agrees before and
after starting the stub. Missing, invalid or inconsistent IDs must stop the
operation before writing. A ROM response alone does not prove flash access;
an invalid JEDEC ID does not by itself prove a bad USB cable. Use a read-only
vendor CLI comparison to distinguish transport and initialization issues.

Qualify the approved write scope, verification and reboot in the browser on
the target hardware. For a factory-install target, use a test device that may
be overwritten; cover factory and previously installed firmware states when
both are supported. Record the evidence and update portal asset cache versions
when releasing a changed loader.

## Production telemetry compatibility

Before releasing firmware that adds a telemetry field or changes its type,
verify the field contract against the effective production AWS ingest code.
Deploy and verify any required AWS compatibility update before promoting the
firmware. An unknown envelope field being skipped is a fallback and does not
qualify the field for release.

Before approving a production ingest change, test representative envelopes
from existing firmware and the candidate, including optional hardware fields
such as BM6 telemetry. Verify that unknown additions do not suppress valid
signals and that legacy single-topic publishers remain compatible. After
deployment, confirm fresh broker data reaches the production live-state table.
Record the exact firmware revision, AWS template and Lambda code hash, approved
change set, smoke-test timestamps and recoverable previous deployment artifact.
Review all resources in the change set, including code changes bundled with
configuration-only work, before obtaining production approval.

### State-Ingest preflight

Run the read-only release check on the exact template proposed for PROD:

```sh
python3 tools/aws/check_state_ingest_release.py candidate.yaml /private/path/new-evidence-dir
```

The checker downloads the running Lambda ZIP, verifies its AWS code hash and
saves the ZIP, source diff and revision record in a new private directory.
The contract cases exercise the candidate handler with local storage mocks:
REV67, REV74 with BM6 fields, unknown additions, invalid known values and a
legacy scalar publish. Add a case for fields introduced by the firmware
candidate. Keep real owner or location data out of checked-in fixtures.

Any nonempty Lambda diff blocks the check by default, even for a
configuration-only release. Review `code.diff` against the approved scope.
If the candidate omits a live fix, reconcile that fix into the managed
template and rerun. For an intentional code change, record approval of the
template and diff hashes and rerun with `--reviewed-diff-sha256` and a new
evidence directory. This flag records the exact reviewed diff and does not
authorize deployment or bypass failed contract tests.

Inspect the CloudFormation Change Set for the checked template, then rerun
the preflight immediately before execution. If the production revision,
template hash or reviewed diff has changed, stop and review again. Coordinate
production writes across chats so no other deployment runs between the final
check and execution. In the release record, link the evidence directory or
its private archival location and record the firmware revisions, approved
Change Set ID, and the post-deploy broker and live-state smoke-test timestamps.
After a direct hotfix, reconcile CloudFormation before any subsequent stack
update that can write the function.

## Current release candidate

The active release definition is
[`v1.0.0-rc.1` — Repository and Documentation Consolidation](../project/sprints/V1.0.0-RC.1.md).
It carries forward the accepted REL-001 pilot baseline. The RC label does not
authorize a final `v1.0.0` tag or a general-public deployment.
