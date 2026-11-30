#!/usr/bin/env python3
"""Deploy only the current inline Vehicle API code with an S3 rollback copy."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import textwrap
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]


def inline_code(template):
    start = template.index("  VehicleApiFunction:\n")
    zip_at = template.index("      ZipFile: |\n", start)
    block_start = zip_at + len("      ZipFile: |\n")
    lines = []
    for line in template[block_start:].splitlines():
        if line.strip() and len(line) - len(line.lstrip()) < 10:
            break
        lines.append("" if not line.strip() else line)
    return textwrap.dedent("\n".join(lines)).lstrip("\n") + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--function-name", default="mot-dev-vehicle-api")
    parser.add_argument("--bucket", default="mot-dev-artifacts-002581114110-eu-north-1")
    parser.add_argument("--rollback-key", required=True)
    args = parser.parse_args()

    def aws(*command):
        result = subprocess.run(
            ["aws", *command, "--region", args.region, "--output", "json"],
            check=True, capture_output=True, text=True,
        )
        return json.loads(result.stdout or "{}")

    template = (ROOT / "cloud/aws/foundation/template.yaml").read_text(
        encoding="utf-8"
    )
    source = inline_code(template)
    with tempfile.TemporaryDirectory(prefix="mot-vehicle-api-") as directory:
        directory = Path(directory)
        current = aws("lambda", "get-function", "--function-name", args.function_name)
        rollback = directory / "rollback.zip"
        urllib.request.urlretrieve(current["Code"]["Location"], rollback)
        aws(
            "s3api", "put-object", "--bucket", args.bucket,
            "--key", args.rollback_key, "--body", str(rollback),
            "--server-side-encryption", "AES256",
        )
        archive = directory / "vehicle-api.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as package:
            package.writestr("index.py", source)
        aws(
            "lambda", "update-function-code", "--function-name", args.function_name,
            "--revision-id", current["Configuration"]["RevisionId"],
            "--zip-file", f"fileb://{archive}",
        )
        subprocess.run(
            [
                "aws", "lambda", "wait", "function-updated-v2",
                "--region", args.region, "--function-name", args.function_name,
            ],
            check=True,
        )
    print(json.dumps({
        "updated": args.function_name,
        "rollback": f"s3://{args.bucket}/{args.rollback_key}",
    }, separators=(",", ":")))


if __name__ == "__main__":
    main()
