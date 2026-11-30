#!/usr/bin/env python3
"""Capture BLE advertisements and locate candidate TPMS sensor IDs.

The tool is intentionally scan-only: it never connects to or writes to a BLE
device. On macOS, ``device.address`` is a CoreBluetooth UUID rather than the
over-the-air BLE address.
"""

from __future__ import annotations

import argparse
import asyncio
import json
import signal
import sys
from datetime import datetime, timezone
from pathlib import Path
from typing import Iterable


def parse_sensor_id(value: str) -> bytes:
    normalized = value.replace(":", "").replace("-", "").replace(" ", "")
    if len(normalized) != 6:
        raise argparse.ArgumentTypeError(
            f"sensor ID must contain exactly six hexadecimal digits: {value!r}"
        )
    try:
        return bytes.fromhex(normalized)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"invalid hexadecimal sensor ID: {value!r}") from exc


def find_id_matches(payload: bytes, sensor_ids: Iterable[bytes]) -> list[dict[str, object]]:
    matches: list[dict[str, object]] = []
    for sensor_id in sensor_ids:
        candidates = (("forward", sensor_id), ("reversed", sensor_id[::-1]))
        for byte_order, candidate in candidates:
            start = 0
            while True:
                offset = payload.find(candidate, start)
                if offset < 0:
                    break
                matches.append(
                    {
                        "sensor_id": sensor_id.hex().upper(),
                        "byte_order": byte_order,
                        "offset": offset,
                    }
                )
                start = offset + 1
    return matches


def candidate_protocols(manufacturer_ids: Iterable[int], service_uuids: Iterable[str]) -> list[str]:
    normalized_services = {value.lower() for value in service_uuids}
    has_fbb0 = any(
        value == "0000fbb0-0000-1000-8000-00805f9b34fb" or value == "fbb0"
        for value in normalized_services
    )
    if 0x00AC in manufacturer_ids or has_fbb0:
        return ["wicarlink-fbb0-candidate"]
    return []


def decode_wicarlink_00ac(payload: bytes) -> dict[str, object] | None:
    """Decode confirmed Wicarlink fields from Bleak's company-data payload.

    Bleak has already separated the two-byte company identifier (0x00AC). The
    remaining layout is nine sensor bytes followed by the reversed six-byte BLE
    address. Battery encoding and checksum algorithms are intentionally omitted
    until they are qualified against physical reference values.
    """
    if len(payload) != 15:
        return None

    overflow = payload[6]
    if overflow not in (0, 1):
        return None

    pressure_raw = payload[1] + (256 if overflow == 1 else 0)
    state_labels = {0: "stable", 1: "leakage", 2: "inflating"}
    address = payload[9:15][::-1]
    sensor_id = address[:3]
    return {
        "protocol": "wicarlink-fbb0-00ac",
        "sensor_id": sensor_id.hex().upper(),
        "ble_address": ":".join(f"{value:02X}" for value in address),
        "pressure_raw": pressure_raw,
        "pressure_kpa": round(pressure_raw * 3.144, 3),
        "temperature_c": payload[2] - 55,
        "state_raw": payload[3],
        "state": state_labels.get(payload[3], f"unknown_0x{payload[3]:02X}"),
        "sensor_alarm": payload[3] == 1,
        "battery_raw_unqualified": payload[0],
        "checksum_bytes_unqualified": [payload[5], payload[7]],
        "firmware_raw": payload[8],
    }


def decode_wicarlink_0100(payload: bytes) -> dict[str, object] | None:
    """Decode physically qualified fields from the AIYATO/Cozylife sensor.

    Bleak has already separated company identifier 0x0100. Captures from the
    TPMS1_010433 sample show a fixed 80 EA CA prefix, a forward three-byte ID,
    temperature with the same -55 offset as the 0x00AC family and a little-
    endian gauge-pressure value in 0.1 kPa. A physical B.025 vehicle-wheel test
    confirmed that this value must be used directly; subtracting atmospheric
    pressure produced a value exactly 100 kPa too low.
    """
    if (
        len(payload) != 16
        or payload[0] not in range(0x80, 0x84)
        or payload[1:3] != bytes.fromhex("EACA")
    ):
        return None

    record_type = payload[8]
    if record_type == 0x02:
        temperature_c = payload[7] - 55
        temperature_encoding = "offset_minus_55"
    elif record_type == 0x03:
        temperature_c = payload[7]
        temperature_encoding = "direct_celsius"
    elif record_type in (0x00, 0x01):
        temperature_c = None
        temperature_encoding = "unavailable"
    else:
        return None

    pressure_raw = int.from_bytes(payload[10:12], "little")
    pressure_kpa = pressure_raw / 10.0
    return {
        "protocol": "wicarlink-fbb0-0100",
        "factory_position": payload[0] - 0x80 + 1,
        "sensor_id": payload[3:6].hex().upper(),
        "pressure_raw": pressure_raw,
        "pressure_kpa": pressure_kpa,
        "temperature_c": temperature_c,
        "temperature_encoding": temperature_encoding,
        "record_type_raw": record_type,
        "checksum_byte_unqualified": payload[6],
        "battery_raw_unqualified": payload[14],
    }


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Capture BLE advertisements without connecting for TPMS protocol analysis."
    )
    parser.add_argument(
        "--ids",
        nargs="*",
        default=[],
        type=parse_sensor_id,
        metavar="HEX_ID",
        help="optional three-byte printed sensor IDs, for example 5B1D12",
    )
    parser.add_argument(
        "--seconds",
        type=float,
        default=120.0,
        help="capture duration in seconds; 0 runs until Ctrl-C (default: 120)",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("tpms-advertisements.jsonl"),
        help="JSON Lines output path (default: tpms-advertisements.jsonl)",
    )
    parser.add_argument(
        "--all",
        action="store_true",
        help="store every advertisement, not only packets containing a known ID",
    )
    parser.add_argument(
        "--min-rssi",
        type=int,
        default=None,
        metavar="DBM",
        help="ignore weaker advertisements, for example --min-rssi -70",
    )
    return parser.parse_args()


