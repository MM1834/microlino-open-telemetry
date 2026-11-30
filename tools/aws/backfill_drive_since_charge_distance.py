#!/usr/bin/env python3
"""Backfill paired distance for legacy drive-since-charge aggregates.

Dry-run is the default. A row is eligible only when retained, de-duplicated
journey events reproduce its journey count, last journey, duration and net
energy. This avoids attaching an odometer delta to unrelated energy evidence.
"""

import argparse
import json
import time
from decimal import Decimal

def _number(value, default=0.0):
    try:
        return float(value)
    except (TypeError, ValueError):
        return default


def matching_distance(aggregate, events):
    reference_at = int(aggregate.get("reference_at") or 0)
    last_journey_id = str(aggregate.get("last_journey_id") or "")
    expected_count = int(aggregate.get("journey_count") or 0)
    if reference_at <= 0 or not last_journey_id or expected_count <= 0:
        return None
    unique = {}
    for event in events:
        journey_id = str(event.get("journeyId") or "")
        received_at = int(event.get("receivedAt") or event.get("createdAt") or 0)
        if (
            event.get("eventType") != "JOURNEY_SUMMARY"
            or not journey_id or received_at < reference_at
        ):
            continue
        unique.setdefault(journey_id, event)
    ordered = sorted(
        unique.values(), key=lambda item: int(item.get("receivedAt") or item.get("createdAt") or 0)
    )
    selected = []
    for event in ordered:
        selected.append(event)
        if str(event.get("journeyId")) == last_journey_id:
            break
    if not selected or str(selected[-1].get("journeyId")) != last_journey_id:
        return None
    if len(selected) != expected_count:
        return None
    event_net = sum(_number(item.get("energyNetKwh")) for item in selected)
    event_duration = sum(int(item.get("durationMinutes") or 0) for item in selected)
    if abs(event_net - _number(aggregate.get("energy_net_kwh"))) > 0.01:
        return None
    if abs(event_duration - int(aggregate.get("duration_minutes") or 0)) > 1:
        return None
    distances = [item.get("distanceKm") for item in selected]
    if any(value is None or _number(value, -1) < 0 for value in distances):
        return None
    return round(sum(_number(value) for value in distances), 6)


def _scan(table, **kwargs):
    items = []
    while True:
        result = table.scan(**kwargs)
        items.extend(result.get("Items", []))
        key = result.get("LastEvaluatedKey")
        if not key:
            return items
        kwargs["ExclusiveStartKey"] = key


def main():
    import boto3

    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--session-table", default="mot-dev-notification-sessions")
    parser.add_argument("--event-table", default="mot-dev-notification-events")
    parser.add_argument("--vehicle-id")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    dynamodb = boto3.resource("dynamodb", region_name=args.region)
    sessions = dynamodb.Table(args.session_table)
    events = dynamodb.Table(args.event_table)
    session_items = _scan(sessions)
    plans = []
    for item in session_items:
        key = str(item.get("vehicleId") or "")
        if not key.startswith("journey#"):
            continue
        vehicle_id = key.removeprefix("journey#")
        if args.vehicle_id and vehicle_id != args.vehicle_id:
            continue
        aggregate = item.get("driveSinceCharge") or {}
        if "distance_km" in aggregate:
            continue
        vehicle_events = _scan(
            events,
            FilterExpression="vehicleId = :vehicle",
            ExpressionAttributeValues={":vehicle": vehicle_id},
        )
        distance = matching_distance(aggregate, vehicle_events)
        plan = {
            "vehicleId": vehicle_id,
            "referenceAt": int(aggregate.get("reference_at") or 0),
            "journeyCount": int(aggregate.get("journey_count") or 0),
            "distanceKm": distance,
            "status": "verified" if distance is not None else "insufficient-evidence",
        }
        if args.apply and distance is not None:
            version = int(item.get("version") or 0)
            sessions.update_item(
                Key={"vehicleId": key},
                UpdateExpression=(
                    "SET driveSinceCharge.distance_km=:distance, updatedAt=:updated, #version=:next"
                ),
                ConditionExpression=(
                    "#version=:current AND driveSinceCharge.reference_at=:reference "
                    "AND (attribute_not_exists(driveSinceCharge.distance_km) "
                    "OR attribute_type(driveSinceCharge.distance_km,:nulltype))"
                ),
                ExpressionAttributeNames={"#version": "version"},
                ExpressionAttributeValues={
                    ":distance": Decimal(str(distance)),
                    ":updated": int(time.time() * 1000),
                    ":next": version + 1,
                    ":current": version,
                    ":reference": Decimal(str(plan["referenceAt"])),
                    ":nulltype": "NULL",
                },
            )
            plan["status"] = "applied"
        plans.append(plan)
    print(json.dumps({"apply": args.apply, "plans": plans}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
