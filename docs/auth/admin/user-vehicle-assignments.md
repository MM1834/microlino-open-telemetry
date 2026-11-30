# User-to-vehicle assignment operations

> **Status:** Controlled beta administrator procedure
>
> **Scope:** Development/beta assignments only; no public self-service claiming

## Safety boundary

Use the Cognito `sub` as the user key and the application `vehicleId` as the
vehicle key. Never use an email address, username, Thing name or certificate ID as
a substitute. Resolve the target stack, region, table, subject and vehicle with
read-only commands before making a change. Do not place tokens, passwords or device
credentials in assignment records or command transcripts.

Each change requires a reviewed operator ticket or work-package reference. Record
`createdAt`, `updatedAt` and a non-personal `source`. The current roles are the
single vehicle `OWNER` and zero or more read-only `VIEWER` assignments. An unknown
role must not be invented during an incident.

## Grant or revoke shared read access

Use the guarded viewer workflow for an existing Cognito username. It is read-only
without `--apply`, requires exactly one active owner, refuses owner conversion and
writes the access change plus audit event atomically:

```bash
python3 tools/aws/admin_vehicle_viewer_access.py grant \
  --username <COGNITO_USERNAME> \
  --vehicle-id <VEHICLE_ID> \
  --source <WORK_PACKAGE_OR_TICKET>
```

After reviewing the plan, repeat with `--apply`. Revocation uses `revoke` with the
same arguments. It changes only an existing `ACTIVE/VIEWER` record to `REVOKED`.
Never create a second `OWNER` to approximate sharing.

## Read-only verification

Obtain the table name from the selected stack:

```bash
aws cloudformation describe-stacks \
  --stack-name <STACK_NAME> \
  --region <REGION> \
  --query "Stacks[0].Outputs[?OutputKey=='UserVehicleAccessTableName'].OutputValue | [0]" \
  --output text
```

Resolve the Cognito subject through the approved user-pool administration process,
then verify the intended vehicle ID against the state/device inventory. Query the
exact subject before changing it:

```bash
aws dynamodb query \
  --table-name <ACCESS_TABLE> \
  --key-condition-expression 'userSub = :subject' \
  --expression-attribute-values '{":subject":{"S":"<COGNITO_SUB>"}}' \
  --region <REGION>
```

## Create an assignment

For ONB-001.B1, prefer the guarded workflow tool. Without `--apply` it performs
only inventory and conflict checks:

```bash
python3 tools/aws/admin_onboard_beta_user.py \
  --email <BETA_USER_EMAIL> \
  --vehicle-id <VEHICLE_ID>
```

Review its privacy-safe plan result. Add `--apply` only under an approved beta
onboarding operation. The tool invites a missing Cognito user, rejects another
ACTIVE owner, refuses implicit reactivation of REVOKED access and conditionally
creates an ACTIVE/OWNER assignment. Cognito success followed by assignment failure
is intentionally recoverable by rerunning after review.

The lower-level command below remains the manual recovery/reference procedure.

Create only if the composite key does not already exist. Replace every placeholder
locally and review the final command before execution:

```bash
aws dynamodb put-item \
  --table-name <ACCESS_TABLE> \
  --item '<REVIEWED_ASSIGNMENT_JSON>' \
  --condition-expression 'attribute_not_exists(userSub) AND attribute_not_exists(vehicleId)' \
  --region <REGION>
```

The reviewed JSON contains only `userSub`, `vehicleId`, `status=ACTIVE`,
`role=OWNER`, ISO-8601 `createdAt`/`updatedAt`, and `source`. A failed condition means
the record already exists: stop and inspect it; do not overwrite it blindly.

## Revoke access

Prefer an auditable status transition over deletion. Update the exact composite key
to `REVOKED`, set `updatedAt`, and require the old status to be `ACTIVE`. Then verify
that REST access is denied and that the live fan-out removes an existing connection.
Physical device credentials are a separate identity boundary and are not rotated by
this operation.

## Required post-change evidence

- query the exact subject and confirm vehicle, status and role;
- test the assigned or revoked REST path with a controlled account;
- test the WebSocket subscription and fan-out behaviour;
- record stack, region, Git revision, operator reference and result without secrets;
- escalate any cross-user disclosure and block beta release.

## Related documents

- [User-pool operations](user-pool-operations.md)
- [Authorization foundation](../../architecture/onboarding-authorization.md)
- [ONB-001.A validation](../../testing/ONB-001-A-validation.md)
- [ONB-001.B controlled onboarding](../../project/sprints/ONB-001-B.md)
- [Live WebSocket API](../../api/live-websocket-api.md)
