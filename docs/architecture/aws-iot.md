# AWS IoT and Portal Architecture

> **Status:** Partially implemented
>
> **Audience:** Developer, administrator and security reviewer
>
> **Last verified:** Existing live path in AWS; REV34 envelope repository candidate 2026-09-26

## Implemented data path

```mermaid
flowchart LR
    Device["MOT device"] -->|"MQTT/TLS 8883\nunique X.509 certificate"| IoT["AWS IoT Core"]
    IoT -->|"mot/# rule"| Ingest["State ingestion Lambda"]
    Ingest --> State["DynamoDB vehicle-state"]
    Ingest -.->|"optional bounded buckets"| History["DynamoDB vehicle-history\n31-day TTL"]
    Ingest --> Connections["DynamoDB live-connections"]
    Ingest --> Access["DynamoDB user-vehicle-access"]
    Ingest -->|"post_to_connection"| WSS["WebSocket API"]

    Portal["Static portal"] -->|"Bearer access token"| HTTP["HTTP Vehicle API\nJWT authorizer"]
    HTTP --> VehicleApi["Vehicle API Lambda"] --> State
    VehicleApi --> Access
    VehicleApi --> History
    Portal -->|"access_token on WSS connect"| Authorizer["WebSocket JWT authorizer"]
    Authorizer --> WSS
```

The browser never receives device certificates or private keys.

An optional repository-qualified private integration fetches authorized Vehicle
API snapshots from the ioBroker node and relays versioned envelopes to its local
TLS MQTT broker. This pull path requires no inbound broker reachability and stores
no broker credential in AWS. See [Authorized AWS snapshot bridge to private
MQTT](../tools/aws-private-mqtt-bridge.md).

## Identity domains

| Identity | Current representation | Purpose |
|---|---|---|
| Device | AWS IoT Thing name + X.509 certificate | Authenticate one physical device to AWS IoT |
| Vehicle | `vehicleId` in topic and DynamoDB partition key | Group telemetry for a vehicle |
| User | Cognito `sub` in access token | Authenticate a portal user |
| Ownership/access | `UserVehicleAccess` keyed by Cognito `sub` + `vehicleId` | Authorize portal REST/WebSocket access |

The ownership/access relationship is deployed in development and defaults to deny.
ONB-001.A validated isolation with two controlled Cognito identities, including
guessed-ID denial and live revocation/recovery. Production configuration and the
controlled claim lifecycle remain release gates.

## Required onboarding boundary

```mermaid
sequenceDiagram
    participant Admin as Beta administrator
    participant User as Beta user
    participant Portal
    participant Backend
    participant Device
    participant IoT as AWS IoT

    Admin->>Backend: Invite user and register provisionable device
    User->>Portal: Sign in through Cognito
    User->>Portal: Enter/scan one-time claim proof
    Portal->>Backend: Claim vehicle identity with user token and proof
    Backend->>Backend: Atomically bind user and vehicleId
    Backend-->>Portal: Return only authorized vehicle
    Device->>IoT: Continue telemetry with device certificate
```

This is the reviewed B2/B3 boundary, not yet an implemented API contract. The
physical `deviceId`, Thing and certificate are inventory/provisioning identities;
they are not added to the B2 DynamoDB claim transaction. Replacement and transfer
use the separate, resumable B3 lifecycle.

## Device credentials

Each beta device must have its own:

- AWS IoT Thing;
- certificate and private key;
- least-privilege IoT policy;
- Thing name used as MQTT client ID;
- explicit vehicle association.

Current firmware loads the AWS endpoint, Thing name, vehicle ID, root CA,
certificate and private key from LittleFS. Local credential folders are temporary
operator inputs and are ignored by Git.

## Current topic namespace

```text
mot/<vehicleId>/display/...
mot/<vehicleId>/charging/...
mot/<vehicleId>/bms/...
mot/<vehicleId>/access/...
mot/<vehicleId>/location/...
mot/<vehicleId>/system/...
mot/<vehicleId>/status/...
mot/<vehicleId>/range/profile/v1
```

