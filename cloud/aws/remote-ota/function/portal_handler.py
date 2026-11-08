import base64
import json
import os
import re
import time
from decimal import Decimal

import boto3


dynamodb = boto3.resource("dynamodb")
access_table = dynamodb.Table(os.environ["ACCESS_TABLE_NAME"])
release_table = dynamodb.Table(os.environ["RELEASE_TABLE_NAME"])
audit_table = dynamodb.Table(os.environ["AUDIT_TABLE_NAME"])
lambda_client = boto3.client("lambda")
REQUEST_ID_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._:-]{7,127}$")


def _allowed_targets():
    targets = {}
    for entry in os.environ.get("ALLOWLISTED_TARGETS", "").split(","):
        vehicle_id, separator, thing_name = entry.partition("=")
        if separator and vehicle_id and thing_name:
            targets[vehicle_id] = thing_name
    return targets


def _plain(value):
    if isinstance(value, Decimal):
        return int(value) if value % 1 == 0 else float(value)
    if isinstance(value, dict):
        return {key: _plain(item) for key, item in value.items()}
    if isinstance(value, list):
        return [_plain(item) for item in value]
    return value


def _response(status, body):
    return {
        "statusCode": status,
        "headers": {"content-type": "application/json"},
        "body": json.dumps(_plain(body), separators=(",", ":")),
    }


def _claims(event):
    return (event.get("requestContext", {}).get("authorizer", {})
            .get("jwt", {}).get("claims", {}))


def _body(event):
    raw = event.get("body") or "{}"
    if event.get("isBase64Encoded"):
        raw = base64.b64decode(raw).decode("utf-8")
    value = json.loads(raw)
    if not isinstance(value, dict):
        raise ValueError("invalid_body")
    return value


def _owner(user_sub, vehicle_id):
    item = access_table.get_item(
        Key={"userSub": user_sub, "vehicleId": vehicle_id},
        ConsistentRead=True).get("Item", {})
    return item.get("status") == "ACTIVE" and item.get("role") == "OWNER"


def _authorize(event, vehicle_id, thing_name):
    user_sub = str(_claims(event).get("sub", ""))
    if not user_sub:
        return "", _response(401, {"error": "unauthorized"})
    if (_allowed_targets().get(vehicle_id) != thing_name or
            not _owner(user_sub, vehicle_id)):
        return "", _response(404, {"error": "remote_ota_target_not_found"})
    return user_sub, None


def _query_parameters(event):
    values = event.get("queryStringParameters") or {}
    return {str(key): str(value) for key, value in values.items()}


def _target(event):
    query = _query_parameters(event)
    vehicle_id = query.get("vehicleId", "")
    thing_name = query.get("thingName", "")
    _, denied = _authorize(event, vehicle_id, thing_name)
    return vehicle_id, thing_name, denied


def _release_summary(item):
    document = item.get("jobDocument", {})
    release = document.get("release", {}) if isinstance(document, dict) else {}
    artifact = document.get("artifact", {}) if isinstance(document, dict) else {}
    return {
        "releaseId": item.get("releaseId", ""),
        "operation": document.get("operation", ""),
        "target": release.get("target", ""),
        "predecessor": release.get("predecessor", ""),
        "version": release.get("version", ""),
        "size": artifact.get("size", 0),
        "sha256": artifact.get("sha256", ""),
        "expiresAt": item.get("expiresAt", 0),
    }


def _releases(event):
    vehicle_id, thing_name, denied = _target(event)
    if denied:
        return denied
    now = int(time.time())
    result = release_table.scan(
        FilterExpression="#status = :ready AND vehicleId = :vehicle AND "
                         "thingName = :thing AND expiresAt > :now",
        ExpressionAttributeNames={"#status": "status"},
        ExpressionAttributeValues={
            ":ready": "READY", ":vehicle": vehicle_id,
            ":thing": thing_name, ":now": now,
        })
    releases = [_release_summary(item) for item in result.get("Items", [])]
    releases.sort(key=lambda item: (int(item.get("expiresAt", 0)),
                                    str(item.get("releaseId", ""))),
                  reverse=True)
    return _response(200, {
        "vehicleId": vehicle_id,
        "thingName": thing_name,
        "jobCreationEnabled":
            os.environ.get("JOB_CREATION_ENABLED", "false") == "true",
        "releases": releases,
    })


