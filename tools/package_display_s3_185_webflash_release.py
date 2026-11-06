#!/usr/bin/env python3
"""Package an immutable full-install MOT Display 1.85C WebFlash release."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "firmware" / "mot-display-c6" / ".pio" / "build" / "waveshare-esp32-s3-touch-lcd-185c-v2"
DEFAULT_FACTORY = BUILD / "firmware.factory.bin"
DEFAULT_BOOTLOADER = BUILD / "bootloader.bin"
DEFAULT_PARTITIONS = BUILD / "partitions.bin"
DEFAULT_APPLICATION = BUILD / "firmware.bin"
TARGET = "waveshare-esp32-s3-touch-lcd-185c-v2"
BOARD_MODEL = "Waveshare ESP32-S3-Touch-LCD-1.85C V2 (360x360, 16 MB)"
CHIP_FAMILY = "ESP32-S3"
FLASH_SIZE = 16 * 1024 * 1024
BOOTLOADER_OFFSET = 0x0
PARTITIONS_OFFSET = 0x8000
APPLICATION_OFFSET = 0x10000
VERSION_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")


def _bytes(path: Path, label: str) -> bytes:
    if not path.is_file():
        raise ValueError(f"{label} missing: {path}")
    value = path.read_bytes()
    if not value:
        raise ValueError(f"{label} is empty: {path}")
    return value


def compose_factory_image(base_factory: Path, application: Path, output: Path) -> Path:
    """Keep the accepted boot chain/partition layout and replace app0 exactly."""
    base_bytes = _bytes(base_factory, "base factory image")
    application_bytes = _bytes(application, "application")
    if base_bytes[0] != 0xE9 or application_bytes[0] != 0xE9:
        raise ValueError("invalid ESP image header")
    if len(base_bytes) < APPLICATION_OFFSET:
        raise ValueError("base factory image does not contain an application offset")
    if APPLICATION_OFFSET + len(application_bytes) > FLASH_SIZE:
        raise ValueError("composed factory image exceeds physical flash")
    composed = base_bytes[:APPLICATION_OFFSET] + application_bytes
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(composed)
    return output


def build_manifest(
    factory: Path,
    bootloader: Path,
    partitions: Path,
    application: Path,
    version: str,
    version_marker: str,
) -> dict:
    if not VERSION_RE.fullmatch(version):
        raise ValueError("invalid display release version")
    if factory.name != "firmware.factory.bin":
        raise ValueError("only PlatformIO firmware.factory.bin is allowed")
    factory_bytes = _bytes(factory, "factory image")
    bootloader_bytes = _bytes(bootloader, "bootloader")
    partition_bytes = _bytes(partitions, "partition table")
    application_bytes = _bytes(application, "application")
    if factory_bytes[0] != 0xE9 or bootloader_bytes[0] != 0xE9:
        raise ValueError("invalid ESP image header")
    if len(factory_bytes) > FLASH_SIZE:
        raise ValueError("factory image exceeds physical flash")
    if factory_bytes[BOOTLOADER_OFFSET:len(bootloader_bytes)] != bootloader_bytes:
        raise ValueError("factory image does not contain the reviewed bootloader")
    if factory_bytes[PARTITIONS_OFFSET:PARTITIONS_OFFSET + len(partition_bytes)] != partition_bytes:
        raise ValueError("factory image does not contain the reviewed partition table")
    if factory_bytes[APPLICATION_OFFSET:APPLICATION_OFFSET + len(application_bytes)] != application_bytes:
        raise ValueError("factory image does not contain the reviewed display application")
    marker = version_marker.encode("utf-8")
    if not marker or marker not in application_bytes:
        raise ValueError("display application does not contain the expected version marker")
    digest = hashlib.sha256(factory_bytes).hexdigest()
    artifact_name = f"mot-{TARGET}-{version.lower()}-{digest[:12]}.bin"
    return {
        "schemaVersion": 2,
        "target": TARGET,
        "boardModel": BOARD_MODEL,
        "version": version,
        "chipFamily": CHIP_FAMILY,
        "flashSizeBytes": FLASH_SIZE,
        "installMode": "factory-install",
        "writePlan": [{"offset": 0, "size": len(factory_bytes)}],
        "artifact": {"file": artifact_name, "size": len(factory_bytes), "sha256": digest},
        "replaces": ["vendor-firmware", "bootloader", "partition-table", "application"],
        "factoryErase": False,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--factory", type=Path, default=DEFAULT_FACTORY)
    parser.add_argument(
        "--base-factory", type=Path,
        help="compose a full image from this accepted factory base and --application",
    )
    parser.add_argument("--bootloader", type=Path, default=DEFAULT_BOOTLOADER)
    parser.add_argument("--partitions", type=Path, default=DEFAULT_PARTITIONS)
    parser.add_argument("--application", type=Path, default=DEFAULT_APPLICATION)
    parser.add_argument("--version", required=True)
    parser.add_argument(
        "--version-marker",
        help="exact marker expected in the application; defaults to --version",
    )
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    factory = args.factory
    if args.base_factory:
        factory = compose_factory_image(
            args.base_factory, args.application,
            args.output_dir / ".staging" / "firmware.factory.bin",
        )
    version_marker = args.version_marker or args.version
    manifest = build_manifest(
        factory, args.bootloader, args.partitions, args.application,
        args.version, version_marker,
    )
    args.output_dir.mkdir(parents=True, exist_ok=True)
    artifact = args.output_dir / manifest["artifact"]["file"]
    artifact.write_bytes(factory.read_bytes())
    manifest_path = artifact.with_suffix(".json")
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(manifest_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
