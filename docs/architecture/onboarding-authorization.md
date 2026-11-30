# Portal Onboarding Authorization Foundation

> **Status:** Deployed and end-to-end validated in the controlled AWS development stack
>
> **Audience:** Portal, backend and security developer

## Identity boundary

| Identifier | Authority | Purpose |
|---|---|---|
| Cognito `sub` | Cognito access token | Stable portal-user identity |
| `vehicleId` | MOT application/backend | Authorization resource and telemetry namespace |
| `deviceId` | Physical MOT unit | Inventory/support identity; later onboarding input |
| Thing name/certificate | AWS IoT | Device-to-cloud identity, never portal ownership |

Authentication alone grants no vehicle access. Assignment is stored server-side in
`UserVehicleAccess` using partition key `userSub` and sort key `vehicleId`. Only an
item with `status=ACTIVE` and the explicit role `OWNER` or `VIEWER` authorizes
read access. `OWNER` remains unique per vehicle; `VIEWER` is a revocable shared
read role and does not represent ownership or permit claim/transfer operations.

## REST enforcement

- `/health` remains public and contains no user/vehicle data.
- `/api/vehicles` reads ACTIVE assignments for the validated JWT subject and loads
  only those vehicle summaries; it no longer scans the state table.
- `/api/vehicles/{vehicleId}/snapshot` verifies ACTIVE access before reading state.
- missing subject returns 401; missing/inactive assignment returns the same 404 as
  an unknown vehicle to reduce identifier enumeration.

## WebSocket enforcement

The request authorizer validates the access token and passes only subject and token
expiry to the handler. The connection record expires at the token expiry; ping does
not extend it. Every subscribe/switch checks ACTIVE assignment.

Telemetry fan-out rechecks token expiry and current assignment. Expired or revoked
connections are deleted before data is sent. This favours correctness over read
cost for the small beta fleet; caching/scaling is deferred until measurements exist.

The first 2026-08-03 live revocation test confirmed REST denial but found that
merely deleting a connection record left the browser socket visibly connected. The
deployed follow-up closes the API Gateway connection during heartbeat/fan-out
revocation and has the portal periodically resynchronize its assignment list. A
real-telemetry `pioneer` retest removed and restored vehicle, CLOUD, LIVE, telemetry
and OBD2 state without reload.

## Controlled beta administration

ONB-001.A intentionally provides the authorization substrate, not public claiming.
Maintainers create ACTIVE assignments through a reviewed administrative procedure.
The initial migration assigned the two existing development vehicles to the sole
existing confirmed Cognito subject. ONB-001.B adds invitation/claim lifecycle and
portal UI.

An existing user can receive or lose `VIEWER` access through the guarded
`tools/aws/admin_vehicle_viewer_access.py` workflow. Its assignment change and
onboarding-audit event are one DynamoDB transaction. The tool fails closed unless
the vehicle has exactly one active owner and never converts an owner into a viewer.

## Deployment boundary

The template has no wildcard CORS or localhost callback/logout defaults. Deployments
must supply exact environment values. The development deployment uses the exact
`http://localhost:8080` origin and matching local callback/logout URLs. Local tests
compile all inline Lambda code and exercise cross-user REST/WebSocket denial, expiry
and revocation. Deployment, smoke checks and authenticated two-user/two-vehicle
validation passed in the controlled development stack. Production configuration
must repeat the gate.

## Related documents

- [ONB-001.A validation plan](../testing/ONB-001-A-validation.md)
- [Cloud risk register](../security/cloud-risk-register.md)
- [Vehicle API](../api/vehicle-api.md)
- [Live WebSocket API](../api/live-websocket-api.md)
