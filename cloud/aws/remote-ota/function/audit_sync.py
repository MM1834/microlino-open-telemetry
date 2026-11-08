import os
import time

import boto3
from boto3.dynamodb.conditions import Attr
from botocore.exceptions import ClientError


iot = boto3.client("iot")
audit = boto3.resource("dynamodb").Table(os.environ["AUDIT_TABLE_NAME"])
TERMINAL = {"SUCCEEDED", "FAILED", "REJECTED", "CANCELED", "REMOVED", "TIMED_OUT"}


def _sync(item, now):
    job_id = item["jobId"]
    thing_name = item["thingName"]
    try:
        execution = iot.describe_job_execution(
            jobId=job_id, thingName=thing_name)["execution"]
    except ClientError as error:
        code = error.response.get("Error", {}).get("Code", "unknown")
        audit.update_item(
            Key={"jobId": job_id},
            UpdateExpression="SET lastSyncedAt=:now, syncError=:error",
            ExpressionAttributeValues={":now": now, ":error": code})
        return
    status = execution["status"]
    values = {
        ":status": status,
        ":details": execution.get("statusDetails", {}).get("detailsMap", {}),
        ":now": now,
    }
    expression = "SET #status=:status, statusDetails=:details, lastSyncedAt=:now REMOVE syncError"
    if status in TERMINAL:
        expression = "SET #status=:status, statusDetails=:details, lastSyncedAt=:now, completedAt=:now REMOVE syncError"
    audit.update_item(
        Key={"jobId": job_id}, UpdateExpression=expression,
        ExpressionAttributeNames={"#status": "status"},
        ExpressionAttributeValues=values)


def handler(_event, _context):
    now = int(time.time())
    items = []
    start_key = None
    while len(items) < 25:
        request = {
            "FilterExpression":
                Attr("status").is_in(["CREATED", "QUEUED", "IN_PROGRESS"]),
        }
        if start_key:
            request["ExclusiveStartKey"] = start_key
        response = audit.scan(**request)
        items.extend(response.get("Items", []))
        start_key = response.get("LastEvaluatedKey")
        if not start_key:
            break
    items = items[:25]
    for item in items:
        _sync(item, now)
    return {"scanned": len(items), "syncedAt": now}
