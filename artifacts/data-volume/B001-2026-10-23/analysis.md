# B.001 data-volume analysis

## Measurement window

- Start: 2026-10-15 13:11:55 CEST
- Last persisted checkpoint: 2026-10-19 20:03:33 CEST
- Duration: 370,298 seconds (102.86 hours / 4.29 days)
- Firmware boots recorded by the analysis build: 59
- Persisted checkpoints: 421

Later regular firmware releases did not update these counters. The result therefore
ends at the last checkpoint on 19 October, even though the adapter continued to
operate afterward.

## Directly measured application traffic

| Path | Bytes | Decimal MB |
|---|---:|---:|
| AWS MQTT PUBLISH | 8,599,556 | 8.60 |
| Local MQTT PUBLISH | 813,807 | 0.81 |
| ABRP request and response bodies | 504,200 | 0.50 |
| **Total** | **9,917,563** | **9.92** |

The pre-drive baseline already contained 531 AWS MQTT bytes. Subtracting it gives
9,917,032 bytes (9.92 MB) for the observation period, or about 2.31 MB/day.

These counters exclude TLS records and handshakes, TCP/IP, DNS, WiFi framing and
other hotspot clients. They are therefore a lower bound, not a provider-billing
total.

## Connection activity

- AWS connection attempts: 6,328 (about one every 58.5 seconds)
- AWS reconnects: 4,745 (about one every 78 seconds)
- Local MQTT attempts/successes: 1,852 / 1,832
- ABRP attempts/successes/failures: 1,646 / 1,638 / 8
- Network disconnect events: 6,030 (about one every 61 seconds)

The reconnect volume is disproportionate to the 9.92 MB of measured payload. With
rough handshake-size assumptions, transport overhead can plausibly raise the real
adapter transfer into roughly the tens to low hundreds of MB, but this firmware
cannot determine an exact total. The result still does not substantiate 0.9 GB as
adapter application traffic.

## Cleanup

The `mot-volume` namespace and its snapshot were logically deleted from B.001 after
the snapshot was exported. A byte-for-byte NVS read-back differed from the original
only in the three allocation-bitmap bytes covering that namespace and its blob.
The installed firmware remained `C6-001-REV50-AWS`; WiFi, AWS credentials, local
MQTT credentials and the remaining adapter configuration were retained.
