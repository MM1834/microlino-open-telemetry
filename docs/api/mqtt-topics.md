# MQTT Topic Contract

> **Status:** Topic suffixes confirmed in current source; payload/runtime unverified
>
> **Audience:** Firmware, backend and integration developer

## Namespace

Both firmware targets publish below:

```text
mot/<vehicleId>/<suffix>
```

Legacy MQTT allows a configured prefix but defaults to `mot`. AWS IoT credentials
provide `vehicleId` and `topicPrefix`, also defaulting to `mot`.

## Vehicle telemetry

### C6 state envelope (REV35 candidate)

REV35 no longer emits periodic C6 AWS or local-MQTT values as one MQTT publish
per suffix. Each enabled transport sends one retained, versioned message instead:

```text
mot/<vehicleId>/telemetry/state/v1
```

The JSON object contains `version`, `vehicleId`, `deviceId`, a monotonically
wrapping `sequence`, UTC `sampledAt` in milliseconds and a `values` object. Keys
inside `values` are the unchanged canonical suffixes listed below. The complete
serialized message is limited to 4096 bytes. AWS accepts this exact topic and
the legacy scalar topics concurrently, validates the full envelope and
normalizes accepted values into the existing State, History, WebSocket and
notification contracts. Portal and authorized REST JSON therefore remain
unchanged.

The C6 firmware has no productive scalar-telemetry fallback or dual-publish
mode. Older adapters continue to use scalar topics until upgraded; AWS selects
the parser from the received topic, not from a manually maintained vehicle or
firmware-version switch. Birth, Last Will, heartbeat and the two offline
backfill protocols remain separate because they have different retention,
acknowledgement and lifecycle semantics.

Local MQTT uses the same envelope schema at the same suffix below its separately
configured prefix and vehicle ID. Its default active interval is 60 seconds,
independent of the AWS default of 5 seconds. On the first successful local
connection after upgrading, firmware sends retained zero-length tombstones for
the old scalar telemetry topics and records completion. These migration writes
do not constitute a supported scalar mode. Existing local consumers must be
upgraded to unpack `values` before REV35 is installed or local MQTT must remain
disabled.

Both transports share an adaptive cadence: configured base rate while moving
and for the first 10 minutes stopped; at least 30 seconds while charging; at
least 5 minutes after 10 minutes parked; and at least 10 minutes after 30
minutes parked. Motion, charging, plug, door and electronic-lock transitions
publish immediately. Crossing into the provisional absolute 12 kW peak band
also publishes immediately. Ordinary voltage, current, power, SOC and GPS noise
does not. A reconnect always sends current state immediately.

| Suffix | Value | ESP32 | LilyGO | Notes |
|---|---|---:|---:|---|
| `display/soc` | number | Yes | Yes | percent-like value from current decoder |
| `display/speed_kmh` | number | Yes | Yes | km/h |
| `display/odometer_km` | number | Yes | Yes | km |
| `display/estimated_range_km` | integer | Yes | Yes | derived from SOC/current fixed full range |
| `charging/is_charging` | boolean-like | Yes | Yes | derived threshold; calibration noted in code |
| `charging/plugged` | boolean-like | Yes | Yes | Published only with valid Standard-CAN status; omitted for Display-only input and never sourced from discarded `0x604` |
| `charging/power_display` | integer | Yes | Yes | raw/display value |
| `charging/power_signed` | integer (0.1 kW) | Yes | Yes | vehicle convention: consumption positive, charge/regen negative; Display-only fallback remains decoder-derived |

### N16 journey counters

The N16 journey accumulator adds these keys to the version-1 state envelope at
journey start, at most every 60 seconds and at its final boundary. They are not
a high-frequency history stream.

| Suffix | Value/unit | Notes |
|---|---|---|
| `journey/energy_counter_id` | string | Stable for one journey |
| `journey/energy_drawn_wh` | integer Wh | Non-decreasing traction consumption |
| `journey/energy_regen_wh` | integer Wh | Non-decreasing recovered energy |
| `journey/regen_peak_w` | integer W | Non-decreasing peak of valid negative vehicle power while moving and not charging; 0–20,000 W backend bound |

