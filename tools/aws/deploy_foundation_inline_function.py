#!/usr/bin/env python3
"""Deploy one inline Foundation Lambda with an encrypted rollback copy."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[2]


def inline_code(template: str, resource_name: str) -> str:
    lines = template.splitlines()
    start = lines.index(f"  {resource_name}:")
    zip_line = next(
        index for index in range(start, len(lines))
        if lines[index] == "        ZipFile: |"
    )
    code = []
    for line in lines[zip_line + 1:]:
        if line.strip() and not line.startswith("          "):
            break
        code.append(line[10:] if line.strip() else "")
    return "\n".join(code) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--resource-name", required=True)
    parser.add_argument("--function-name", required=True)
    parser.add_argument("--rollback-key", required=True)
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument(
        "--bucket", default="mot-dev-artifacts-002581114110-eu-north-1"
    )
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
    source = inline_code(template, args.resource_name)
    compile(source, args.resource_name, "exec")

    with tempfile.TemporaryDirectory(prefix="mot-foundation-lambda-") as directory:
        directory = Path(directory)
        current = aws("lambda", "get-function", "--function-name", args.function_name)
        rollback = directory / "rollback.zip"
        urllib.request.urlretrieve(current["Code"]["Location"], rollback)
        aws(
            "s3api", "put-object", "--bucket", args.bucket,
            "--key", args.rollback_key, "--body", str(rollback),
            "--server-side-encryption", "AES256",
        )
        archive = directory / "function.zip"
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
