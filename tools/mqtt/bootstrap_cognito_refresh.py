#!/usr/bin/env python3
"""One-time SRP bootstrap that stores a Cognito refresh token without printing it."""

from __future__ import annotations

import argparse
import getpass
import logging
import os
from pathlib import Path
import stat
import tempfile


def replace_env_value(path: Path, name: str, value: str):
    if "\n" in value or "\r" in value or not value:
        raise RuntimeError("invalid token value")
    metadata = path.lstat()
    if stat.S_ISLNK(metadata.st_mode) or not stat.S_ISREG(metadata.st_mode):
        raise RuntimeError("environment path must be a regular, non-symlink file")
    lines = path.read_text(encoding="utf-8").splitlines()
    replacement = f"{name}={value}"
    found = False
    updated = []
    for line in lines:
        if line.startswith(f"{name}="):
            if found:
                continue
            updated.append(replacement)
            found = True
        else:
            updated.append(line)
    if not found:
        updated.append(replacement)

    descriptor, temporary_name = tempfile.mkstemp(
        prefix=f".{path.name}.", dir=path.parent
    )
    try:
        os.fchmod(descriptor, stat.S_IMODE(metadata.st_mode))
        os.fchown(descriptor, metadata.st_uid, metadata.st_gid)
        with os.fdopen(descriptor, "w", encoding="utf-8") as stream:
            descriptor = -1
            stream.write("\n".join(updated) + "\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary_name, path)
    finally:
        if descriptor >= 0:
            os.close(descriptor)
        try:
            os.unlink(temporary_name)
        except FileNotFoundError:
            pass


def main():
    parser = argparse.ArgumentParser(
        description="Obtain a Cognito SRP refresh token once and store it securely"
    )
    parser.add_argument("--env", default="/etc/mot-aws-snapshot-bridge.env")
    parser.add_argument("--region", required=True)
    parser.add_argument("--user-pool-id", required=True)
    parser.add_argument("--client-id", required=True)
    parser.add_argument("--username", required=True)
    args = parser.parse_args()

    try:
        from pycognito import Cognito
    except ImportError as failure:
        raise SystemExit("Install bootstrap dependency: python -m pip install pycognito") from failure

    for noisy in ("botocore", "boto3", "urllib3"):
        logging.getLogger(noisy).setLevel(logging.WARNING)
    password = getpass.getpass("Cognito password (not stored): ")
    if not password:
        raise SystemExit("No password entered")
    client = Cognito(
        args.user_pool_id,
        args.client_id,
        user_pool_region=args.region,
        username=args.username,
    )
    client.authenticate(password=password)
    password = ""
    refresh_token = getattr(client, "refresh_token", None)
    if not isinstance(refresh_token, str) or not refresh_token:
        raise SystemExit("Cognito did not return a refresh token")
    replace_env_value(Path(args.env), "MOT_COGNITO_REFRESH_TOKEN", refresh_token)
    replace_env_value(Path(args.env), "MOT_COGNITO_REFRESH_MODE", "idp")
    replace_env_value(Path(args.env), "MOT_COGNITO_REGION", args.region)
    print(f"Refresh token stored in {args.env}; token value was not printed.")


if __name__ == "__main__":
    main()
