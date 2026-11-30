# System Architecture Overview

> **Status:** Current conceptual overview
>
> **Audience:** Developer and maintainer
>
> **Last verified:** 2026-10-28 against current governance and product paths

## Scope

MOT is one telemetry core with three deliberately separated product paths:

- **MOT Platform** uses the maintained ESP32-C6 N16 adapter as the primary
  hardware path. Older WROOM and LilyGO variants remain supported where stated.
- **MOT Lite** provides a reduced Standard-CAN path on finished WiCAN hardware.
- **MOT Display** is a passive, locally bonded instrument that receives a
  bounded vehicle snapshot from a compatible MOT adapter over encrypted BLE.

All adapter variants share the telemetry model where their hardware permits it.
The hosted portal is optional for device-local setup, diagnostics and recovery.

## System boundaries

```mermaid
flowchart LR
    Vehicle["Microlino CAN buses"] --> Device["MOT adapter\nPlatform or Lite"]
    GPS["Optional GPS"] --> Device

    subgraph Sensors["Locally assigned vehicle sensors"]
      Battery["12-V battery monitor\ncontrolled pilot"] -->|"assigned + validated BLE"| Device
      TPMS["TPMS · four assigned wheel sensors\ncontrolled B.025 pilot"] -->|"validated fresh BLE"| Device
    end

    subgraph Local["Device-local trust boundary"]
      Device --> WebUI["Local WebUI\nsetup, diagnostics, recovery, OTA"]
      Device --> LocalServices["Optional local MQTT / ABRP"]
      Device -->|"fixed encrypted BLE bond"| Display["MOT Display\npassive local instrument"]
    end

    Device -->|"MQTT/TLS + unique X.509 identity"| IoT["AWS IoT Core"]
    IoT --> Ingest["IoT Rule + ingestion Lambda"]
    Ingest --> State["DynamoDB vehicle state"]
    Ingest --> Live["WebSocket live fan-out"]

    User["Authorized user"] -->|"Cognito Authorization Code + PKCE"| Portal["Hosted portal"]
    Portal -->|"Bearer JWT"| Api["Vehicle REST API"]
    Portal -->|"Authenticated WSS"| Live
    Api --> State
    Access["Enforced user-to-vehicle ownership"] --> Api
    Access --> Live
    Portal -.->|"approved WebFlasher image"| Device
    Portal -.->|"approved Display image"| Display
```

Solid edges are runtime data and authorization paths. Dotted edges are local,
user-triggered USB update paths: the browser downloads an approved image, but
the firmware bytes are written directly to the selected device over WebSerial.
The TPMS edge is active only for the controlled B.025 pilot. Two real BLE formats,
four persistent wheel assignments and fresh-value publication are implemented;
mounted-wheel drive, reference-gauge and wider-product acceptance remain open.

![MOT system architecture with local vehicle sensors](../assets/images/diagrams/architecture-local-sensors.svg)

## Firmware pipeline

```mermaid
flowchart LR
    CAN["CAN input"] --> Decoder["Decoder profile"] --> Telemetry["Shared telemetry model"]
    GPS["Optional GPS"] --> Telemetry
    Battery["Assigned 12-V monitor"] --> SensorValidation["Identity, protocol and plausibility"] --> Telemetry
    TPMS["Assigned TPMS positions"] --> SensorValidation
    Config["Preferences / JSON configuration"] --> Services["Runtime services"]
    Telemetry --> Services
    Services --> LocalUI["Local WebUI and JSON API"]
    Services --> Cloud["AWS IoT"]
    Services --> LocalMQTT["Optional local MQTT"]
    Services --> ABRP["Optional ABRP"]
    Telemetry --> Snapshot["Bounded BLE display snapshot"] --> Display["MOT Display"]
```

The display does not decode the vehicle buses independently on the maintained
product path. The adapter remains the source of truth and marks stale or
incompatible values unavailable.

## Local sensor boundary

The adapter owns one stable board-battery slot and four stable tyre positions.
Assignments are local administrative state, not cloud commands. The validated
12-V pilot accepts only the explicitly assigned monitor identity and exposes a
bounded current/minimum/maximum snapshot plus optional cloud history. The B.025
TPMS pilot accepts two decoded sensor families, persists four explicit wheel
assignments and publishes pressure with validity, stale and age semantics to
Display, AWS and local MQTT. Cloud settings separately gate the daily email and
SMS notification channels; sensor assignment itself stays local.

## Product and hardware differences

| Path | Primary hardware | Vehicle input | Network / link | Product status |
|---|---|---|---|---|
| MOT Platform | ESP32-C6 N16 dual-CAN adapter | Standard CAN + Display CAN | WiFi, optional GPS; AWS and local services | Maintained pilot baseline |
| Legacy Platform | ESP32-WROOM / LilyGO T-A7670G | Hardware-dependent CAN | WiFi; LilyGO LTE path is not the primary beta path | Supported where documented |
| MOT Lite | WiCAN ESP32-C3 | One passive Standard CAN bus | WiFi; reduced AWS/ABRP scope | Separate reduced product line |
| MOT Display 1.28 | Waveshare ESP32-C6 LCD 1.28 | No direct CAN on maintained path | Fixed encrypted BLE link to adapter | Controlled pilot product |
| MOT Display 1.85 | Waveshare ESP32-S3 touch LCD 1.85 | No direct CAN on maintained path | Fixed encrypted BLE link to adapter | Prototype; road/audio acceptance open |
| 12-V monitor | Qualified BM2/BM6-family pilot device | Separate board battery voltage | Explicit local BLE assignment to compatible adapter | Controlled pilot |
| TPMS | Two decoded external BLE families | Four assigned tyre pressures | Local assignment; encrypted Display; AWS/local MQTT | Controlled B.025 pilot; wider field acceptance open |

The direct standalone Display-CAN experiment is retained as a frozen study and
is not the maintained MOT Display product path.

## Availability principle

Loss of AWS, the portal or Internet connectivity must not prevent device-local
configuration, diagnostics or recovery. The bonded MOT Display also continues
to work without the cloud while fresh adapter data is available. Conversely,
the local WebUI and Display must not become hosted account or fleet-management
systems.

## Related documents

- [AWS IoT and portal](aws-iot.md)
- [Firmware overview](../firmware/overview.md)
- [Hardware overview](../hardware/overview.md)
- [MOT Display product and compatibility](../hardware/mot-display.md)
- [Local 12-V battery and tyre-pressure sensors](../hardware/local-vehicle-sensors.md)
- [Hardware comparison](../hardware/comparison.md)
- [Current status](../governance/CURRENT_STATUS.md)
