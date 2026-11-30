#!/usr/bin/env python3
"""Correct the physically confirmed newest-first BM2 pilot import for pioneer."""

import argparse
import copy
import datetime as dt
import json
from pathlib import Path
import subprocess
import tempfile
import time


REGION = "eu-north-1"
TABLE = "mot-dev-vehicle-history"
VEHICLE = "pioneer"
SOURCE = "bm2-history-backfill-v1"
RECEIVED_FROM = 1793958600000
RECEIVED_TO = 1793959846801
EXPECTED_COUNT = 1991


def aws(*arguments):
    result = subprocess.run(
        ["aws", *arguments, "--region", REGION, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def query_items(filter_expression=None, values=None):
    base_values = {
        ":vehicle": {"S": VEHICLE},
        ":prefix": {"S": "supplyVoltage#"},
    }
    if values:
        base_values.update(values)
    items = []
    start_key = None
    while True:
        arguments = [
            "dynamodb", "query", "--table-name", TABLE,
            "--key-condition-expression",
            "vehicleId = :vehicle AND begins_with(sampleKey, :prefix)",
            "--expression-attribute-values", json.dumps(base_values),
        ]
        if filter_expression:
            arguments.extend([
                "--filter-expression", filter_expression,
                "--expression-attribute-names", json.dumps({"#source": "source"}),
            ])
        if start_key:
            arguments.extend(["--exclusive-start-key", json.dumps(start_key)])
        page = aws(*arguments)
        items.extend(page.get("Items", []))
        start_key = page.get("LastEvaluatedKey")
        if not start_key:
            return items


def write_batches(requests):
    for offset in range(0, len(requests), 25):
        pending = {TABLE: requests[offset:offset + 25]}
        while pending.get(TABLE):
            with tempfile.NamedTemporaryFile("w", suffix=".json") as handle:
                json.dump(pending, handle)
                handle.flush()
                response = aws(
                    "dynamodb", "batch-write-item",
                    "--request-items", f"file://{handle.name}",
                )
            pending = response.get("UnprocessedItems", {})
            if pending.get(TABLE):
                time.sleep(0.5)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--apply", action="store_true")
    parser.add_argument("--backup", type=Path, required=True)
    args = parser.parse_args()

    affected = query_items(
        "#source = :source AND receivedAt BETWEEN :receivedFrom AND :receivedTo",
        {
            ":source": {"S": SOURCE},
            ":receivedFrom": {"N": str(RECEIVED_FROM)},
            ":receivedTo": {"N": str(RECEIVED_TO)},
        },
    )
    if len(affected) != EXPECTED_COUNT:
        raise SystemExit(f"refusing correction: expected {EXPECTED_COUNT}, found {len(affected)}")

    seconds = sorted(int(item["sampledAt"]["N"]) // 1000 for item in affected)
    oldest, newest = seconds[0], seconds[-1]
    if oldest != 1793712720 or newest != 1793958960:
        raise SystemExit(f"refusing correction: unexpected range {oldest}..{newest}")

    all_items = query_items()
    affected_keys = {item["sampleKey"]["S"] for item in affected}
    preserved_keys = {
        item["sampleKey"]["S"] for item in all_items
        if item["sampleKey"]["S"] not in affected_keys
    }
    corrected_at = int(time.time() * 1000)
    corrected = []
    collisions = []
    for item in affected:
        original_seconds = int(item["sampledAt"]["N"]) // 1000
        corrected_seconds = oldest + newest - original_seconds
        corrected_key = f"supplyVoltage#{corrected_seconds}"
        if corrected_key in preserved_keys:
            collisions.append(corrected_key)
            continue
        replacement = copy.deepcopy(item)
        replacement["sampleKey"] = {"S": corrected_key}
        replacement["sampledAt"] = {"N": str(corrected_seconds * 1000)}
        if "expiresAt" in replacement:
            ttl_delta = int(replacement["expiresAt"]["N"]) - original_seconds
            replacement["expiresAt"] = {"N": str(corrected_seconds + ttl_delta)}
        replacement["originalReceivedAt"] = replacement.get("receivedAt", {"N": "0"})
        replacement["receivedAt"] = {"N": str(corrected_at)}
        replacement["historyOrderCorrected"] = {"BOOL": True}
        corrected.append(replacement)

    backup = {
        "version": 1,
        "createdAt": dt.datetime.now(dt.timezone.utc).isoformat(),
        "table": TABLE,
        "vehicleId": VEHICLE,
        "reason": "BM2 E3 physically confirmed newest-first; pilot import assumed oldest-first",
        "mirrorRangeSeconds": [oldest, newest],
        "affectedCount": len(affected),
        "correctedCount": len(corrected),
        "preservedCollisionCount": len(collisions),
        "preservedCollisionKeys": sorted(collisions),
        "originalItems": affected,
    }
    args.backup.parent.mkdir(parents=True, exist_ok=True)
    args.backup.write_text(json.dumps(backup, indent=2) + "\n")
    print(json.dumps({key: backup[key] for key in (
        "mirrorRangeSeconds", "affectedCount", "correctedCount",
        "preservedCollisionCount")}, indent=2))
    if not args.apply:
        print("dry-run only")
        return

    deletes = [{"DeleteRequest": {"Key": {
        "vehicleId": item["vehicleId"], "sampleKey": item["sampleKey"],
    }}} for item in affected]
    puts = [{"PutRequest": {"Item": item}} for item in corrected]
    write_batches(deletes)
    write_batches(puts)
    print(f"applied: deleted={len(deletes)} inserted={len(puts)} collisions={len(collisions)}")


if __name__ == "__main__":
    main()