Legacy firmware omits these keys. Offline journey backfill carries the same
counter identity, energy totals and optional recuperation peak independently of
the periodic state envelope.

Legacy MQTT encodes booleans as `1`/`0`; AWS IoT encodes them as JSON-style
`true`/`false` strings. Consumers must not assume identical boolean payload text
across transports.

## Vehicle access telemetry

| Suffix | Value | Notes |
|---|---|---|
| `access/central_lock_valid` | boolean | Whether the electronic lock report is currently usable |
| `access/central_locked` | boolean | Published only while valid; `0x601 data[3]`: `0x01` locked, `0x02` unlocked |
| `access/door_open` | boolean | `0x601 data[0] bit 7`; electronically observed door-open state |

These values originate on Display-CAN. They are not proof of physical security:
mechanical key operation may not update `0x601`, and its lock byte can remain
stale while charging. Firmware therefore clears `central_lock_valid` in a
plugged/charging context and requires a later electronic state transition before
trusting the lock byte again.

## Standard-CAN battery telemetry

WROOM, LilyGO and the C6 AWS/local MQTT publishers share these suffixes. Values
are published only after the relevant decoder validity gate passes.

| Suffix | Value/unit | Pioneer status |
|---|---|---|
| `bms/pack_voltage` | V | Confirmed |
| `bms/pack_current` | A | Confirmed; positive into battery, negative out of battery |
| `bms/pack_power_w` | W | battery convention: positive charge/regen, negative discharge |
| `bms/vehicle_power_w` | W | vehicle convention: positive consumption, negative charge/regen |
| `bms/is_regenerating` | boolean | confirmed from current direction while unplugged |
| `bms/is_discharging` | boolean | confirmed from current direction below -2 A |
| `bms/status_byte` | raw integer | `0x10` unplugged, `0x20` plugged confirmed |
| `bms/cell_min_mv` | mV | Provisional `0x4AD` pair |
| `bms/cell_max_mv` | mV | Provisional `0x4AD` pair |
| `bms/cell_delta_mv` | mV | Provisional derived delta |
| `bms/soc_internal` | percent | Pioneer-only internal SOC candidate from `0x48D data[6]` |
| `bms/soc_display` | percent | Pioneer-only display-correlated SOC from `0x48D data[7]` |
| `bms/standard_soc` | percent | V2 `0x1B1` SOC candidate; two decimals |
| `bms/soh_percent` | percent | V2 `0x1B1` SOH candidate; two decimals |

The C6 AWS profiles are repository-build validated. See the
[Pioneer decoder evidence](../firmware/pioneer-standard-can.md).

## Location

Published only while the board reports a valid GPS fix:

| Suffix | C6 AWS/local | WROOM legacy/AWS | LilyGO legacy | LilyGO AWS |
|---|---:|---:|---:|---:|
| `location/latitude` | Yes | Yes | Yes | Yes |
| `location/longitude` | Yes | Yes | Yes | Yes |
| `location/speed_kmph` | Yes | Yes | Yes | Yes |
| `location/altitude_m` | Yes | No | Yes | Yes |
| `location/satellites` | Yes | Yes | Yes | Yes |
| `location/hdop` | No | Yes | No | Yes when numeric |
| `location/age_ms` | No | Yes | No | Yes |

The spelling `speed_kmph` is part of the current contract even though
`speed_kmh` would be more conventional. Renaming requires a versioned migration.

`location/altitude_m` is the receiver's raw GNSS altitude in metres, rounded only
for transport. It is suitable for visualization and later processing but is not
itself a filtered ascent/descent counter. C6 N16, XIAO and both maintained LilyGO
AWS targets build with this topic. WROOM remains excluded because its current
4 MB AWS image already exceeds the OTA application slot before this optional
addition; its partition layout is not enlarged implicitly.

AWS location topics are retained. When no current fix exists, firmware does not
overwrite retained coordinates; backend metadata/receive time must distinguish
current from last-known location.

## System topics published by board telemetry loops

