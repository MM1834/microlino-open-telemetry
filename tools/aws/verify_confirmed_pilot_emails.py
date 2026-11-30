#!/usr/bin/env python3
"""Mark existing confirmed pilot email attributes verified, with dry-run default."""

import argparse
import json
import subprocess


def aws(region, *args):
    result = subprocess.run(
        ["aws", *args, "--region", region, "--output", "json"],
        check=True, capture_output=True, text=True,
    )
    return json.loads(result.stdout or "{}")


def attribute(user, name):
    return next((item.get("Value") for item in user.get("Attributes", [])
                 if item.get("Name") == name), None)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--user-pool-id", required=True)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()

    response = aws(args.region, "cognito-idp", "list-users",
                   "--user-pool-id", args.user_pool_id)
    if response.get("PaginationToken"):
        raise SystemExit("User list is paginated; no changes made")
    candidates = []
    for user in response.get("Users", []):
        email = attribute(user, "email")
        if (user.get("Enabled") is True and user.get("UserStatus") == "CONFIRMED"
                and email and attribute(user, "email_verified") != "true"):
            candidates.append(user["Username"])
    if args.apply:
        for username in candidates:
            aws(args.region, "cognito-idp", "admin-update-user-attributes",
                "--user-pool-id", args.user_pool_id, "--username", username,
                "--user-attributes", "Name=email_verified,Value=true")
    print(json.dumps({
        "mode": "apply" if args.apply else "plan",
        "totalUsers": len(response.get("Users", [])),
        "eligibleConfirmedUsers": len(candidates),
        "updated": len(candidates) if args.apply else 0,
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
