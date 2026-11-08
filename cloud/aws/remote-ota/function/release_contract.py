import re
import base64
from urllib.parse import urlparse


TARGET = "mot-c6-n16"
BOARD = "nanoESP32-C6-N16"
CHIP = "ESP32-C6"
FLASH_SIZE = 16777216
PARTITION_SCHEMA = "mot-c6-n16-ab-5m-v1"
DISPLAY_CONTRACTS = {
    "waveshare-esp32-s3-touch-lcd-185c-v2": {
        "board": "waveshare-esp32-s3-touch-lcd-185c",
        "chip": "ESP32-S3",
        "flashSize": 16777216,
        "partitionSchema": "esp32-s3-default-16mb-v1",
    },
    "lilygo-t-display-s3-long": {
        "board": "lilygo-t-display-s3-long",
        "chip": "ESP32-S3",
        "flashSize": 16777216,
        "partitionSchema": "lilygo-s3-long-default-16mb-v1",
    },
}
OPERATIONS = {
    "probe", "download-probe", "adapter-stage-probe",
    "adapter-update", "display-update",
}
SHA256_RE = re.compile(r"^[0-9a-f]{64}$")


def canonical_release_bytes(document):
    release = document["release"]
    artifact = document["artifact"]
    fields = (
        ("schemaVersion", str(document["schemaVersion"])),
        ("operation", document["operation"]),
        ("target", release["target"]),
        ("board", release["board"]),
        ("chip", release["chip"]),
        ("flashSize", str(release["flashSize"])),
        ("partitionSchema", release["partitionSchema"]),
        ("predecessor", release["predecessor"]),
        ("version", release["version"]),
        ("size", str(artifact["size"])),
        ("sha256", artifact["sha256"]),
    )
    return ("MOT-REMOTE-OTA-V2\n" + "".join(
        f"{name}={value}\n" for name, value in fields)).encode("utf-8")


def validate_job_document(document):
    if not isinstance(document, dict) or document.get("schemaVersion") != 2:
        raise ValueError("unsupported_schema")
    if document.get("operation") not in OPERATIONS:
        raise ValueError("unsupported_operation")
    release = document.get("release")
    artifact = document.get("artifact")
    if not isinstance(release, dict) or not isinstance(artifact, dict):
        raise ValueError("incomplete_release")
    display_release = document.get("operation") == "display-update"
    if display_release:
        display_contract = DISPLAY_CONTRACTS.get(release.get("target"))
        if display_contract is None:
            raise ValueError("target_mismatch")
        expected_board = display_contract["board"]
        expected_chip = display_contract["chip"]
        expected_flash_size = display_contract["flashSize"]
        expected_partition_schema = display_contract["partitionSchema"]
    else:
        if release.get("target") != TARGET:
            raise ValueError("target_mismatch")
        expected_board = BOARD
        expected_chip = CHIP
        expected_flash_size = FLASH_SIZE
        expected_partition_schema = PARTITION_SCHEMA
    if release.get("board") != expected_board:
        raise ValueError("board_mismatch")
    if release.get("chip") != expected_chip:
        raise ValueError("chip_mismatch")
    if release.get("flashSize") != expected_flash_size:
        raise ValueError("flash_size_mismatch")
    if release.get("partitionSchema") != expected_partition_schema:
        raise ValueError("partition_schema_mismatch")
    predecessor = release.get("predecessor")
    if not isinstance(predecessor, str) or not predecessor or len(predecessor) > 63:
        raise ValueError("invalid_predecessor")
    version = release.get("version")
    if not isinstance(version, str) or not version or len(version) > 63:
        raise ValueError("invalid_version")
    size = artifact.get("size")
    if not isinstance(size, int) or isinstance(size, bool) or not 0 < size <= 0x500000:
        raise ValueError("invalid_size")
    if not SHA256_RE.fullmatch(str(artifact.get("sha256", ""))):
        raise ValueError("invalid_sha256")
    if not isinstance(artifact.get("signingKeyId"), str) or not artifact["signingKeyId"]:
        raise ValueError("invalid_signing_key")
    signature = artifact.get("signature")
    if not isinstance(signature, str) or not signature or len(signature) > 512:
        raise ValueError("invalid_signature")
    try:
        decoded_signature = base64.b64decode(signature, validate=True)
    except (ValueError, TypeError):
        raise ValueError("invalid_signature_encoding") from None
    if not 64 <= len(decoded_signature) <= 80:
        raise ValueError("invalid_signature_length")
    url = artifact.get("url")
    parsed = urlparse(url) if isinstance(url, str) else None
    if not parsed or parsed.scheme != "https" or not parsed.netloc or len(url) > 2048:
        raise ValueError("invalid_artifact_url")
    return document
