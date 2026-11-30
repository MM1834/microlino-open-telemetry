# Architecture

> **Status:** Current navigation
>
> **Audience:** Developer and maintainer
>
> **Last verified:** 2026-10-21 against current governance and product paths

## Principles

- passive vehicle integration;
- shared telemetry model and reusable services;
- platform-specific hardware behind narrow interfaces;
- configuration before firmware forks;
- local device operation remains available when cloud services fail;
- device identity and human-user identity are separate trust domains.

## Current architecture

- [System overview](overview.md)
- [Telemetry data flow](telemetry-data-flow.md)
- [Firmware architecture](../firmware/architecture.md)
- [AWS IoT and portal architecture](aws-iot.md)
- [Authorized AWS snapshot bridge to private MQTT](../tools/aws-private-mqtt-bridge.md)
- [Remote device management and product firmware targets](remote-device-management.md)
- [MOT Display product and local BLE boundary](../hardware/mot-display.md)
- [Local 12-V battery and tyre-pressure sensors](../hardware/local-vehicle-sensors.md)
- [Telemetry history pilot](telemetry-history.md)
- [Bounded telemetry debug capture](telemetry-debug.md)
- [Authentication](authentication.md)
- [Service entitlements and automatic activation](service-entitlements.md)
- [CAN profile framework](can-profile-framework.md)

## Architecture decisions

Accepted and superseded decisions are indexed under [ADR](../adr/README.md).
Sprint-specific architecture documents are historical delivery records and should
not be used as current status without comparison to the links above.
