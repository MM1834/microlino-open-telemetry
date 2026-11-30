# MOT Display Demo Hub

Independent exhibition transmitter for existing MOT Displays. It intentionally
does not build or link the MOT adapter firmware. The only shared product
contract is the versioned display BLE packet header under `firmware/common`.

The first target is a generic 4 MB ESP32 DevKit with an ESP32-D0WD-V3 and CH340
USB bridge. It provides:

- an endless automatic driving/charging exhibition cycle;
- simulated vehicle, journey, GNSS, tyre-pressure and 12-V/BM6 data;
- the existing bonded and encrypted MOT Display GATT service;
- a local WiFi access point and small authenticated control page;
- no CAN, AWS, ABRP, MQTT, portal, vehicle credentials or OTA service.

## Local access

- SSID: `MOT-Display-Demo`
- WiFi password: `mot-display`
- URL: `http://192.168.4.1/`
- Web user: `admin`
- Web password: `mot-demo`

The demo starts automatically after power-up. Version 0.3 deliberately supports
one connected display. Physical trials showed that the classic ESP32 Bluedroid
server can accept a second controller-level connection but does not maintain the
encrypted per-peer notification/subscription state required by unmodified MOT
Displays. Multi-display experiments therefore continue only on the separate S3
NimBLE target.

## ESP32-S3-CAM exhibition targets

The `esp32-s3-cam-two-display` environment builds the same isolated demo
product for an ESP32-S3 using the framework's NimBLE server and a two-peer
limit. It deliberately excludes the camera component. The connected module was
identified as an ESP32-S3 N16R8: 16 MB quad-I/O flash, 8 MB octal PSRAM and
native USB Serial/JTAG. The build uses the matching PlatformIO board profile
and enables USB CDC for the runtime console.

The follow-up `esp32-s3-cam-three-display` environment raises only the BLE peer
limit to three. Physical cold-start acceptance passed with the 1.28-inch
DualEye, 1.28-inch non-touch and 1.85C displays reconnecting and running
concurrently. A second identical module drives the S3 Long, completing the four
variant exhibition setup. The proven two-display environment remains available
unchanged, while the classic ESP32 is retained only as a single-display
fallback.

The otherwise identical `esp32-s3-cam-three-display-ap2` environment gives the
second exhibition hub the distinct SSID `MOT-Display-Demo-ap2`. Both hubs keep
the same WiFi password and local control URL.

## Build and upload

```sh
pio run -d firmware/mot-display-demo-hub
pio run -d firmware/mot-display-demo-hub -t upload --upload-port /dev/cu.usbserial-120
pio run -d firmware/mot-display-demo-hub -e esp32-s3-cam-two-display
pio run -d firmware/mot-display-demo-hub -e esp32-s3-cam-two-display -t upload --upload-port /dev/cu.usbmodem1201
pio run -d firmware/mot-display-demo-hub -e esp32-s3-cam-three-display
pio run -d firmware/mot-display-demo-hub -e esp32-s3-cam-three-display -t upload --upload-port /dev/cu.usbmodem1201
pio run -d firmware/mot-display-demo-hub -e esp32-s3-cam-three-display-ap2
pio run -d firmware/mot-display-demo-hub -e esp32-s3-cam-three-display-ap2 -t upload --upload-port /dev/cu.usbmodem1201
```

