#!/usr/bin/env python3
"""Patch an exported live foundation template, preserving all other resources."""

import sys


def patch(template: str) -> str:
    start = "          ENVELOPE_SIGNAL_TYPES = {\n"
    if template.count(start) != 1:
        raise ValueError("Expected exactly one deployed envelope allowlist")
    before, body = template.split(start, 1)
    entries, end, after = body.partition("          }\n")
    if not end:
        raise ValueError("Envelope allowlist is not closed")
    fields = {
        "display/trip_km": "number",
        "system/supply_voltage_valid": "boolean",
        "system/supply_voltage_stale": "boolean",
        "system/supply_temperature_valid": "boolean",
        "system/supply_temperature_c": "number",
        "system/supply_temperature_source": "string",
        "system/supply_temperature_source_age_s": "number",
        "system/supply_temperature_stale": "boolean",
    }
    for name, kind in fields.items():
        line = f'              "{name}": "{kind}",\n'
        if f'"{name}"' in entries and line not in entries.splitlines(keepends=True):
            raise ValueError(f"Conflicting allowlist type for {name}")
        if line not in entries.splitlines(keepends=True):
            entries += line
    lookup = "                  expected = ENVELOPE_SIGNAL_TYPES.get(suffix)\n"
    if after.count(lookup) != 1:
        raise ValueError("Expected exactly one deployed envelope signal lookup")
    skip = (
        "                  if expected is None:\n"
        '                      print(json.dumps({"eventType": "unknown_envelope_signal", '
        '"vehicleId": vehicle_id, "signal": suffix}))\n'
        "                      continue\n"
    )
    if lookup + skip not in after:
        after = after.replace(lookup, lookup + skip, 1)
    return before + start + entries + end + after


if __name__ == "__main__":
    sys.stdout.write(patch(sys.stdin.read()))
