#!/usr/bin/env python3
"""Export available charge/SOC history and render an evidence-aware chart."""

from __future__ import annotations

import argparse
import csv
import json
import subprocess
from datetime import datetime, timedelta, timezone
from pathlib import Path
from zoneinfo import ZoneInfo

from PIL import Image, ImageDraw, ImageFont


SIGNALS = {
    "soc": "Display-SoC",
    "socInternal": "Interner SoC",
    "charging": "Laden",
    "plugged": "Kabel",
}


def query_signal(table: str, region: str, vehicle: str, signal: str, start_s: int, end_s: int):
    values = json.dumps(
        {
            ":vehicle": {"S": vehicle},
            ":start": {"S": f"{signal}#{start_s}"},
            ":end": {"S": f"{signal}#{end_s}"},
        }
    )
    command = [
        "aws", "dynamodb", "query",
        "--region", region,
        "--table-name", table,
        "--key-condition-expression", "vehicleId = :vehicle AND sampleKey BETWEEN :start AND :end",
        "--expression-attribute-values", values,
        "--output", "json",
    ]
    payload = json.loads(subprocess.run(command, check=True, capture_output=True, text=True).stdout)
    rows = []
    for item in payload.get("Items", []):
        raw = item["value"]
        value = float(raw["N"]) if "N" in raw else bool(raw.get("BOOL", False))
        sampled_ms = int(item.get("sampledAt", item["receivedAt"])["N"])
        rows.append((datetime.fromtimestamp(sampled_ms / 1000, timezone.utc), value))
    return sorted(rows)