def _jobs(event):
    vehicle_id, thing_name, denied = _target(event)
    if denied:
        return denied
    result = audit_table.scan(
        FilterExpression="vehicleId = :vehicle AND thingName = :thing",
        ExpressionAttributeValues={
            ":vehicle": vehicle_id, ":thing": thing_name,
        })
    public_keys = (
        "jobId", "createdAt", "operation", "target", "version", "sha256",
        "status", "statusDetails", "completedAt", "lastSyncedAt")
    jobs = [{key: item[key] for key in public_keys if key in item}
            for item in result.get("Items", [])]
    jobs.sort(key=lambda item: int(item.get("createdAt", 0)), reverse=True)
    return _response(200, {"jobs": jobs[:20]})


def _create(event):
    try:
        body = _body(event)
    except (ValueError, TypeError, json.JSONDecodeError, UnicodeDecodeError):
        return _response(400, {"error": "invalid_body"})
    vehicle_id = str(body.get("vehicleId", ""))
    thing_name = str(body.get("thingName", ""))
    user_sub, denied = _authorize(event, vehicle_id, thing_name)
    if denied:
        return denied
    if body.get("confirmed") is not True:
        return _response(400, {"error": "explicit_confirmation_required"})
    request_id = str(body.get("requestId", ""))
    if not REQUEST_ID_RE.fullmatch(request_id):
        return _response(400, {"error": "invalid_request_id"})
    release_id = str(body.get("releaseId", ""))
    release = release_table.get_item(
        Key={"releaseId": release_id}, ConsistentRead=True).get("Item", {})
    if (not release or release.get("status") != "READY" or
            release.get("thingName") != thing_name or
            release.get("vehicleId") != vehicle_id or
            int(release.get("expiresAt", 0)) <= int(time.time())):
        return _response(404, {"error": "compatible_release_not_found"})
    if os.environ.get("JOB_CREATION_ENABLED", "false") != "true":
        return _response(409, {"error": "remote_ota_job_creation_disabled"})
    request = {
        "requestId": request_id,
        "requestedBySub": user_sub,
        "vehicleId": vehicle_id,
        "thingName": thing_name,
        "jobDocument": _plain(release["jobDocument"]),
    }
    result = lambda_client.invoke(
        FunctionName=os.environ["JOB_FUNCTION_NAME"],
        InvocationType="RequestResponse",
        Payload=json.dumps(request, separators=(",", ":")).encode("utf-8"))
    payload = json.loads(result["Payload"].read() or "{}")
    if result.get("FunctionError"):
        return _response(409, {"error": "remote_ota_job_not_created"})
    return _response(202, payload)


def _status(event):
    job_id = str(event.get("pathParameters", {}).get("jobId", ""))
    item = audit_table.get_item(
        Key={"jobId": job_id}, ConsistentRead=True).get("Item", {})
    if not item:
        return _response(404, {"error": "remote_ota_job_not_found"})
    _, denied = _authorize(event, str(item.get("vehicleId", "")),
                           str(item.get("thingName", "")))
    if denied:
        return denied
    public = {key: item[key] for key in (
        "jobId", "createdAt", "operation", "target", "version", "sha256",
        "status", "statusDetails", "completedAt", "lastSyncedAt") if key in item}
    return _response(200, public)


def handler(event, _context):
    method = event.get("requestContext", {}).get("http", {}).get("method", "")
    path = event.get("rawPath", "")
    if method == "POST":
        return _create(event)
    if method == "GET" and path.endswith("/releases"):
        return _releases(event)
    if method == "GET" and path.endswith("/jobs"):
        return _jobs(event)
    if method == "GET" and event.get("pathParameters", {}).get("jobId"):
        return _status(event)
    return _response(405, {"error": "method_not_allowed"})
