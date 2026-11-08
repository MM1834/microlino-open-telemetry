import json
import base64
import os
import hashlib
import re
import time
import uuid
from urllib.parse import unquote

import boto3

from release_contract import canonical_release_bytes, validate_job_document


iot = boto3.client("iot")
s3 = boto3.client("s3")
kms = boto3.client("kms")
audit = boto3.resource("dynamodb").Table(os.environ["AUDIT_TABLE_NAME"])
REQUEST_ID_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._:-]{7,127}$")
DEVICE_RECEIVE_SUFFIXES = (
    "history/backfill/ack/v1",
    "journey/backfill/ack/v1",
    "charge/backfill/ack/v1",
    "range/profile/v1",
)


def _allowed_target(vehicle_id, thing_name):
    targets = {}
    for entry in os.environ.get("ALLOWLISTED_TARGETS", "").split(","):
        candidate_vehicle, separator, candidate_thing = entry.partition("=")
        if separator and candidate_vehicle and candidate_thing:
            targets[candidate_vehicle] = candidate_thing
    if not vehicle_id or targets.get(vehicle_id) != thing_name:
        raise ValueError("thing_not_allowlisted")
    return thing_name


def _artifact_url(bucket, key, expected_size, expected_sha256):
    expected_bucket = os.environ["ARTIFACT_BUCKET_NAME"]
    prefix = os.environ.get("ARTIFACT_KEY_PREFIX", "releases/")
    if bucket != expected_bucket or not key.startswith(prefix) or ".." in key:
        raise ValueError("artifact_not_allowlisted")
    head = s3.head_object(Bucket=bucket, Key=key)
    if head.get("ContentLength") != expected_size:
        raise ValueError("artifact_size_mismatch")
    if head.get("Metadata", {}).get("sha256") != expected_sha256:
        raise ValueError("artifact_sha256_metadata_mismatch")
    return s3.generate_presigned_url(
        "get_object",
        Params={"Bucket": bucket, "Key": key},
        ExpiresIn=int(os.environ.get("DOWNLOAD_URL_TTL_SECONDS", "3600")),
    )


def _policy_document(value):
    if isinstance(value, dict):
        return value
    return json.loads(unquote(str(value)))


def _resources_for_action(document, action):
    resources = set()
    for statement in document.get("Statement", []):
        actions = statement.get("Action", [])
        if isinstance(actions, str):
            actions = [actions]
        values = statement.get("Resource", [])
        if isinstance(values, str):
            values = [values]
        if statement.get("Effect") == "Allow" and action in actions:
            resources.update(str(value) for value in values)
    return resources


def _ensure_device_receive_policy(vehicle_id, thing_name):
    policy_name = f"{thing_name}-policy"
    account_id = os.environ["AWS_ACCOUNT_ID"]
    region = os.environ["AWS_REGION"]
    response = iot.get_policy(policyName=policy_name)
    document = _policy_document(response["policyDocument"])
    subscribe = _resources_for_action(document, "iot:Subscribe")
    receive = _resources_for_action(document, "iot:Receive")
    required_subscribe = {
        f"arn:aws:iot:{region}:{account_id}:topicfilter/mot/{vehicle_id}/{suffix}"
        for suffix in DEVICE_RECEIVE_SUFFIXES
    }
    required_receive = {
        f"arn:aws:iot:{region}:{account_id}:topic/mot/{vehicle_id}/{suffix}"
        for suffix in DEVICE_RECEIVE_SUFFIXES
    }
    missing_subscribe = sorted(required_subscribe - subscribe)
    missing_receive = sorted(required_receive - receive)
    if not missing_subscribe and not missing_receive:
        return False
    statements = document.setdefault("Statement", [])
    if missing_subscribe:
        statements.append({
            "Effect": "Allow", "Action": "iot:Subscribe",
            "Resource": missing_subscribe,
        })
    if missing_receive:
        statements.append({
            "Effect": "Allow", "Action": "iot:Receive",
            "Resource": missing_receive,
        })
    versions = iot.list_policy_versions(policyName=policy_name)["policyVersions"]
    if len(versions) >= 5:
        inactive = sorted(
            (version for version in versions if not version["isDefaultVersion"]),
            key=lambda version: version["createDate"])
        if not inactive:
            raise ValueError("device_policy_version_limit")
        iot.delete_policy_version(
            policyName=policy_name, policyVersionId=inactive[0]["versionId"])
    iot.create_policy_version(
        policyName=policy_name,
        policyDocument=json.dumps(document, separators=(",", ":")),
        setAsDefault=True,
    )
    return True


def handler(event, _context):
    request = event if isinstance(event, dict) else {}
    vehicle_id = str(request.get("vehicleId", ""))
    thing_name = _allowed_target(vehicle_id, request.get("thingName"))
    if os.environ.get("ENABLE_JOB_CREATION", "false") != "true":
        raise ValueError("job_creation_disabled")
    _ensure_device_receive_policy(vehicle_id, thing_name)
    document = dict(request.get("jobDocument") or {})
    artifact = dict(document.get("artifact") or {})
    artifact["url"] = _artifact_url(
        artifact.pop("bucket", ""), artifact.pop("key", ""),
        artifact.get("size"), artifact.get("sha256"))
    artifact["signingKeyId"] = os.environ["SIGNING_KEY_ID"]
    document["artifact"] = artifact
    signature = kms.sign(
        KeyId=os.environ["SIGNING_KEY_ARN"],
        Message=canonical_release_bytes(document),
        MessageType="RAW",
        SigningAlgorithm="ECDSA_SHA_256",
    )["Signature"]
    artifact["signature"] = base64.b64encode(signature).decode("ascii")
    document["artifact"] = artifact
    validate_job_document(document)
    request_id = str(request.get("requestId", ""))
    if request_id and not REQUEST_ID_RE.fullmatch(request_id):
        raise ValueError("invalid_request_id")
    job_id = "mot-remote-ota-" + (
        hashlib.sha256(
            f"{thing_name}\n{request_id}".encode("utf-8")).hexdigest()[:20]
        if request_id else uuid.uuid4().hex[:20])
    created_at = int(time.time())
    try:
        iot.create_job(
            jobId=job_id,
            targets=[f"arn:aws:iot:{os.environ['AWS_REGION']}:{os.environ['AWS_ACCOUNT_ID']}:thing/{thing_name}"],
            document=json.dumps(document, separators=(",", ":")),
            targetSelection="SNAPSHOT",
            timeoutConfig={"inProgressTimeoutInMinutes": 30},
            description="MOT REMOTE-OTA-001 controlled job",
        )
    except iot.exceptions.ResourceAlreadyExistsException:
        if not request_id:
            raise
        existing = audit.get_item(Key={"jobId": job_id}, ConsistentRead=True).get("Item", {})
        if existing.get("requestId") != request_id or existing.get("sha256") != document["artifact"]["sha256"]:
            raise ValueError("idempotency_conflict") from None
        return {"jobId": job_id, "thingName": thing_name,
                "createdAt": int(existing["createdAt"]), "idempotent": True}
    item = {
        "jobId": job_id,
        "createdAt": created_at,
        "thingName": thing_name,
        "vehicleId": vehicle_id,
        "operation": document["operation"],
        "target": document["release"]["target"],
        "version": document["release"]["version"],
        "sha256": document["artifact"]["sha256"],
        "status": "CREATED",
    }
    if request_id:
        item["requestId"] = request_id
        item["requestedBySub"] = str(request.get("requestedBySub", ""))
    audit.put_item(Item=item)
    return {"jobId": job_id, "thingName": thing_name, "createdAt": created_at}