def true_intervals(rows, end_utc):
    intervals = []
    active_start = None
    previous_time = None
    for timestamp, value in rows:
        if value and active_start is None:
            active_start = timestamp
        elif not value and active_start is not None:
            intervals.append((active_start, timestamp))
            active_start = None
        previous_time = timestamp
    if active_start is not None:
        intervals.append((active_start, min(end_utc, (previous_time or end_utc) + timedelta(minutes=5))))
    return intervals


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--vehicle", default="pioneer")
    parser.add_argument("--days", type=int, default=3)
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--table", default="mot-dev-vehicle-history")
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()

    end_utc = datetime.now(timezone.utc)
    start_utc = end_utc - timedelta(days=args.days)
    start_s, end_s = int(start_utc.timestamp()), int(end_utc.timestamp())
    series = {
        signal: query_signal(args.table, args.region, args.vehicle, signal, start_s, end_s)
        for signal in SIGNALS
    }

    args.output_dir.mkdir(parents=True, exist_ok=True)
    stamp = end_utc.astimezone(ZoneInfo("Europe/Zurich")).strftime("%Y-%m-%d")
    base = args.output_dir / f"{args.vehicle}-ladungen-soc-spannung-{stamp}"

    with base.with_suffix(".csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(["timestamp_utc", "signal", "label", "value"])
        for signal, rows in series.items():
            for timestamp, value in rows:
                writer.writerow([timestamp.isoformat(), signal, SIGNALS[signal], value])

    local_tz = ZoneInfo("Europe/Zurich")
    width, height = 2520, 1350
    image = Image.new("RGB", (width, height), "#f7f9fc")
    draw = ImageDraw.Draw(image)
    regular_path = "/System/Library/Fonts/Supplemental/Arial.ttf"
    bold_path = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
    regular = lambda size: ImageFont.truetype(regular_path, size)
    bold = lambda size: ImageFont.truetype(bold_path, size)
    title_font, label_font, small_font = bold(48), regular(28), regular(23)

    plot = (170, 220, 2420, 1040)
    left, top, right, bottom = plot
    draw.rounded_rectangle((60, 45, 2460, 1300), radius=35, fill="white", outline="#d9e2ec", width=3)
    draw.text((120, 88), f"{args.vehicle}: Ladephasen und SoC – letzte {args.days} Tage", font=title_font, fill="#14213d")

    start_local, end_local = start_utc.astimezone(local_tz), end_utc.astimezone(local_tz)
    span_seconds = (end_local - start_local).total_seconds()
    x_of = lambda timestamp: left + int((timestamp.astimezone(local_tz) - start_local).total_seconds() / span_seconds * (right - left))
    y_of = lambda value: bottom - int(float(value) / 105 * (bottom - top))

    for start, stop in true_intervals(series["charging"], end_utc):
        draw.rectangle((x_of(start), top, x_of(stop), bottom), fill="#e4f5e8")

    for soc_value in range(0, 101, 20):
        y = y_of(soc_value)
        draw.line((left, y, right, y), fill="#d9e2ec", width=2)
        draw.text((90, y - 16), str(soc_value), font=small_font, fill="#52616b")
    draw.text((55, top - 50), "SoC (%)", font=label_font, fill="#34495e")

    for tick in range(7):
        timestamp = start_local + timedelta(seconds=span_seconds * tick / 6)
        x = x_of(timestamp)
        draw.line((x, bottom, x, bottom + 12), fill="#8a99a8", width=2)
        label = timestamp.strftime("%d.%m.\n%H:%M")
        line_one, line_two = label.split("\n")
        draw.text((x - 43, bottom + 18), line_one, font=small_font, fill="#52616b")
        draw.text((x - 35, bottom + 48), line_two, font=small_font, fill="#52616b")

    styles = {
        "soc": ("#138ad1", "Display-SoC"),
        "socInternal": ("#ef8a17", "Interner SoC (Standard-CAN)"),
    }
    legend_x = 120
    for signal, (colour, label) in styles.items():
        rows = series[signal]
        points = [(timestamp, x_of(timestamp), y_of(value)) for timestamp, value in rows]
        segment = []
        previous_timestamp = None
        for timestamp, x, y in points:
            if previous_timestamp is not None and timestamp - previous_timestamp > timedelta(minutes=20):
                if len(segment) > 1:
                    draw.line(segment, fill=colour, width=6, joint="curve")
                segment = []
            segment.append((x, y))
            previous_timestamp = timestamp
        if len(segment) > 1:
            draw.line(segment, fill=colour, width=6, joint="curve")
        for _, x, y in points:
            draw.ellipse((x - 4, y - 4, x + 4, y + 4), fill=colour)
        draw.line((legend_x, 165, legend_x + 65, 165), fill=colour, width=8)
        draw.text((legend_x + 82, 147), label, font=small_font, fill="#34495e")
        legend_x += 600
    draw.rectangle((legend_x, 152, legend_x + 65, 178), fill="#e4f5e8")
    draw.text((legend_x + 82, 147), "Erkannte Ladephase", font=small_font, fill="#34495e")

    note = (
        "Historisch nicht gespeichert: bms/standard_soc (CAN-SoC) und bms/pack_voltage.\n"
        "Darum ist eine rückwirkende Spannungs-/SoC-Korrelation für diesen Zeitraum nicht möglich."
    )
    draw.rounded_rectangle((120, 1140, 2400, 1245), radius=20, fill="#fff1f3", outline="#e6a8b5", width=2)
    for index, line in enumerate(note.split("\n")):
        draw.text((150, 1160 + index * 34), line, font=small_font, fill="#7a263a")
    counts = ", ".join(f"{SIGNALS[key]}: {len(value)}" for key, value in series.items())
    source = f"Quelle: AWS vehicle-history · {counts}"
    source_width = draw.textlength(source, font=regular(18))
    draw.text((2400 - source_width, 1265), source, font=regular(18), fill="#667085")
    image.save(base.with_suffix(".png"))
    print(json.dumps({"png": str(base.with_suffix('.png')), "csv": str(base.with_suffix('.csv')), "counts": {k: len(v) for k, v in series.items()}}, ensure_ascii=False))


if __name__ == "__main__":
    main()
