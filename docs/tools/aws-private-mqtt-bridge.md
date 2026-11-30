# Authorized AWS snapshot bridge to private MQTT

> **Status:** Repository-qualified first vertical slice; deployment pending
>
> **Audience:** Private MQTT/ioBroker operator and security reviewer

## Decision

The first implementation is a pull service on the ioBroker node. It makes
outbound HTTPS requests to the existing JWT-protected Vehicle API and publishes
the returned authorized state to the private TLS MQTT broker. It does not open an
inbound MQTT port, place broker credentials in AWS or reuse a device AWS IoT
certificate.

The relay publishes one unchanged version-1 envelope to
`mot/<vehicleId>/telemetry/state/v1`. The existing
[MQTT envelope bridge](mqtt-envelope-bridge.md) optionally expands it into the
established retained scalar topics. This composition preserves ioBroker object
IDs, SQL History assignments, Grafana queries and Node-RED flows without
duplicating the scalar mapping in the AWS fetcher.

Direct scalar expansion in the fetcher was rejected: it would duplicate schema,
ordering, retained-key inventory and consent cleanup logic. An AWS push service
was also rejected for this slice because it would require AWS to reach the broker
and store broker trust/authentication material. It can be reconsidered only for a
broker with a deliberately public TLS endpoint and a reviewed secret-rotation,
egress, cost and failure model.

## Trust and authorization model

- A dedicated Cognito bridge user has only the required active
  `UserVehicleAccess` records. The API remains the authoritative vehicle filter.
- `MOT_BRIDGE_VEHICLES` is an additional local restriction, never a substitute
  for server-side authorization.
- The local service exchanges a bounded Cognito refresh token for one-hour access
  tokens and keeps tokens out of logs and state files. A production enrollment
  flow obtains the initial token through one interactive Cognito SRP login. The
  password is hidden, never stored and discarded after authentication; the helper
  atomically writes only the refresh token to the root-owned environment file.
  Do not copy a browser access token into the service.
- Removing `UserVehicleAccess` takes effect on the next successful vehicle-list
  poll. The relay then sends a retained envelope tombstone; the local expander
  removes all retained derived scalar values. A network/API failure does not
  masquerade as revocation and therefore does not delete state.
- Cognito refresh-token revocation stops future renewal. Removing vehicle access
  remains necessary for immediate data-scope revocation while an access token is
  still valid.
- The broker identity is dedicated and may publish only
  `mot/+/telemetry/state/v1`. TLS hostname/chain validation and either a dedicated
  username/password or mTLS identity are mandatory. AWS, adapter and ioBroker
  administrator credentials are prohibited.

## Runtime semantics

- Default polling is once per 60 seconds and cannot be configured below 15
  seconds. Each cycle performs one vehicle-list request plus one snapshot request
  for each locally allowed, server-authorized vehicle.
- The local cap defaults to ten vehicles. API `429`, authorization failure,
  timeout and broker failure use bounded exponential retry with jitter; no busy
  loop is permitted.
- Only snapshots with a newer `updatedAt` are published. Sequence and source time
  persist across restart; QoS 1 acknowledgement precedes state commit.
- Envelopes are retained. Reconnect does not duplicate an unchanged snapshot.
  Consumers must use `status/online`, last-seen and per-signal age rather than
  interpreting retained values as fresh.
- Location is excluded by default. Enabling it requires explicit operator/owner
  consent and a completed end-to-end retained-location deletion test.
- Schema, scalar count and 4096-byte limits fail closed. This prevents silently
  truncating state and accidentally tombstoning valid scalar topics.

## Installation outline

Install the same `paho-mqtt>=2,<3` dependency used by the local expander, place
the repository/package at `/opt/mot-aws-snapshot-bridge`, and copy
`mot-aws-snapshot-bridge.env.example` to `/etc/mot-aws-snapshot-bridge.env` with
mode `0600`. Keep the persistent state directory writable only by the service
identity. The supplied `mot-aws-snapshot-bridge.service` applies a bounded systemd
sandbox.

