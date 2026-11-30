# Microlino Open Telemetry (MOT)

> **Microlino Open Telemetry (MOT) is a modular telemetry platform for light electric vehicles. It cleanly separates vehicle data acquisition, the telemetry core, and connected services, enabling new hardware, cloud integrations, and analytics to evolve independently while sharing a common architecture.**

## Documentation

Start with the [documentation hub](docs/README.md). The current product family
comprises **MOT Platform**, **MOT Lite** and the locally bonded **MOT Display**;
see the [hardware overview](docs/hardware/overview.md) and
[MOT Display guide](docs/hardware/mot-display.md).

Current controlled pilot capabilities include locally assigned BLE accessories:
one BM2/BM6-family 12-V battery monitor and four wheel-specific tyre-pressure
sensors. The adapter owns assignment and freshness, MOT Display works locally
without Internet, and the optional portal path adds bounded state, History and
notification settings. See [Local vehicle sensors](docs/hardware/local-vehicle-sensors.md).
