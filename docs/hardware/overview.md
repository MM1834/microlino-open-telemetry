# Hardware overview

> **Status:** Bounded WROOM/LilyGO/N16 field evidence; production handoff still requires review
>
> **Audience:** Evaluator, beta provisioner and hardware maintainer

Microlino Open Telemetry supports several ESP32-based hardware variants: a classic ESP32-WROOM setup, the compact WeAct Studio ESP32 CAN485 board, and the LTE-capable LilyGO T-A7670G.

The original MeatPi WiCAN ESP32-C3/4-MB adapter is maintained as the separate
MOT Lite Standard-CAN port. It is not WiCAN Pro. Its onboard transceiver is used
in software listen-only mode; external CAN/GPS header expansion is excluded from
the current Lite design and documented in the
[original WiCAN assessment](wican-original-expansion.md).

The Muse Lab nanoESP32-C6-N16 has completed a bounded dual-CAN WiFi/AWS pilot
qualification. It is not yet a production-approved custom MOT module.

The accepted future managed-product targets are MOT on nanoESP32-C6-N16, MOT Pro
on LilyGO T-SIM7670G-S3 N16R2 and MOT Lite on the original 4 MB WiCAN. WROOM,
XIAO and the older 4 MB LilyGO remain legacy or compatibility targets and receive
no new remote-management platform work. See
[Remote device management and product firmware targets](../architecture/remote-device-management.md).

[MOT Display](mot-display.md) is the local instrument accessory for a compatible
MOT adapter. The maintained 1.28-inch product path receives fresh, bounded values
over bonded encrypted BLE and therefore works without WiFi, MOT Cloud or an
Internet connection. The larger 1.85-inch touch unit is a separate prototype;
the direct Display-CAN experiment is frozen and is not a maintained product path.

The current remote-pilot assembly and validation reference is documented in
[MOT ESP32-C6 Gen.2 pilot assembly](mot-esp32-c6-gen2-wiring.md).

An optional, locally assigned BM2/BM6-family 12-V battery monitor has a controlled
pilot path with real B.025 evidence. The same authenticated Local devices page
now scans two physically decoded BLE TPMS families and assigns one observed
identity to each of four persistent wheel slots. The B.025 pilot publishes only
fresh assigned values to MOT Display, AWS and local MQTT; wider vehicle-drive and
reference-gauge qualification remain open. See
[Local vehicle sensors](local-vehicle-sensors.md) for the product boundary and
[Vehicle board-network power and 12-V battery monitoring](vehicle-board-power.md)
for permanent-power, standby, wake and electrical qualification.

![Installed ESP32 system](../assets/images/hardware/system-esp32-installed.png)

## Supported platforms

| Platform | CAN | WiFi | LTE | GPS | Recommended use |
|---|---:|---:|---:|---:|---|
| ESP32-WROOM + SN65HVD230 | Yes | Yes | No | Optional | Development, garage and WiFi telemetry |
| WeAct Studio ESP32 CAN485 | Yes | Yes | No | Optional | Compact WiFi CAN telemetry |
| LilyGO T-A7670G | Two in active pilot | Yes | Functional pilot path | L76K | Mobile AWS telemetry; dual-CAN extension awaiting hardware acceptance |
| LilyGO T-SIM7670G-S3 N16R2 | Two planned | Yes | Build-qualified candidate | Integrated | 16 MB mobile dual-CAN pilot; physical acceptance open |
| nanoESP32-C6-N16 | Two | Yes | No | Optional | Recommended dual-CAN WiFi pilot; WebUI/OTA parity open |
| Original MeatPi WiCAN (ESP32-C3, 4 MB) | One native | Yes | No | No | MOT Lite Standard-CAN adapter |

## Local display accessory

| Product | Vehicle link | Adapter link | Cloud dependency | Current use |
|---|---|---|---|---|
| MOT Display 1.28 | Through paired MOT adapter | Bonded encrypted BLE | None for live display | Controlled pilot release |
| MOT Display Touch 1.85 | Through paired MOT adapter | Bonded encrypted BLE | None for live display | Stable 0.4.1 published; final local-upgrade field sequence open |
| Standalone Display-CAN study | Passive receive-only Display-CAN | None | None | Frozen engineering prototype |

## Local vehicle accessories

| Accessory | Adapter link | Display / portal path | Current use |
|---|---|---|---|
| 12-V battery monitor | Explicitly assigned and validated BLE identity | Current/minimum/maximum locally; bounded portal trend when enabled | Controlled BM2/BM6-family pilot |
| Tyre-pressure sensors | Four explicit wheel assignments from bounded local scan | Encrypted Display plus AWS/local-MQTT state; daily email pilot | Controlled B.025 pilot; wider drive/accuracy qualification open |

