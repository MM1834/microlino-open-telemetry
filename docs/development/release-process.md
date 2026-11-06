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

## Current release candidate

The active release definition is
[`v1.0.0-rc.1` — Repository and Documentation Consolidation](../project/sprints/V1.0.0-RC.1.md).
It carries forward the accepted REL-001 pilot baseline. The RC label does not
authorize a final `v1.0.0` tag or a general-public deployment.