async def capture(args: argparse.Namespace) -> int:
    try:
        from bleak import BleakScanner
    except ImportError:
        print(
            "Missing dependency: install tools/ble/requirements-tpms-capture.txt",
            file=sys.stderr,
        )
        return 2

    stop_event = asyncio.Event()
    loop = asyncio.get_running_loop()
    try:
        loop.add_signal_handler(signal.SIGINT, stop_event.set)
        loop.add_signal_handler(signal.SIGTERM, stop_event.set)
    except NotImplementedError:
        pass

    args.output.parent.mkdir(parents=True, exist_ok=True)
    packet_count = 0
    stored_count = 0
    matched_ids: set[str] = set()

    with args.output.open("a", encoding="utf-8", buffering=1) as output:

        def on_advertisement(device, advertisement) -> None:
            nonlocal packet_count, stored_count
            packet_count += 1
            if args.min_rssi is not None and advertisement.rssi < args.min_rssi:
                return

            sections: list[tuple[str, str, bytes]] = []
            for company_id, value in advertisement.manufacturer_data.items():
                sections.append(("manufacturer", f"0x{company_id:04X}", bytes(value)))
            for service_uuid, value in advertisement.service_data.items():
                sections.append(("service", service_uuid, bytes(value)))

            section_records = []
            packet_matches = []
            decoded_values = []
            protocol_candidates = candidate_protocols(
                advertisement.manufacturer_data.keys(), advertisement.service_uuids
            )
            for section_type, key, payload in sections:
                matches = find_id_matches(payload, args.ids)
                decoded = None
                if section_type == "manufacturer" and key == "0x00AC":
                    decoded = decode_wicarlink_00ac(payload)
                elif section_type == "manufacturer" and key == "0x0100":
                    decoded = decode_wicarlink_0100(payload)
                section_records.append(
                    {
                        "type": section_type,
                        "key": key,
                        "hex": payload.hex().upper(),
                        "matches": matches,
                        "decoded": decoded,
                    }
                )
                if decoded is not None:
                    decoded_values.append(decoded)
                for match in matches:
                    packet_matches.append({"section_type": section_type, "section_key": key, **match})
                    matched_ids.add(str(match["sensor_id"]))

            if not args.all and not packet_matches and not protocol_candidates:
                return

            record = {
                "captured_at": datetime.now(timezone.utc).isoformat(timespec="milliseconds"),
                "device_identifier": device.address,
                "device_name": device.name,
                "local_name": advertisement.local_name,
                "rssi_dbm": advertisement.rssi,
                "tx_power_dbm": advertisement.tx_power,
                "service_uuids": list(advertisement.service_uuids),
                "sections": section_records,
                "matches": packet_matches,
                "protocol_candidates": protocol_candidates,
                "decoded_values": decoded_values,
                "platform_note": "macOS exposes a CoreBluetooth UUID, not the BLE MAC address",
            }
            output.write(json.dumps(record, separators=(",", ":")) + "\n")
            stored_count += 1

            if packet_matches or protocol_candidates:
                summary = ", ".join(
                    f"{match['sensor_id']} {match['byte_order']}@{match['offset']}"
                    for match in packet_matches
                ) or "none"
                print(
                    f"{record['captured_at']} rssi={advertisement.rssi:>4} "
                    f"name={advertisement.local_name or device.name or '-'} "
                    f"candidates={','.join(protocol_candidates) or 'none'} matches={summary}"
                    + (
                        f" sensor={decoded_values[0]['sensor_id']}"
                        f" pressure={decoded_values[0].get('pressure_kpa'):.1f}kPa"
                        + (
                            f" temperature={decoded_values[0]['temperature_c']}C"
                            if decoded_values[0]["temperature_c"] is not None
                            else " temperature=-"
                        )
                        + (
                            f" state={decoded_values[0]['state']}"
                            if "state" in decoded_values[0]
                            else f" record_type=0x{decoded_values[0]['record_type_raw']:02X}"
                        )
                        if decoded_values
                        else ""
                    )
                )

        print(
            "Scanning for "
            + (", ".join(item.hex().upper() for item in args.ids) if args.ids else "all nearby BLE devices")
        )
        print(f"Writing {'all packets' if args.all else 'matching packets'} to {args.output}")
        print("The scanner does not connect to any device. Press Ctrl-C to stop.")

        async with BleakScanner(on_advertisement):
            if args.seconds > 0:
                try:
                    await asyncio.wait_for(stop_event.wait(), timeout=args.seconds)
                except TimeoutError:
                    pass
            else:
                await stop_event.wait()

    print(
        f"Capture complete: observed={packet_count}, stored={stored_count}, "
        f"matched_ids={','.join(sorted(matched_ids)) or 'none'}"
    )
    return 0


def main() -> int:
    args = parse_args()
    if args.seconds < 0:
        print("--seconds must be zero or positive", file=sys.stderr)
        return 2
    return asyncio.run(capture(args))


if __name__ == "__main__":
    raise SystemExit(main())
