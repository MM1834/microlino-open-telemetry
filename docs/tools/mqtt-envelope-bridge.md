# MQTT envelope bridge for ioBroker

> **Status:** Repository-qualified; physical ioBroker pilot accepted
>
> **Audience:** Private MQTT/ioBroker operator

## Purpose

The bridge expands every retained MOT `telemetry/state/v1` JSON envelope back
into retained scalar MQTT topics. It allows the ioBroker MQTT adapter, existing
SQL history assignments and Node-RED flows to keep their established object
IDs. For example:

```text
mot/pioneer/telemetry/state/v1
    -> mot/pioneer/display/soc
    -> mot/pioneer/charging/plugged
    -> mot/pioneer/bms/vehicle_power_w
```

With an ioBroker MQTT instance numbered `2`, these normally appear as:

```text
mqtt.2.mot.pioneer.display.soc
mqtt.2.mot.pioneer.charging.plugged
mqtt.2.mot.pioneer.bms.vehicle_power_w
```

The implementation is [envelope_bridge.py](../../tools/mqtt/envelope_bridge.py).
It is not tied to Pioneer or to one ioBroker instance. The default subscription
`mot/+/telemetry/state/v1` handles every vehicle on the broker; an optional
allowlist can restrict it.

## Behaviour and compatibility

- validates the 4096-byte version-1 envelope, topic/payload vehicle identity,
  metadata, key syntax and scalar value types;
- publishes numbers as numeric text, booleans as `true`/`false` and strings
  without additional JSON quotes;
- uses MQTT QoS 1 and retained output;
- never subscribes to the scalar output and therefore cannot loop normally;
- rejects a recursive `telemetry/state/*` value key fail-closed;
- persists the last sequence, timestamp and expanded key set;
- ignores duplicate/out-of-order retained envelopes after restart;
- on a standards-compliant MQTT broker, deletes retained scalar values that
  disappear from a later envelope. This is particularly important when local
  location consent is withdrawn;
- treats an empty retained envelope as an explicit source-revocation tombstone,
  deletes every derived retained scalar recorded for that vehicle and forgets
  its local sequence/key state. Ordinary invalid JSON remains fail-closed.

The state file must be on persistent storage. Deleting it does not delete MQTT
data, but loses the key inventory needed to remove fields omitted by the next
envelope.

This preserves topic/object compatibility, not original message frequency.
History receives one update per new envelope rather than one independent update
per CAN signal. Existing Grafana queries remain valid.

## ioBroker MQTT server requirements

The ioBroker MQTT adapter in server mode stores received MQTT payloads as
ioBroker states and is not behaviorally identical to a standalone MQTT broker.
For a continuously connected envelope bridge, enable the instance option
**Send states (ack=true) too** (German UI: **Zustände mit `ack=true` ebenfalls
senden**). Firmware publishes are stored as acknowledged states; without this
option, ioBroker may expose an updated `telemetry/state/v1` object while the
already connected bridge receives no live update. A newly connected diagnostic
client can still see a connection-time copy, which can hide the configuration
error.

Expected bridge journal for a new envelope is:

```text
{"status":"expanded","vehicleId":"pioneer","published":31,"cleared":0}
```

The following connection-time pair is normal with ioBroker:

- `retained=false`: ioBroker publishes its known state to the new client;
- `retained=true`: retained delivery of the same state.

The bridge identifies the second copy by `sampledAt` and `sequence` and reports
it as `duplicate`. It does not suppress unchanged individual values: every
accepted newer envelope republishes every scalar contained in `values`.

### Retained deletion limitation

The ioBroker MQTT server can convert a zero-length retained tombstone for an
existing numeric state into the literal payload `NaN`, store it in its States DB
and send it again on later client connections. A diagnostic symptom is:

```text
mot/old-vehicle/telemetry/state/v1 retained=True length=3 payload=b'NaN'
```

