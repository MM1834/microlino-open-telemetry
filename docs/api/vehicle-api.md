# Vehicle REST API

> **Status:** Deployed and multi-user validated in the controlled AWS development stack
>
> **Audience:** Portal developer, backend developer and administrator
>
> **Source of truth:** `cloud/aws/foundation/template.yaml`

## Trust boundary

API Gateway validates a Cognito JWT before vehicle requests reach the Lambda.
ONB-001.A additionally derives the Cognito `sub` in Lambda and checks server-side
`UserVehicleAccess` assignments. Read routes accept only explicit active `OWNER`
or `VIEWER` assignments. The development deployment passed symmetric
cross-user list and guessed-ID negative tests.

## Endpoints

### `GET /health`

Public. Returns service, project, environment and server UTC information. It must
not return vehicle or user data.

### `GET /api/vehicles`

Requires a JWT accepted by `VehicleApiJwtAuthorizer`. Queries ACTIVE `OWNER` and
`VIEWER` assignments
for the authenticated subject, then returns summaries only for those vehicles. It
does not scan the vehicle-state table.

### `GET /api/vehicles/{vehicleId}/snapshot`

Requires a JWT and ACTIVE assignment. The handler checks access before querying the
DynamoDB state partition. Unknown, inactive and unassigned vehicle IDs share the
same non-enumerating 404 response.

For REV49 Pioneer adapters the snapshot may additionally contain the string
values `vehicle/vcu_software_version`, `vehicle/ipc_software_version` and
`vehicle/bdu_software_version`. They originate from passive cyclic CAN frames;
absence means no corresponding broadcast has been observed.

### `GET /api/vehicles/{vehicleId}/history?hours=24|168|720`

Requires the same JWT and ACTIVE OWNER or VIEWER assignment as the snapshot
route. It returns a
bounded SOC, charging, plugged, speed, signed-power and 12-V board-network series.
`supplySource=bm2_ble_history` marks two-minute BM2 records whose UTC timestamp
was reconstructed by the adapter; `supplySource=bm6_ble_history` marks equivalent
30-minute BM6 records. `bm2_ble` and `adapter_adc` identify ordinary live samples.
The authorization is still vehicle-scoped: the feature does not reveal another
user's or vehicle's history. Supported response resolutions are 5
minutes for 24 hours, 30 minutes for 7 days and 2 hours for 30 days. Other ranges
return HTTP 400; unknown or unassigned vehicles return the non-enumerating 404.

The chart route is deployed. A 2026-08-11 extension adds the
nullable `rangeForecast` object, calculated from raw 30-day SOC, changed-odometer
and charging history. Its fields are `effectiveKmPerSoc`,
`historicalKmPerSoc`, `confidence`, `distanceKm`, `socUsed`, `tripCount` and
`windowDays`. The backend extension is deployed; the corresponding static portal
upload remains separate.

## Authentication

The HTTP API JWT authorizer uses:

- issuer: the stack's Cognito User Pool;
- audience: the dashboard User Pool Client ID;
- identity source: `Authorization` header.

The dashboard sends:

```http
Authorization: Bearer <access-token>
```

## Response behaviour

- JSON responses use `cache-control: no-store`;
- missing snapshots return HTTP 404;
- a missing vehicle path value returns HTTP 400;
- unknown routes return HTTP 404;
- API Gateway handles invalid/missing JWTs before Lambda.

## Deployment gate

Run cross-user list/snapshot tests after deployment. The client-selected `vehicleId`
is never sufficient evidence of authorization.

## Related documents

- [Authentication architecture](../architecture/authentication.md)
- [Live WebSocket API](live-websocket-api.md)
- [AWS architecture](../architecture/aws-iot.md)
- [Onboarding authorization](../architecture/onboarding-authorization.md)