## Which hardware should I choose?

| Goal | Recommended hardware |
|---|---|
| Lowest cost and easiest debugging | ESP32-WROOM + SN65HVD230 |
| Compact CAN hardware | WeAct Studio ESP32 CAN485 |
| Telemetry while driving without hotspot | LilyGO T-A7670G |
| Best current field-test stability | WROOM WiFi or LilyGO WiFi-preferred/LTE-fallback AWS path |
| LTE development | LilyGO T-A7670G |
| Two CAN buses over WiFi | nanoESP32-C6-N16 + two 3.3 V transceivers |
| Two CAN buses with onboard LTE | LilyGO + native CAN1 + Adafruit MCP2515 CAN2 pilot |

## High-level architecture

```mermaid
flowchart LR
    Microlino[Microlino CAN bus] --> CAN[SN65HVD230 / CAN transceiver]
    CAN --> ESP32[ESP32 firmware]
    GPS[L76K GPS] --> ESP32
    Battery[Assigned 12-V monitor] -->|validated BLE| ESP32
    TPMS[Four assigned TPMS sensors] -->|validated fresh BLE| ESP32
    ESP32 -->|WiFi| MQTT[MQTT broker]
    ESP32 -->|LTE on LilyGO| MQTT
    ESP32 --> WebUI[Local WebUI]
    ESP32 -->|encrypted BLE| Display[MOT Display]
    MQTT --> WebApp[Mobile WebApp / ioBroker]
```

## Verified hardware matrix

| Hardware | Status | Notes |
|---|---:|---|
| ESP32-WROOM + SN65HVD230 | Verified | Reference WiFi/CAN baseline |
| WeAct Studio ESP32 CAN485 | Compatible | Same CAN GPIO mapping |
| LilyGO T-A7670G + L76K | Pilot candidate | AWS IoT LTE/TLS and live CAN/GPS portal path validated; soak/power tests open |
| LilyGO T-SIM7670G-S3 N16R2 | Build-qualified candidate | Full feature image fits; modem TLS, GNSS and dual-CAN physical acceptance open |
| nanoESP32-C6-N16 + two CAN transceivers | Qualified pilot candidate | Simultaneous Pioneer dual-CAN, WiFi/AWS and portal path validated; production wiring/soak/WebUI/OTA open |
| Seeed XIAO ESP32-C6 | Compatibility candidate | 4 MB flash and GPS validated; vehicle dual-CAN/AWS run not completed |
| L76K GPS | Verified | Valid GPS fix and location telemetry |
| DA37+DA10 GNSS | Conditional C6 pilot module | B025 validated NMEA, GNSS time and stable outdoor fix; mandatory u.FL-to-backup-battery insulation and strain relief are documented in the Gen.2 assembly guide |
| Microlino Pioneer | Verified | Project vehicle for field tests |

## ESP32-C6 pilot result

[C6-001](../project/sprints/C6-001.md) closed with the N16 as the recommended
dual-CAN WiFi pilot and the XIAO as a compile/flash/GPS compatibility target. The
N16 wiring uses CAN1 GPIO0/1 for Standard CAN and CAN2 GPIO2/3 for Display CAN.
Both inputs are listen-only and require separate external 3.3 V transceivers.
New pilot assemblies should additionally implement the physical
[CAN receive-only hardware design](can-receive-only-design.md): transceiver TXD
is held recessive by default and can only be connected to the ESP through an
explicit, normally open service jumper.

The frozen adapter-free emergency-instrument prototype is documented separately in
[MOT Display standalone Display-CAN wiring](mot-display-standalone-can.md). It
uses one boot-time hardware strap to select either local TWAI Display-CAN or the
existing BLE adapter source for the complete runtime. Product development
continues only on the BLE adapter path.

DA37+DA10 assemblies additionally require the mandatory connector/battery
isolation described in the Gen.2 pilot assembly guide. The exposed u.FL cable
shield can contact the adjacent backup-battery edge and reproducibly overheat the
module. Future wiring diagrams must show this isolation and cable restraint until
a mechanically safe receiver or revised enclosure layout replaces this module.

## Product positioning

The current technical and product-strategic boundary for the adapter family is
documented in [MOT as a low-cost pluggable telemetry adapter](mot-steckadapter-positionspapier.md).