```text
Vehicle API --HTTPS/JWT--> aws_snapshot_bridge.py
    --MQTTS retained envelope--> envelope_bridge.py
    --MQTTS retained scalars--> ioBroker / SQL History / flows
```

Suggested broker ACLs:

```text
user mot-aws-snapshot-bridge
topic write mot/+/telemetry/state/v1

user mot-envelope-bridge
topic read mot/+/telemetry/state/v1
topic write mot/+/display/#
topic write mot/+/access/#
topic write mot/+/charging/#
topic write mot/+/bms/#
topic write mot/+/location/#
topic write mot/+/system/#
topic write mot/+/journey/#
topic write mot/+/status/#
```

## ioBroker History and the independent logger reference

The bridge deliberately has no SQL driver and creates no table. ioBroker's MQTT
adapter receives the expanded paths such as
`mqtt.2.mot.<vehicleId>.display.soc`; the existing ioBroker History configuration
then remains the only MySQL/MariaDB writer. Existing per-state debounce,
change-only, retention and aggregation settings therefore continue to apply.

The independently supplied `mot-logger.py`, `schema.sql` and optional
`mariadb2`/`mariadb3` sinks demonstrate that the authorized REST/WebSocket source
is usable, but implement a different ownership model: they store the Cognito user
password locally and write directly to up to three SQL schemas. This repository
bridge does not adopt those database paths, `PyMySQL`, the custom schema or the
special GPS/end-of-drive tables. Comparable derived views should be built from
the established ioBroker History data only when they are still needed.

The reference logger's WebSocket-first approach is also deferred for this first
slice. A live WebSocket message represents one scalar update, whereas the local
expander expects a complete state envelope and treats omitted keys as removal.
Adding WebSocket later therefore requires a persistent per-vehicle accumulator,
snapshot reconciliation across the subscribe race, per-key timestamps and the
same authorization-revocation cleanup; it must not forward one live event as a
partial envelope.

## Monitoring, cost and rollback

Log only structured status, vehicle ID and error category. Alert on repeated
token/API/broker failures, restart loops, rejected oversize state and growing
snapshot age. Record API requests and envelopes per vehicle; the default
one-vehicle cadence is about 2,880 API requests and at most 1,440 MQTT publishes
per day, normally fewer because unchanged snapshots are suppressed. Use API
Gateway/Lambda alarms and the existing AWS Budget rather than unbounded polling.

Rollback is local: stop/disable the fetcher, publish the envelope tombstone if
the retained private copy must be removed, and revoke the bridge user's vehicle
access plus refresh token. AWS ingestion, firmware and portal continue unchanged.

No production AWS resource, Cognito user, authorization record, broker account,
ACL or certificate is created by this repository slice.

## One-time Cognito SRP enrollment

Install `requirements-bootstrap.txt` into the bridge virtual environment, then
run `bootstrap_cognito_refresh.py` as root. For the current beta account:

```bash
sudo /opt/mot-aws-snapshot-bridge/venv/bin/python \
  /opt/mot-aws-snapshot-bridge/tools/mqtt/bootstrap_cognito_refresh.py \
  --env /etc/mot-aws-snapshot-bridge.env \
  --region eu-north-1 \
  --user-pool-id eu-north-1_vbMnyGtc0 \
  --client-id 2ekjdine65i98tq6hhonce2gmq \
  --username be07@microlino-open-telemetry.ch
```

The command prompts for the password without echo and writes
`MOT_COGNITO_REFRESH_MODE=idp`, the region and the returned refresh token. It
does not print the token. Afterwards verify file ownership/mode, start the bridge
and confirm that `/api/vehicles` exposes only the expected authorized vehicle.
Delete the bootstrap dependency from the runtime virtual environment later if a
minimal installed dependency set is required; the running bridge uses only the
Cognito public IDP HTTPS endpoint and does not import `pycognito`.
