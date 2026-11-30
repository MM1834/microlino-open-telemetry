#!/usr/bin/env python3
"""Guarded one-record repair for the diagnosed ml-pilot-026 offline charge."""

import argparse
import json
import subprocess
import time
from decimal import Decimal


VEHICLE = "ml-pilot-026"
OLD_REFERENCE_AT = 1791014483076
NEW_REFERENCE_AT = 1791133400460
NEW_REFERENCE_SOC = Decimal("98")
NEW_REFERENCE_ODOMETER = Decimal("8829")
START_SOC = Decimal("29")
LAST_JOURNEY_ID = "24b26b12-1"


def aws_json(region, *arguments):
    result = subprocess.run(
        ["aws", *arguments, "--region", region, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def unwrap(value):
    if "S" in value:
        return value["S"]
    if "N" in value:
        number = Decimal(value["N"])
        return int(number) if number == number.to_integral_value() else number
    if "BOOL" in value:
        return value["BOOL"]
    if value.get("NULL") is True:
        return None
    if "M" in value:
        return {key: unwrap(child) for key, child in value["M"].items()}
    if "L" in value:
        return [unwrap(child) for child in value["L"]]
    raise ValueError(f"unsupported DynamoDB value: {value}")


def get_item(region, table, vehicle_id):
    result = aws_json(
        region, "dynamodb", "get-item", "--table-name", table,
        "--key", json.dumps({"vehicleId": {"S": vehicle_id}}),
        "--consistent-read",
    )
    return {key: unwrap(value) for key, value in result.get("Item", {}).items()}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--table", default="mot-dev-notification-sessions")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    base = get_item(args.region, args.table, VEHICLE)
    journey_key = f"journey#{VEHICLE}"
    journey = get_item(args.region, args.table, journey_key)
    display = base.get("chargingDisplay") or {}
    aggregate = journey.get("driveSinceCharge") or {}
    checks = {
        "baseVersion": int(base.get("version", 0)),
        "journeyVersion": int(journey.get("version", 0)),
        "oldReference": int(display.get("last_charge_at") or 0),
        "aggregateReference": int(aggregate.get("reference_at") or 0),
        "lastJourneyId": str(aggregate.get("last_journey_id") or ""),
        "currentOdometer": display.get("last_odometer"),
        "currentSoc": display.get("last_soc"),
    }
    safe = (
        checks["baseVersion"] > 0
        and checks["journeyVersion"] > 0
        and checks["oldReference"] == OLD_REFERENCE_AT
        and checks["aggregateReference"] == OLD_REFERENCE_AT
        and checks["lastJourneyId"] == LAST_JOURNEY_ID
        and Decimal(str(checks["currentOdometer"])) == Decimal("8845")
        and Decimal(str(checks["currentSoc"])) == Decimal("85")
    )
    plan = {
        "vehicleId": VEHICLE,
        "safeToApply": safe,
        "mode": "apply" if args.apply else "dry-run",
        "observed": checks,
        "newReference": {
            "at": NEW_REFERENCE_AT, "soc": str(NEW_REFERENCE_SOC),
            "odometer": str(NEW_REFERENCE_ODOMETER), "source": "inferred_offline",
        },
        "newAggregate": {
            "distanceKm": "16", "energyNetKwh": "1.553",
            "journeyId": LAST_JOURNEY_ID,
        },
    }
    print(json.dumps(plan, indent=2, default=str))
    if not args.apply:
        return
    if not safe:
        raise SystemExit("guard rejected current state; no write performed")

    estimate = Decimal("10.5") * (NEW_REFERENCE_SOC - START_SOC) / Decimal("100")
    transaction = [
        {"Update": {
            "TableName": args.table,
            "Key": {"vehicleId": {"S": VEHICLE}},
            "UpdateExpression": (
                "SET #version=:next, chargingDisplay.last_charge_at=:newAt, "
                "chargingDisplay.last_finalized_at=:newAt, "
                "chargingDisplay.last_reference_soc=:soc, "
                "chargingDisplay.last_reference_odometer=:odo, "
                "chargingDisplay.last_start_soc=:startSoc, "
                "chargingDisplay.last_peak_soc=:soc, chargingDisplay.last_end_soc=:soc, "
                "chargingDisplay.last_energy_kwh=:null, "
                "chargingDisplay.last_net_kwh=:null, "
                "chargingDisplay.last_discharged_kwh=:null, "
                "chargingDisplay.last_soc_estimate_kwh=:estimate, "
                "chargingDisplay.last_coverage_percent=:zero, "
                "chargingDisplay.last_charge_source=:source, "
                "chargingDisplay.last_charge_incomplete=:true, "
                "chargingDisplay.offline_activity_status=:status, "
                "chargingDisplay.offline_activity_at=:newAt, updatedAt=:updated"
            ),
            "ConditionExpression": (
                "#version=:current AND chargingDisplay.last_charge_at=:oldAt "
                "AND chargingDisplay.last_odometer=:currentOdo "
                "AND chargingDisplay.last_soc=:currentSoc"
            ),
            "ExpressionAttributeNames": {"#version": "version"},
            "ExpressionAttributeValues": {
                ":next": {"N": str(checks["baseVersion"] + 1)},
                ":current": {"N": str(checks["baseVersion"])},
                ":oldAt": {"N": str(OLD_REFERENCE_AT)},
                ":newAt": {"N": str(NEW_REFERENCE_AT)},
                ":soc": {"N": str(NEW_REFERENCE_SOC)},
                ":odo": {"N": str(NEW_REFERENCE_ODOMETER)},
                ":startSoc": {"N": str(START_SOC)},
                ":estimate": {"N": str(estimate)},
                ":zero": {"N": "0"}, ":null": {"NULL": True},
                ":source": {"S": "inferred_offline"},
                ":status": {"S": "offline_charge"}, ":true": {"BOOL": True},
                ":currentOdo": {"N": "8845"}, ":currentSoc": {"N": "85"},
                ":updated": {"N": str(int(time.time() * 1000))},
            },
        }},
        {"Update": {
            "TableName": args.table,
            "Key": {"vehicleId": {"S": journey_key}},
            "UpdateExpression": "SET #version=:next, driveSinceCharge=:aggregate",
            "ConditionExpression": (
                "#version=:current AND driveSinceCharge.reference_at=:oldAt "
                "AND driveSinceCharge.last_journey_id=:journeyId"
            ),
            "ExpressionAttributeNames": {"#version": "version"},
            "ExpressionAttributeValues": {
                ":next": {"N": str(checks["journeyVersion"] + 1)},
                ":current": {"N": str(checks["journeyVersion"])},
                ":oldAt": {"N": str(OLD_REFERENCE_AT)},
                ":journeyId": {"S": LAST_JOURNEY_ID},
                ":aggregate": {"M": {
                    "reference_at": {"N": str(NEW_REFERENCE_AT)},
                    "last_journey_id": {"S": LAST_JOURNEY_ID},
                    "journey_count": {"N": "1"},
                    "duration_minutes": {"N": "18"},
                    "distance_km": {"N": "16"},
                    "energy_drawn_kwh": {"N": "1.668"},
                    "energy_regen_kwh": {"N": "0.115"},
                    "energy_net_kwh": {"N": "1.553"},
                    "last_journey_at": {"N": "1791134470944"},
                }},
            },
        }},
    ]
    aws_json(
        args.region, "dynamodb", "transact-write-items", "--transact-items",
        json.dumps(transaction),
    )
    print(json.dumps({"applied": True, "vehicleId": VEHICLE}))


if __name__ == "__main__":
    main()
