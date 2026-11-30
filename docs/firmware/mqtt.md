# MQTT

The historical WROOM/LilyGO legacy-broker client uses plain MQTT over TCP and is
not an acceptable security baseline for a new deployment. MQTT-001 now has a
repository-build-qualified C6 path using MQTT over verified TLS only. It remains
default-off and physically unvalidated; do not treat it as released until the
Sprint's broker, ioBroker and N16 acceptance gates pass. The browser dashboard may
use MQTT over WebSocket, but that is a separate connection path and port.

## Secure C6 local MQTT boundary

The REV35 C6 implementation requires a configured broker hostname, TLS port, CA/trust
anchor, vehicle ID and one complete dedicated authentication mode:

- broker username plus password; or
- client certificate plus matching private key.

It does not provide plaintext, anonymous or certificate-verification bypass
modes. Credentials are stored separately from AWS IoT files under `/mqtt`, are
omitted from diagnostics and backup exports, and can be deleted only through the
authenticated same-origin configuration action. UTC must be plausible before a
TLS connection is attempted.

Local MQTT, MOT Cloud and ABRP are independent services. The local client only
publishes periodic telemetry as one retained JSON envelope at
`<prefix>/<vehicleId>/telemetry/state/v1`, uses a retained `status/online`
birth/Last Will state and does not subscribe to command topics. The envelope
may include the REV49 passive Pioneer strings `vehicle/vcu_software_version`,
`vehicle/ipc_software_version` and `vehicle/bdu_software_version` when observed.
contains `version`, `vehicleId`, `deviceId`, `sequence`, UTC `sampledAt` and the
canonical suffix/value pairs under `values`. It is limited to 4096 bytes.

There is intentionally no local scalar fallback or dual-publish mode. On the
first successful connection after upgrading to REV35, the firmware removes the
old retained scalar telemetry with MQTT tombstones and persists completion. The
identity Birth topics and presence Last Will remain individual protocol
messages. A local consumer must unpack the envelope before the adapter upgrade;
the ioBroker counterpart is tracked as a separate follow-up.

AWS and local MQTT share activity detection but keep separate configurable base
intervals. Defaults are 5 seconds for AWS and 60 seconds for local MQTT. The
effective interval is never faster than the configured base: 30 seconds while
charging, 5 minutes after 10 minutes parked, and 10 minutes after 30 minutes
parked. Motion, charging, plug, door and electronic-lock transitions publish
immediately; entering the provisional absolute 12 kW peak band also wakes the
publisher. Ordinary analog and GPS variation does not. A reconnect publishes
the current envelope immediately.

The authenticated status diagnostics expose cumulative `publishCount`,
`payloadBytes`, `mqttPublishBytes`, connection-success and disconnect counters.
`mqttPublishBytes` includes the MQTT PUBLISH header, topic and payload, but not
TLS records, TCP/IP framing or lower-layer mobile-network overhead. Production
counters are RAM-only and restart at zero after boot; comparisons with broker,
router or provider counters must use the same observation interval.

The temporary `C6-001-REV36-DATA-ANALYSIS2-B025` image is the sole exception.
For the bounded B.025 usage investigation it writes one compact NVS snapshot of
the three local-MQTT volume counters no more than once per 20 minutes and only
when they changed. It restores the latest snapshot after power-on and reports
checkpoint health in authenticated diagnostics. This behavior is compile-time
isolated from production firmware and will be removed with the analysis image.

A private consumer may persist this state independently of MOT Cloud. The
[MQTT-to-MariaDB collector guide](../tools/mqtt-mariadb-collector.md) defines the
recommended subscribe-only identity, typed append-only storage, retained-message
handling and privacy boundary. Database access remains outside the firmware.

Location uses the same canonical keys inside `values` but has a separate
default-off consent state. Only the authenticated local adapter UI can opt in.
Opt-out immediately forces a replacement envelope without location and also
deletes retained scalar location topics left by older firmware. It cannot erase
copies already stored by a consumer.

## Envelope topic

```text
<mqttPrefix>/<vehicleId>/telemetry/state/v1
```

Typical default shape:

```text
mot/<vehicle>/telemetry/state/v1
```

## Keys inside `values`

### Display

| Suffix | Type | Unit |
|---|---:|---|
| `display/soc` | number | % |
| `display/speed_kmh` | number | km/h |
| `display/odometer_km` | number | km |
| `display/estimated_range_km` | number | km |

### Charging

| Suffix | Type |
|---|---:|
| `charging/is_charging` | boolean |
| `charging/plugged` | boolean |
| `charging/power_display` | number |
| `charging/power_signed` | number |

### Standard-CAN battery diagnostics

Values are published only while the selected decoder reports the corresponding
signal as valid. Pioneer V1 supplies `soc_internal` and `soc_display`; V2
supplies `standard_soc` and `soh_percent`.

| Suffix | Type | Unit |
|---|---:|---|
| `bms/pack_voltage` | number | V |
| `bms/pack_current` | number | A |
| `bms/pack_power_w` | number | W |
| `bms/vehicle_power_w` | number | W |
| `bms/cell_min_mv` | integer | mV |
| `bms/cell_max_mv` | integer | mV |
| `bms/cell_delta_mv` | integer | mV |
| `bms/soc_internal` | number | % |
| `bms/soc_display` | number | % |
| `bms/standard_soc` | number | % |
| `bms/soh_percent` | number | % |

### Location

| Suffix | Type | Unit |
|---|---:|---|
| `location/latitude` | number | degrees |
| `location/longitude` | number | degrees |
| `location/speed_kmph` | number | km/h |
| `location/altitude_m` | number | m, raw GNSS altitude |
| `location/satellites` | integer | — |
| `location/hdop` | number | — |
| `location/age_ms` | integer | ms |

Location, including `location/altitude_m`, is live-only. The C6 History journal
is limited to SOC and Speed. REV33 also maintains a separate compact completed-
journey journal under the same local cache setting. Neither journal contains
location, and both replay only through their dedicated acknowledged AWS paths;
enabling local MQTT does not redirect or drain them.

### System

The current dashboard work expects these system suffixes:

| Suffix | Purpose |
|---|---|
| `system/device_id` | Device identity |
| `system/device_name` | Human-readable name |
| `system/mqtt_client_id` | MQTT client identifier |
| `system/board` | Compile-time board identifier |
| `system/firmware_version` | Firmware release |
| `system/can1_profile` | Stable CAN1 decoder-profile key |
| `system/can2_profile` | Stable CAN2 decoder-profile key or `disabled` |
| `system/ip_address` | Current interface IP |
| `system/network_mode` | `WiFi` or `LTE` |
| `system/mqtt_transport` | MQTT transport |
| `system/wifi_rssi` | WiFi signal |
| `system/uptime_sec` | Uptime |

## Retained values

State values are generally retained so a dashboard can reconstruct the latest known state immediately after subscribing.

## Presence

A true device-online state should be based on device telemetry, heartbeat and ideally an MQTT Last Will, not solely on the browser's MQTT connection.

A practical topic is:

```text
<mqttPrefix>/<vehicleId>/status/online
```

The dashboard can additionally use a broker-side `last_seen` timestamp generated whenever a device topic is received.

## Client IDs

Firmware device IDs should remain stable. Browser dashboard IDs should be persisted in browser storage instead of creating a new random ID on every page load.

## PubSubClient states

Use the state text produced by the current firmware as the primary interpretation. Historic documents used different numeric mappings during development, so old sprint notes must not be treated as authoritative for current return-code numbers.