The current IoT Rule consumes `mot/#`. Per-device IoT policy enforcement and
server-side vehicle access enforcement remain distinct controls.

The optional range-profile candidate is the first bounded cloud-to-adapter
value in this namespace. An authorized OWNER request to the vehicle range
forecast endpoint publishes one retained, versioned profile to the exact
vehicle topic. The adapter policy grants only subscribe/receive for its own
vehicle ID. The adapter rejects mismatched identity, stale revision, invalid
bounds or expiry, persists only the last validated profile and computes the
current range locally from live SOC. This retained topic is not a general remote
configuration framework and carries no command or actuator semantics.

REV34 adds `mot/<vehicleId>/telemetry/state/v1` for the periodic C6 state. The
firmware sends one bounded JSON envelope instead of the previous scalar burst.
The State-ingestion and Notification Lambdas detect this exact suffix, validate
identity, timestamp, sequence, size, key allowlist and value types, then reuse
the existing scalar processing internally. Older firmware continues publishing
scalar suffixes with no per-vehicle migration switch. Consequently DynamoDB
State rows, History samples, live WebSocket events, notification state and the
authorized Vehicle API JSON retain their existing shape.

This first migration slice reduces device MQTT publishes and external IoT Rule/
Lambda invocations. It intentionally still performs one State write per included
logical signal to keep every downstream contract stable; a later storage-layout
optimization must be measured and versioned independently. The backend changes
were deployed narrowly on 2026-09-26 and passed direct plus productive-IoT smoke
tests for valid/invalid Envelope and legacy scalar coexistence. The intentionally
direct code/rule rollout avoided unrelated CloudFormation drift; encrypted
rollback artifacts are retained and the next reviewed stack update must
reconcile the known code/rule drift from the repository template.

The state-ingestion Lambda stores topic suffixes generically, so the repository's
new pack voltage/current/power and provisional cell-extrema suffixes need no
backend schema migration. Portal rendering and all three firmware-family
publishers are implemented. The C6 AWS profiles compile, but C6 credentials,
physical WiFi/TLS publication and hosted-portal display remain unvalidated.

## History and offline-cache backfill

The AWS standard enables bounded History and offline-cache backfill for all
vehicle IDs. Portal reads remain scoped to authorized vehicle assignments.
See [Telemetry History](telemetry-history.md) for the adapter-side prerequisites.

## Isolated offline-cache test lane

CACHE-001 has a separate CloudFormation stack `mot-cachetest`. It listens only to
the exact `mot-test/cache-xiao-01/history/backfill/v1` topic and owns a separate
on-demand table with three-day TTL, one bounded Lambda, short-retention logs, an
error alarm and a dedicated Thing/policy. It has no Cognito, portal API, live
State table or WebSocket resources.

A synthetic 2026-08-20 smoke test stored one SOC and one Speed point; replaying
the identical batch stored no additional rows and reported two duplicates. A
consistent read of the operational State table returned zero rows for the test
vehicle. Device certificate attachment and the physical no-GPS XIAO outage test
remain pending.

## Not currently implemented

- deployed account invitation/device-claim backend (B1/B2 exist locally only);
- production telemetry history beyond the bounded pilot;
- Device Shadow integration;
- Fleet Provisioning and certificate rotation;
- remote OTA/AWS IoT Jobs;
- ownership transfer and self-service recovery.

## Related documents

- [AWS IoT target ADR](../adr/ADR-0004-aws-iot-target-architecture.md)
- [Email delivery and domain operations](../administrator/aws/email-delivery.md)
- [Authentication](authentication.md)
- [Credential handling](../security/aws-iot-credentials.md)
- [Active work](../governance/WORK_ORDER.md)
- [AWS roadmap](../roadmap/aws-iot.md)