| Suffix | ESP32 AWS | LilyGO AWS | Legacy |
|---|---:|---:|---:|
| `system/device_id` | Yes | Yes | LilyGO yes; ESP32 legacy does not publish it in current loop |
| `system/device_name` | Yes | Yes | LilyGO yes; ESP32 legacy does not publish it in current loop |
| `system/mqtt_client_id` | Birth message | Yes plus birth | AWS birth; not common legacy contract |
| `system/board` | Birth message | Birth message | Compile-time board identifier; AWS only |
| `system/firmware_version` | Yes | Yes | LilyGO yes |
| `system/display_target` | Retained optional state | No | Last target reported by a bonded encrypted MOT Display; unavailable for older pairs |
| `system/display_firmware_version` | Retained optional state | No | Firmware actually running on the last bonded display connection; change-driven with bounded daily refresh |
| `system/can1_profile` | Birth message | Birth message | Stable decoder key; AWS only |
| `system/can2_profile` | Birth message | Birth message | Stable decoder key; `disabled` when unavailable; AWS only |
| `system/ip_address` | Yes | Yes | LilyGO yes |
| `system/network_mode` | Yes | Yes | LilyGO yes |
| `system/mqtt_transport` | `WiFi` | `WiFi` | LilyGO active WiFi/LTE transport |
| `system/wifi_rssi` | Yes | Yes | LilyGO yes |
| `system/uptime_sec` | Yes | Yes | LilyGO yes |
| `system/last_seen_utc` | Yes | Yes | AWS shared transport only |

Passive Pioneer ECU versions use the additive retained suffixes
`vehicle/vcu_software_version`, `vehicle/ipc_software_version` and
`vehicle/bdu_software_version`. Values are semantic-version strings such as
`7.23.1885`, `1.3.0` and `1.1.0`. A missing CAN broadcast omits the suffix; no
diagnostic request is sent to obtain it.

The shared AWS transport publishes the selected CAN decoder profiles together
with the firmware identity during its retained birth sequence. Values use stable
keys such as `standard-can-v1-pioneer-gen1-midrange`, `standard-can-v2`,
`microlino-display-can` and `disabled`. Profile changes made through the local UI
take effect with its configuration restart and therefore replace the retained
AWS state on the following connection. The generic State ingestion path stores
both suffixes without a backend schema migration. Other system identity fields
may be published both during birth and later telemetry cycles.

MOT Lite REV12 additionally publishes two original-WiCAN-local values:

| Suffix | Value | Scope |
|---|---|---|
| `system/supply_voltage` | Volts, two decimals | 12-V board-network sample; interpret together with `system/supply_voltage_source` |
| `system/supply_voltage_valid` | Boolean | `false` after adapter start and after the one-hour retention limit; consumers must ignore an older retained number |
| `system/supply_voltage_stale` | Boolean | `true` after five minutes through the one-hour retention limit |
| `system/supply_voltage_source` | `bm2_ble` or `adapter_adc` | Compatibility value `bm2_ble` means an assigned external BM2/BM6-family monitor on the main adapter; `adapter_adc` means direct MOT Lite ADC measurement |
| `system/supply_voltage_source_age_s` | Seconds | Age of the source sample when the envelope was created |
| `system/supply_temperature_c` | Degrees Celsius, one decimal | Current temperature from a qualified BM6 live frame; not emitted for BM2 or history samples |
| `system/supply_temperature_valid` | Boolean | Whether a retained current BM6 temperature is available |
| `system/supply_temperature_stale` | Boolean | `true` after five minutes through the one-hour retention limit |
| `system/supply_temperature_source` | `bm6_ble` | Explicit source identity; no inferred BM2 temperature |
| `system/supply_temperature_source_age_s` | Seconds | Age of the BM6 live sample when the envelope was created |
| `vehicle/tyre_pressure_<position>` | bar | Last qualified pressure for `front_left`, `front_right`, `rear_left` or `rear_right` |
| `vehicle/tyre_pressure_<position>_valid` | Boolean | `false` after adapter start and after the one-hour retention limit; consumers must ignore an older retained number |
| `vehicle/tyre_pressure_<position>_stale` | Boolean | `true` from ten minutes through the one-hour retention limit |
| `vehicle/tyre_pressure_<position>_age_s` | Seconds | Age of the assigned sensor observation when the envelope was created |
| `vehicle/tyre_pressure_alarm` | Boolean | At least one currently retained wheel value is at or below the low-pressure threshold |

