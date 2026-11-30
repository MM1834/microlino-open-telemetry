#!/usr/bin/env python3
"""Create a narrow DISPLAY-RANGE-001 Foundation change set.

The repository Foundation template contains concurrent work. This tool starts
from the deployed processed template and adds only the vehicle-range profile
publisher, its environment value and the two exact IAM permissions it needs.
"""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


STACK = "mot-aws-3-1"


def aws(region, *args):
    result = subprocess.run(
        ["aws", *args, "--region", region, "--output", "json"],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(result.stdout or "{}")


def replace_once(text, old, new, label):
    count = text.count(old)
    if count != 1:
        raise SystemExit(f"expected one {label} anchor, found {count}")
    return text.replace(old, new, 1)


def previous_parameters(region):
    stack = aws(
        region, "cloudformation", "describe-stacks", "--stack-name", STACK
    )["Stacks"][0]
    return [
        f"ParameterKey={item['ParameterKey']},UsePreviousValue=true"
        for item in stack.get("Parameters", [])
    ]


def build_template(region):
    body = aws(
        region,
        "cloudformation",
        "get-template",
        "--stack-name",
        STACK,
        "--template-stage",
        "Processed",
    )["TemplateBody"]
    if not isinstance(body, str):
        raise SystemExit("expected deployed processed template as YAML text")

    if "def publish_range_profile(vehicle_id, forecast, full_range, reserve, now_s):" in body:
        publish_action = '''                Action:
                  - iot:Publish
                Resource: !Sub "arn:${AWS::Partition}:iot:${AWS::Region}:${AWS::AccountId}:topic/mot/*/range/profile/v1"
'''
        retained_actions = '''                Action:
                  - iot:Publish
                  - iot:RetainPublish
                Resource: !Sub "arn:${AWS::Partition}:iot:${AWS::Region}:${AWS::AccountId}:topic/mot/*/range/profile/v1"
'''
        if "                  - iot:RetainPublish\n" not in body:
            body = replace_once(
                body, publish_action, retained_actions, "retained publish permission"
            )
        return body

    role_anchor = '''              - Effect: Allow
                Action:
                  - dynamodb:GetItem
                Resource: !Sub "arn:${AWS::Partition}:dynamodb:${AWS::Region}:${AWS::AccountId}:table/${NotificationSessionTableName}"
'''
    role_addition = role_anchor + '''              - Effect: Allow
                Action:
                  - dynamodb:GetItem
                Resource: !Sub "arn:${AWS::Partition}:dynamodb:${AWS::Region}:${AWS::AccountId}:table/${ProjectName}-${Environment}-notification-preferences"
              - Effect: Allow
                Action:
                  - iot:Publish
                  - iot:RetainPublish
                Resource: !Sub "arn:${AWS::Partition}:iot:${AWS::Region}:${AWS::AccountId}:topic/mot/*/range/profile/v1"
'''
    body = replace_once(body, role_anchor, role_addition, "VehicleApiRole")

    env_anchor = "          JOURNEY_SESSION_TABLE_NAME: !Ref NotificationSessionTableName\n"
    body = replace_once(
        body,
        env_anchor,
        env_anchor
        + '          PREFERENCE_TABLE_NAME: !Sub "${ProjectName}-${Environment}-notification-preferences"\n',
        "VehicleApiFunction environment",
    )

    access_anchor = '''          access = boto3.resource("dynamodb").Table(
              os.environ["ACCESS_TABLE_NAME"]
          )
'''
    access_addition = access_anchor + '''          preference_table_name = os.environ.get("PREFERENCE_TABLE_NAME", "").strip()
          preferences = (
              boto3.resource("dynamodb").Table(preference_table_name)
              if preference_table_name else None
          )
          iot_data = boto3.client("iot-data")
'''
    body = replace_once(body, access_anchor, access_addition, "range clients")

    access_function = '''          def has_active_access(user_sub, vehicle_id):
              result = access.get_item(
                  Key={"userSub": user_sub, "vehicleId": vehicle_id},
                  ConsistentRead=True,
                  ProjectionExpression="#status,#role",
                  ExpressionAttributeNames={"#status": "status", "#role": "role"}
              )
              item = result.get("Item", {})
              return (
                  item.get("status") == "ACTIVE"
                  and item.get("role") in {"OWNER", "VIEWER"}
              )

'''
    range_functions = access_function + '''          def active_role(user_sub, vehicle_id):
              result = access.get_item(
                  Key={"userSub": user_sub, "vehicleId": vehicle_id},
                  ConsistentRead=True,
                  ProjectionExpression="#status,#role",
                  ExpressionAttributeNames={"#status": "status", "#role": "role"}
              )
              item = result.get("Item", {})
              if item.get("status") != "ACTIVE":
                  return None
              role = item.get("role")
              return role if role in {"OWNER", "VIEWER"} else None

          def range_preferences(user_sub, vehicle_id):
              if preferences is None:
                  return 140, 0
              item = preferences.get_item(
                  Key={"vehicleId": vehicle_id, "userSub": user_sub},
                  ConsistentRead=True,
                  ProjectionExpression="rangeKmAt100,rangeReserveSoc"
              ).get("Item", {})
              full_range = int(item.get("rangeKmAt100") or 140)
              reserve = int(item.get("rangeReserveSoc") or 0)
              return min(500, max(20, full_range)), min(50, max(0, reserve))

          def publish_range_profile(vehicle_id, forecast, full_range, reserve, now_s):
              valid = bool(forecast and forecast.get("tripCount", 0) > 0)
              payload = {
                  "version": 1,
                  "vehicleId": vehicle_id,
                  "revision": now_s,
                  "valid": valid,
                  "calculatedAt": now_s,
                  "expiresAt": now_s + 7 * 24 * 3600,
              }
              if valid:
                  historical = float(forecast["historicalKmPerSoc"])
                  confidence = min(1.0, max(0.0, float(forecast["confidence"])))
                  effective = confidence * historical + (1.0 - confidence) * full_range / 100.0
                  forecast["effectiveKmPerSoc"] = round(effective, 4)
                  payload.update({
                      "effectiveKmPerSoc": round(effective, 4),
                      "targetSocPercent": reserve,
                      "confidencePercent": round(confidence * 100),
                  })
              iot_data.publish(
                  topic=f"mot/{vehicle_id}/range/profile/v1",
                  qos=1,
                  retain=True,
                  payload=json.dumps(payload, separators=(",", ":")).encode("utf-8")
              )
              return valid

'''
    body = replace_once(body, access_function, range_functions, "access function")

    route_anchor = '''              if (
                  method == "GET"
                  and path.startswith("/api/vehicles/")
                  and path.endswith("/range-forecast")
              ):
                  vehicle_id = path_parameters.get("vehicleId")
                  if not vehicle_id or not has_active_access(user_sub, vehicle_id):
                      return response(404, {"error": "vehicle_not_found"})
                  until_ms = int(time.time() * 1000)
                  since_ms = until_ms - 30 * 24 * 3600000
                  range_forecast = calculate_range_forecast(
                      vehicle_id, since_ms, until_ms
                  )
                  return response(200, {
                      "vehicleId": vehicle_id,
                      "windowDays": 30,
                      "rangeForecast": range_forecast
                  })
'''
    route_replacement = '''              if (
                  method == "GET"
                  and path.startswith("/api/vehicles/")
                  and path.endswith("/range-forecast")
              ):
                  vehicle_id = path_parameters.get("vehicleId")
                  role = active_role(user_sub, vehicle_id) if vehicle_id else None
                  if not vehicle_id or not role:
                      return response(404, {"error": "vehicle_not_found"})
                  until_ms = int(time.time() * 1000)
                  since_ms = until_ms - 30 * 24 * 3600000
                  range_forecast = calculate_range_forecast(
                      vehicle_id, since_ms, until_ms
                  )
                  profile_published = False
                  if role == "OWNER":
                      full_range, reserve = range_preferences(user_sub, vehicle_id)
                      try:
                          profile_published = publish_range_profile(
                              vehicle_id, range_forecast, full_range, reserve,
                              until_ms // 1000
                          )
                      except Exception as error:
                          print(json.dumps({
                              "event": "range_profile_publish_failed",
                              "vehicleId": vehicle_id,
                              "error": type(error).__name__,
                          }))
                  return response(200, {
                      "vehicleId": vehicle_id,
                      "windowDays": 30,
                      "rangeForecast": range_forecast,
                      "adapterProfilePublished": profile_published
                  })
'''
    return replace_once(body, route_anchor, route_replacement, "range route")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument(
        "--bucket", default="mot-dev-artifacts-002581114110-eu-north-1"
    )
    parser.add_argument("--suffix", required=True)
    args = parser.parse_args()

    template = build_template(args.region)
    name = f"display-range-001-{args.suffix}"
    with tempfile.TemporaryDirectory(prefix="mot-display-range-001-") as directory:
        path = Path(directory) / "template.yaml"
        path.write_text(template, encoding="utf-8")
        key = f"deployments/display-range-001/{name}.yaml"
        subprocess.run(
            [
                "aws", "s3", "cp", str(path), f"s3://{args.bucket}/{key}",
                "--region", args.region,
            ],
            check=True,
        )
        result = aws(
            args.region,
            "cloudformation",
            "create-change-set",
            "--stack-name",
            STACK,
            "--change-set-name",
            name,
            "--change-set-type",
            "UPDATE",
            "--template-url",
            f"https://{args.bucket}.s3.{args.region}.amazonaws.com/{key}",
            "--capabilities",
            "CAPABILITY_NAMED_IAM",
            "--description",
            "DISPLAY-RANGE-001 vehicle-owned range profile publisher",
            "--parameters",
            *previous_parameters(args.region),
        )
    print(json.dumps({"changeSetId": result["Id"], "name": name}))


if __name__ == "__main__":
    main()
