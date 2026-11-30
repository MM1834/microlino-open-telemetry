# MOT CAN Simulator

Bench-only dual-CAN transmitter for testing a normal MOT adapter without a
vehicle. Version 0.1.3 uses the nanoESP32-C6-N16 and generates an automatic
two-minute Pioneer/V1 plus Display-CAN cycle at 500 kbit/s.

The build deliberately uses the same 16 MB partition table as the maintained
production N16 firmware. The simulator does not mount or format LittleFS.

## Connections

| Simulator bus | GPIO RX/TX | Generated profile | DUT connection |
|---|---|---|---|
| CAN1 | 0 / 1 | Standard-CAN V1 Pioneer | CAN1 Standard-CAN |
| CAN2 | 2 / 3 | Display-CAN | CAN2 Display-CAN |

The simulator transceiver TX inputs must be connected to the ESP TX pins. The
normal adapter under test (DUT) remains receive-only. Both simulator controllers
use TWAI no-ack mode because the DUT deliberately does not acknowledge frames.

Provide a common logic ground. Terminate each independent bus with two 120-ohm
resistors, one at each end; approximately 60 ohms must be measurable between
CAN-H and CAN-L while powered off.

Never connect the simulator to a vehicle or to a harness that is simultaneously
connected to a vehicle.

## Automatic scenario

The repeating cycle covers awake/idle, driving, regeneration, parked,
plugged-idle, charging and charge-complete states. It transmits only frame
layouts already consumed by the maintained MOT decoders:

- V1: `0x18D`, `0x48D`, `0x4AD`, `0x700`
- Display-CAN: `0x601`, `0x602`, `0x603`, `0x604`, `0x606`, `0x0AC`

## Build and flash

```sh
pio run -d firmware/mot-can-simulator
pio run -d firmware/mot-can-simulator -t upload --upload-port /dev/cu.usbmodemXXXX
pio device monitor -b 115200 --port /dev/cu.usbmodemXXXX
```

For the first conversion of a dedicated simulator adapter, flash the complete
factory image at address `0x0`:

```sh
esptool --chip esp32c6 --port /dev/cu.usbmodemXXXX write-flash 0x0 releases/0.1.2/mot-can-simulator-n16-0.1.2-factory.bin
```

This replaces the bootloader, partition table and application on that adapter.
The separate `-app.bin` is retained for development and application-only
updates; it must not be used until the installed partition layout is known.

The firmware prints the active phase, values and per-bus transmit/error counters
every five seconds.

The onboard GPIO8 RGB LED identifies simulator firmware with three short,
bright pulses in magenta, cyan and white followed by a longer dark pause.

## Release artifacts

Version-specific sizes and SHA-256 digests are recorded alongside the binaries
under `releases/`.

### 0.1.3

- adds the GPIO8 RGB simulator signature: magenta, cyan and white pulses
- factory image: 358,832 bytes, SHA-256
  `0c20bfedaa69264b3f4cb0a6166a45b166683c08d090972e6e42ae5080441013`
- application image: 293,296 bytes, SHA-256
  `18184a941ef44e785c52f5ab8d21031832098be014c0054bf6c19bbebb99beb9`
- installed and flash-hash verified on B.036
- post-update B.025 acceptance: CAN1 and CAN2 counters increased concurrently
  with zero errors, V1 and Display-CAN values decoded, and AWS publication
  remained connected and active

### 0.1.2

- factory image: 340,256 bytes, SHA-256
  `22245f3125b981de2a350f4b0000890ac8369e9aa8b2e2c86bd2c1e63364e58a`
- application image: 274,720 bytes, SHA-256
  `dcd1673b98d06d9e118743b6a064d148f0a9dbffbc82171e2f0b7483db429b8a`
- physically installed on B.036 (ESP32-C6 revision 0.2, 16 MB flash) and
  flash-write hash verified
- complete automatic cycle observed over the WCH UART with both controller
  transmit counters increasing and zero transmit errors while the CAN harness
  was open
- Standard-CAN subsequently connected to production-image adapter B.025: B.025
  received 4,700 CAN1 frames with zero receive errors and decoded the expected
  V1 pack voltage/current, Pioneer SOC, cell pair, VCU version, plug, charging,
  traction and regeneration transitions; B.036 remained at zero transmit errors
  and B.025 retained its AWS connection and active publication
- Display-CAN electrical reception remains a separate connected test
