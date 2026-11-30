#!/usr/bin/env python3
"""Summarize retained SOC/charge/motion history for battery diagnostics."""

from __future__ import annotations

import argparse
import json
import subprocess
from datetime import datetime, timedelta, timezone
from zoneinfo import ZoneInfo


SIGNALS = ("soc", "socInternal", "charging", "plugged", "speed", "power", "odometer")


def query(table: str, region: str, vehicle: str, signal: str, start_s: int, end_s: int):
    values = json.dumps({
        ":v": {"S": vehicle},
        ":a": {"S": f"{signal}#{start_s}"},
        ":b": {"S": f"{signal}#{end_s}"},
    })
    command = [
        "aws", "dynamodb", "query", "--region", region, "--table-name", table,
        "--key-condition-expression", "vehicleId = :v AND sampleKey BETWEEN :a AND :b",
        "--expression-attribute-values", values, "--output", "json",
    ]
    payload = json.loads(subprocess.run(command, check=True, capture_output=True, text=True).stdout)
    result = []
    for item in payload.get("Items", []):
        raw = item["value"]
        value = float(raw["N"]) if "N" in raw else bool(raw.get("BOOL", False))
        timestamp_ms = int(item.get("sampledAt", item["receivedAt"])["N"])
        result.append((timestamp_ms, value))
    return sorted(result)


def iso(timestamp_ms: int, tz: ZoneInfo) -> str:
    return datetime.fromtimestamp(timestamp_ms / 1000, timezone.utc).astimezone(tz).isoformat(timespec="seconds")


def intervals(rows, wanted=True):
    output, start = [], None
    previous = None
    for timestamp, value in rows:
        active = bool(value) is wanted
        if active and start is None:
            start = timestamp
        if not active and start is not None:
            output.append((start, timestamp))
            start = None
        previous = timestamp
    if start is not None:
        output.append((start, previous))
    return output


def nearest(rows, timestamp, tolerance_ms=360_000):
    candidates = [(abs(t - timestamp), value, t) for t, value in rows if abs(t - timestamp) <= tolerance_ms]
    return min(candidates) if candidates else None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--vehicle", required=True)
    parser.add_argument("--days", type=int, default=7)
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--table", default="mot-dev-vehicle-history")
    args = parser.parse_args()
    end = datetime.now(timezone.utc)
    start = end - timedelta(days=args.days)
    data = {s: query(args.table, args.region, args.vehicle, s, int(start.timestamp()), int(end.timestamp())) for s in SIGNALS}
    tz = ZoneInfo("Europe/Zurich")

    jumps = []
    for signal in ("soc", "socInternal"):
        rows = data[signal]
        for (t1, v1), (t2, v2) in zip(rows, rows[1:]):
            delta_minutes = (t2 - t1) / 60_000
            if delta_minutes <= 20 and abs(v2 - v1) >= 4:
                jumps.append({
                    "signal": signal, "from": iso(t1, tz), "to": iso(t2, tz),
                    "minutes": round(delta_minutes, 1), "before": v1, "after": v2, "delta": v2 - v1,
                })

    gaps = []
    for (t1, _), (t2, _) in zip(data["soc"], data["soc"][1:]):
        minutes = (t2 - t1) / 60_000
        if minutes > 20:
            gaps.append({"from": iso(t1, tz), "to": iso(t2, tz), "minutes": round(minutes, 1)})

    charge_rows = []
    for begin, finish in intervals(data["charging"]):
        begin_soc = nearest(data["soc"], begin)
        finish_soc = nearest(data["soc"], finish)
        begin_internal = nearest(data["socInternal"], begin)
        finish_internal = nearest(data["socInternal"], finish)
        charge_rows.append({
            "start": iso(begin, tz), "end": iso(finish, tz), "minutes": round((finish - begin) / 60_000, 1),
            "display_soc": [begin_soc[1], finish_soc[1]] if begin_soc and finish_soc else None,
            "internal_soc": [begin_internal[1], finish_internal[1]] if begin_internal and finish_internal else None,
        })

    offsets = []
    for timestamp, display in data["soc"]:
        match = nearest(data["socInternal"], timestamp, 180_000)
        if match:
            offsets.append(display - match[1])

    unexplained_increases = []
    for (t1, v1), (t2, v2) in zip(data["soc"], data["soc"][1:]):
        if (t2 - t1) > 20 * 60_000 or v2 - v1 < 2:
            continue
        charge = nearest(data["charging"], t2, 360_000)
        if not charge or not bool(charge[1]):
            unexplained_increases.append({
                "from": iso(t1, tz), "to": iso(t2, tz), "before": v1, "after": v2, "delta": v2 - v1,
            })

    result = {
        "vehicle": args.vehicle,
        "window": [start.astimezone(tz).isoformat(timespec="seconds"), end.astimezone(tz).isoformat(timespec="seconds")],
        "counts": {key: len(rows) for key, rows in data.items()},
        "bounds": {
            key: ([iso(rows[0][0], tz), iso(rows[-1][0], tz)] if rows else None)
            for key, rows in data.items()
        },
        "soc_range": [min((v for _, v in data["soc"]), default=None), max((v for _, v in data["soc"]), default=None)],
        "internal_soc_range": [min((v for _, v in data["socInternal"]), default=None), max((v for _, v in data["socInternal"]), default=None)],
        "display_minus_internal": {
            "min": min(offsets) if offsets else None,
            "max": max(offsets) if offsets else None,
            "mean": round(sum(offsets) / len(offsets), 2) if offsets else None,
        },
        "jumps_4pct_within_20min": jumps,
        "display_increases_2pct_without_charging": unexplained_increases,
        "soc_gaps_over_20min": gaps,
        "charge_intervals": charge_rows,
    }
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