The acknowledged `history/backfill/v1` envelope may additionally contain the
numeric signal `supplyVoltage` and an optional bounded source. Previously unseen
BM2 records use `bm2-history-backfill-v1` at two-minute cadence; BM6 records use
`bm6-history-backfill-v1` at 30-minute cadence. Their absolute UTC is
reconstructed from the read time and monitor cadence because neither protocol
supplies a timestamp per sample. The Vehicle API exposes the corresponding
`supplySource` as `bm2_ble_history` or `bm6_ble_history`. Envelopes without the
optional source remain compatible with the original BM2 contract.
| `system/supply_undervoltage` | boolean | Qualified GEL undervoltage state |
| `system/supply_overvoltage` | boolean | Qualified GEL overvoltage state when supported by the source |

They are not CAN-decoded signals. Adapters without a qualified 12-V source omit
these topics; consumers must preserve that missing-value behavior.

## AWS presence and heartbeat

The shared `MotAwsIot` client adds:

| Suffix | Retained | Behaviour |
|---|---:|---|
| `status/online` | Yes | Last Will `false`; birth `true` |
| `system/boot_reason` | Yes | Reset reason on birth |
| `system/heartbeat` | No | Periodic JSON heartbeat/runtime summary |
| `system/last_seen_utc` | Yes | UTC timestamp when device time is valid |

No current topic named `status/lastSeen` or `status/transport` is published. Older
documentation recommending those names was a future proposal, not implementation.

## Retention

Telemetry helpers currently publish retained values for most telemetry/system
suffixes. Heartbeat is non-retained. Consumers should use received metadata and
presence/last-seen fields rather than equating a retained value with fresh data.

## CACHE-001 offline History backfill

The isolated CACHE-001 test lane uses a separate namespace and is not consumed by
the operational `mot/#` rule:

```text
mot-test/<testVehicleId>/history/backfill/v1
mot-test/<testVehicleId>/history/backfill/ack/v1
```

The non-retained version-1 backfill envelope contains one stable `batchId` and an
oldest-first `samples` array. Each closed sample object contains only `signal`,
`sampledAt` in UTC milliseconds and numeric `value`; accepted signals are `soc`
and `speed`. The backend enforces vehicle/topic agreement, sample ordering, age,
future skew, numeric ranges, payload size and at most 60 samples. Firmware emits
at most eight samples per replay batch and deletes them only after the matching
authenticated acknowledgement. Duplicate batches are harmless. Backfill writes
History only and has no State or WebSocket route.

This cache is not a general MQTT store-and-forward queue. It never contains GPS
coordinates or altitude, and the local MQTT transport neither reads nor clears
it. GPS topics on a local broker are current live telemetry only.

## JNY-OFFLINE-001 completed-journey backfill

REV33 adds a second, internally separate journal controlled by the same local
cache flag:

```text
mot/<vehicleId>/journey/backfill/v1
mot/<vehicleId>/journey/backfill/ack/v1
```

Its non-retained version-1 envelope contains a stable `batchId` and up to five
compact completed journeys. Each journey carries its stable firmware journey ID,
UTC start/end, odometer and SOC endpoints, duration, drawn/recuperated energy,
power coverage, anomaly count and firmware version. It contains no GPS, route,
WiFi or IP data. AWS validates and deduplicates this path separately from History
and acknowledges durable processing before the firmware removes a record.

## Decoder limitation

Pioneer Standard-CAN publishes only the evidence-bounded fields above. V2 uses
the same candidate layout but remains unverified on a V2 vehicle. Display-CAN SOC
continues to be authoritative for Pioneer because `0x18D data[7]` is not its
displayed SOC.

## Related documents

- [AWS architecture](../architecture/aws-iot.md)
- [Firmware architecture](../firmware/architecture.md)
