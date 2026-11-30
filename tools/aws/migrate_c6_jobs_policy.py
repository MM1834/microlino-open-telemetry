#!/usr/bin/env python3
"""Attach the shared, Thing-bound Jobs policy to registered C6 adapters.

Dry-run is the default. The policy itself is owned by the remote-OTA
CloudFormation stack and uses ``iot:Connection.Thing.ThingName`` so a
certificate can access only the Jobs topics of its attached connection Thing.
"""

import argparse

import boto3


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--policy-name", required=True)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    iot = boto3.client("iot", region_name=args.region)
    iot.get_policy(policyName=args.policy_name)
    things = []
    paginator = iot.get_paginator("list_things")
    for page in paginator.paginate(
            attributeName="boardType", attributeValue="esp32-c6"):
        things.extend(page.get("things", []))
    changed = 0
    for item in sorted(things, key=lambda value: value["thingName"]):
        thing_name = item["thingName"]
        principals = iot.list_thing_principals(thingName=thing_name)["principals"]
        if len(principals) != 1:
            raise RuntimeError(
                f"expected exactly one principal for {thing_name}, got {len(principals)}")
        principal = principals[0]
        names = {
            policy["policyName"]
            for policy in iot.list_principal_policies(principal=principal)["policies"]
        }
        if args.policy_name in names:
            print(f"OK      {thing_name}")
            continue
        print(f"{'APPLY' if args.apply else 'DRY-RUN'} {thing_name}")
        if args.apply:
            iot.attach_policy(policyName=args.policy_name, target=principal)
        changed += 1
    print(f"c6Things={len(things)} changed={changed} applied={args.apply}")


if __name__ == "__main__":
    main()
