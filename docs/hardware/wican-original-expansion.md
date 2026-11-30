# Original WiCAN expansion assessment

> **Status:** Rejected for the current MOT Lite path; retained as a feasibility record
>
> **Hardware:** Original MeatPi WiCAN, ESP32-C3, 4 MB

The project decided on 2026-09-20 not to pursue either the external CAN-controller
or GPS-header expansion for WiCAN Original. The analysis below is retained for
traceability only and must not be read as planned hardware scope or wiring
approval.

## Known board use

The manufacturer firmware and pin statement agree on the installed functions:

| GPIO | Existing board use | Expansion consequence |
|---:|---|---|
| 0 | Native TWAI TX to onboard CAN transceiver | Not available while onboard CAN remains active |
| 3 | Native TWAI RX from onboard CAN transceiver | Not available while onboard CAN remains active |
| 4 | Vehicle-battery ADC in the manufacturer pin statement | Treat as board-connected analog input, not a free digital output |
| 5 | `BLE_EN_PIN_NUM` in current upstream firmware | Board connection/function must be traced before reuse |
| 6 | Onboard CAN-transceiver standby | Not free; MOT Lite actively drives it |
| 7/8/9 | Board LEDs | Not on the listed header; GPIO8/9 are also strapping pins |

The observed header is labelled `VIN, IO1, IO2, IO4, IO5, 3V3, IO10, -, IO6,
GND, RX, TX, EN, IO9`. There is no published original-WiCAN schematic in the
current manufacturer repository; the available PDF is for WiCAN Pro. Header
voltage, the `-` pin, regulator reserve and every board-side connection therefore
require continuity and voltage measurements before attaching hardware.

MOT Lite REV5 uses the installed LEDs without changing header scope: blue GPIO7
is active-high, while green GPIO8 and yellow GPIO9 are active-low. GPIO8/9 are
configured only after ROM/bootloader strap sampling has completed. Blue provides
the runtime heartbeat; green summarizes enabled Internet-service health; yellow
reports setup/fallback AP, CAN errors and ABRP send failures.

The additional labels have these provisional implications:

| Header label | Likely role | Current rule |
|---|---|---|
| RX / TX | ESP32 UART receive/transmit, possibly GPIO20/GPIO21 | Preferred GPS candidates after continuity and 3.3-V idle-level verification; cross TX→RX |
| EN | ESP32 chip-enable/reset | Reserve exclusively for reset; never drive as a peripheral GPIO |
| IO9 | ESP32-C3 strapping/download-boot GPIO | Keep free during reset; not recommended for GPS or CAN expansion |

`RX` and `TX` are labels, not yet a proven GPIO mapping. Native USB debug does
not prove whether these pads are free of other board connections.

## A second CAN bus

The ESP32-C3 contains one native TWAI controller. It is already used by the
onboard transceiver on GPIO0/GPIO3, so a second transceiver alone cannot create a
second CAN channel.

A second bus is technically conceivable only with an external CAN **controller**
such as an MCP2515-class SPI device plus a suitable 3.3-V CAN transceiver. It
would require SPI clock, MOSI, MISO, chip select and usually an interrupt input.
The labelled GPIO candidates appear numerically sufficient, but they are not yet
electrically qualified:

- GPIO2 is an ESP32-C3 strapping pin and must not be forced to an unsafe level at
  reset;
- GPIO4 is already associated with vehicle-voltage ADC sensing;
- GPIO5 has an upstream board-control definition;
- GPIO6 is the active onboard CAN standby control;
- GPIO9 is a boot/download strapping pin and must not be used as an ordinary SPI
  signal;
- `EN` is reset/enable, not an SPI or interrupt candidate;
- power budget, logic levels and the unknown `-` pin remain unverified.

Conclusion: **no second native TWAI; external SPI CAN is a possible engineering
project, not a plug-in recommendation.** A small dedicated dual-CAN board remains
the lower-risk route for simultaneous Standard-CAN and Display-CAN.

## GPS/GNSS

GPS is more plausible because an NMEA receiver needs only one UART receive GPIO
for one-way data, or RX plus TX for configuration. ESP32-C3 UART signals can be
routed through the GPIO matrix. The newly identified `RX` and `TX` pads are the
preferred candidates if continuity proves that they are the ESP32 UART pads and
their idle level is 3.3 V. Wiring is crossed: GNSS TX to WiCAN RX and, only when
needed, GNSS RX to WiCAN TX. GPIO1 remains a fallback receive candidate if the
labelled UART pads are unavailable.

Do not connect a module yet:

- `VIN` must be measured and assumed unsafe for a low-voltage GNSS module until
  proven otherwise;
- use only a module whose logic is 3.3-V compatible;
- verify the WiCAN 3.3-V regulator's spare current under WiFi/TLS load;
- verify GPIO1, GPIO2 and GPIO10 continuity and idle levels;
- verify the `RX`/`TX` GPIO mapping, idle voltage and boot-log interaction;
- avoid GPIO2 for a module that drives the line during reset unless the strap
  behaviour is explicitly engineered;
- do not use `EN` or GPIO9 for the GNSS connection;
- keep GPIO4, GPIO5 and GPIO6 reserved until their board connections are traced;
- provide suitable antenna placement outside the shielded/vehicle structure.

Conclusion: **one-way UART GNSS on a verified free header GPIO is likely feasible,
but remains unqualified until the original board header is electrically mapped.**

## Required bench qualification

1. Photograph both PCB sides and record the exact hardware revision.
2. With power removed, continuity-map every header pin to ESP32 GPIO, regulator,
   ground and onboard components.
3. Measure `VIN`, `3V3`, `-` and GPIO idle levels with USB power and OBD power
   separately.
4. Measure 3.3-V current headroom during WiFi plus AWS TLS operation.
5. Check reset/boot with the proposed peripheral attached but inactive.
6. Prototype GNSS first; treat external SPI CAN as a separate hardware sprint.
