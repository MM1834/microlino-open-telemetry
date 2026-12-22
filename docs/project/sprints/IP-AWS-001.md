# IP / AWS fix — REV81

> **Status:** Standard N16 REV81 accepted; recorder remains separate
>
> **Started:** 2026-12-16
>
> **Targets:** Productive N16 REV81 and parallel recorder firmware

## Evidence and cause

Pioneer `MOT-80A2DA` repeatedly failed AWS IoT TLS with `rc=-2` / TLS `-1`.
The failure persisted across Home WiFi at approximately -85 dBm, a forced mesh
roam and a mobile hotspot at -40 dBm. A first restart on the hotspot still
failed. A later restart on Home WiFi connected on its first attempt in 2,824 ms
and replayed all 162 cached records. AWS Thing, active certificate, endpoint,
client-ID policy and topic permissions were verified unchanged and correct.

The shared secure client cached the DNS result across network paths. The C6
layer reset the MQTT/TLS session on an IP change, but did not invalidate the
client's resolved endpoint. Profile or BSSID changes that retained the same IP
were not treated as a new path. The display build also allowed only three
seconds for a handshake, leaving little margin above the observed successful
2.824-second connection.

## REV81 implementation

- identify a network path by profile, station IP and BSSID;
- clear and freshly resolve the AWS endpoint when that path changes;
- invalidate the endpoint after every three consecutive connect failures;
- require a ready endpoint resolution before declaring the AWS transport ready;
- report the resolved `endpointIp` in Runtime Diagnostics and serial logs;
- increase the isolated display-build TLS handshake limit from three to seven
  seconds;
- retain certificate verification, MQTT backoff and the offline cache.

## Parallel recorder-firmware integration order

The recorder work is being developed outside the currently visible build path.
Its owning chat must integrate the same shared implementation, not copy a second
AWS client:

1. reconcile these files from REV81:
   `firmware/common/network/resolved_network_client_secure.h`,
   `firmware/shared-libs/MotAwsIot/src/MotAwsIot.h`,
   `firmware/shared-libs/MotAwsIot/src/MotAwsIot.cpp` and
   `firmware/esp32-c6/src/c6_aws.cpp`;
2. preserve recorder-specific flags and identity while ensuring its build uses
   the shared `MotAwsIot` client;
3. include profile, IP and BSSID in its network-path identity;
4. run `tools/tests/test_c6_ip_aws_fix.py` plus its recorder contracts;
5. build the recorder environment and verify that passive recording remains
   lossless during a failed and recovered AWS handshake;
6. report its exact version, environment, artifact size and SHA-256 here before
   physical installation.

The historical `nanoesp32c6-n16-soc-diagnostic` environment is not this target:
it deliberately excludes AWS and BLE and therefore requires no AWS runtime
change.

## Qualification gates

- build productive `nanoesp32c6-n16` as REV81;
- build the actual parallel recorder environment after reconciliation;
- cold-start once with Home WiFi immediately available;
- start once with no infrastructure WLAN, allow the local AP, then join mobile
  WiFi and return to Home WiFi without rebooting;
- confirm endpoint IP is refreshed on each path transition;
- force at least three failed AWS connects and confirm a new DNS resolution;
- confirm AWS reconnect, current telemetry, display BLE and complete offline
  replay without dropped records;
- retain Runtime Diagnostics snapshots and serial logs for the release record.

No production artifact, OTA catalog, WebFlash pointer or device has been changed
by this implementation step.

## Repository validation

The productive `nanoesp32c6-n16` environment builds successfully as
`C6-001-REV81-IP-AWS-FIX`. The application is 2,095,152 bytes with SHA-256
`ef6c6f16f0e1e009b54c1f4321833ccc03f102fad1f9041137f1a7478ee85577`.
Seventy-four focused IP/AWS, Remote OTA, service-parity and secure-local-MQTT
contracts pass, and `git diff --check` reports no whitespace error. Physical
installation and the separately owned recorder build remain intentionally open.

## Physical REV81 evidence

Pioneer `MOT-80A2DA` ran `C6-001-REV81-IP-AWS-FIX` after a software restart on
Home WiFi. It incurred four initial AWS failures and then recovered without
another restart on attempt five. The successful verified TLS/MQTT connection
took 4,290 ms, which directly validates the larger seven-second window: the old
three-second display-build limit could not have admitted this handshake.
Runtime Diagnostics exposed endpoint IP `16.171.217.237`, AWS published 29
messages and all eight queued cache records were acknowledged; pending, dropped
and rejected counts were zero. CAN1, CAN2, GPS and the paired display remained
healthy. The maintainer accepted this startup/recovery slice. Home/mobile/Home
path switching subsequently worked as expected on stable WiFi. The maintainer
did not observe the original issue again; transparent recovery is possible.
This closes standard N16 acceptance without claiming the failure can never recur.