This is not a valid MOT envelope and is rejected fail-closed. Remove obsolete
envelope states such as
`mqtt.2.mot.<old-vehicle>.telemetry.state.v1` through the ioBroker object
administration, then reconnect and verify that only active vehicle topics are
delivered. Do not rely on MQTT empty-payload deletion alone with the ioBroker
server. The same limitation applies when the expander tries to tombstone a
derived scalar omitted by a later envelope. A standalone standards-compliant
broker remains the required path when automatic retained cleanup, especially
location-consent revocation, must be guaranteed.

## Broker permissions

Use a dedicated bridge identity. It needs subscribe access only to the envelope
and publish access only to approved scalar categories. Example Mosquitto ACL:

```text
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

Do not reuse adapter, AWS IoT or ioBroker administrator credentials.

## Installation

Run the bridge on any always-on host that can reach the MQTT broker. Running it
on the ioBroker host avoids an additional machine, but it remains an independent
process and does not require the ioBroker JavaScript adapter.

```bash
python3 -m venv /opt/mot-envelope-bridge/venv
/opt/mot-envelope-bridge/venv/bin/pip install 'paho-mqtt>=2,<3'
install -m 0755 envelope_bridge.py /opt/mot-envelope-bridge/envelope_bridge.py
install -d -m 0750 /var/lib/mot-envelope-bridge
```

Create `/etc/mot-envelope-bridge.env` with mode `0600`:

```text
MOT_MQTT_HOST=mqtt.example.internal
MOT_MQTT_PORT=8883
MOT_MQTT_USERNAME=mot-envelope-bridge
MOT_MQTT_PASSWORD=replace-with-dedicated-secret
MOT_MQTT_CA_FILE=/etc/mot-envelope-bridge/broker-ca.pem
MOT_MQTT_CLIENT_ID=mot-envelope-bridge-iobroker
MOT_MQTT_INPUT=mot/+/telemetry/state/v1
MOT_MQTT_VEHICLES=pioneer
MOT_MQTT_STATE_FILE=/var/lib/mot-envelope-bridge/state.json
```

`MOT_MQTT_CA_FILE` may be omitted only when the broker certificate chains to the
host's normal trusted public roots. For mTLS, set both
`MOT_MQTT_CLIENT_CERT` and `MOT_MQTT_CLIENT_KEY`. Hostname and certificate
verification cannot be disabled.

Example systemd unit `/etc/systemd/system/mot-envelope-bridge.service`:

```ini
[Unit]
Description=MOT MQTT envelope bridge
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=mot-envelope
Group=mot-envelope
EnvironmentFile=/etc/mot-envelope-bridge.env
ExecStart=/opt/mot-envelope-bridge/venv/bin/python /opt/mot-envelope-bridge/envelope_bridge.py
Restart=on-failure
RestartSec=5
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=strict
ProtectHome=true
ReadWritePaths=/var/lib/mot-envelope-bridge

[Install]
WantedBy=multi-user.target
```

After starting it, verify the journal reports `connected` and `expanded`, then
check `mqtt.2.mot.<vehicle>.display.soc` in ioBroker. Enable SQL history only on
the expanded scalar states, not on the complete envelope, unless retaining the
raw source message is explicitly desired.

Useful operational checks:

```bash
sudo systemctl status mot-envelope-bridge
sudo journalctl -u mot-envelope-bridge -f
```

Physical pilot acceptance on 2026-10-02 used C6 REV36, verified TLS with
dedicated username/password, `MOT_MQTT_VEHICLES=pioneer`, the systemd service
above and ioBroker MQTT instance `mqtt.2`. Each incoming version-1 envelope
expanded into 31 scalar objects. Service restart, connection-time duplicate
suppression and continuing live updates passed after enabling acknowledged-state
forwarding. Two obsolete retained vehicle states (`be07` and `ml-pilot-027`)
were removed from ioBroker object storage after their attempted MQTT tombstones
had been persisted as `NaN`.

## AWS bridge compatibility

The expander is source-neutral. The repository now contains an
[authorized pull bridge](aws-private-mqtt-bridge.md) that publishes the unchanged
`telemetry/state/v1` envelope from the Vehicle API. AWS credentials, Cognito
tokens and authorization logic remain outside this process. Never connect this
private bridge directly with a device AWS IoT certificate.
