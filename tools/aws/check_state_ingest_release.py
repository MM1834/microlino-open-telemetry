#!/usr/bin/env python3
"""Read-only preflight for the inline production State-Ingest Lambda."""

import argparse
import ast
import base64
import difflib
import hashlib
import io
import json
import re
import subprocess
import textwrap
import urllib.request
import zipfile
from decimal import Decimal
from pathlib import Path
from unittest.mock import Mock


def inline_code(template):
    resource = re.search(
        r"(?ms)^  StateIngestFunction:\n(.*?)(?=^  \w+:|\Z)", template
    )
    if resource is None:
        raise ValueError("StateIngestFunction missing")
    source = re.search(r"(?m)^        ZipFile: \|\n((?: {10}[^\n]*\n|\n)+)", resource[1])
    if source is None:
        raise ValueError("Expected inline Python code")
    return textwrap.dedent(source[1]).rstrip() + "\n"


def check_contract(source, fixtures):
    tree = ast.parse(source)
    names = {"handler", "decode_payload", "json_value", "envelope_values"}
    nodes = [
        node for node in tree.body
        if isinstance(node, ast.FunctionDef) and node.name in names
        or isinstance(node, ast.Assign)
        and any(isinstance(target, ast.Name) and target.id == "ENVELOPE_SIGNAL_TYPES"
                for target in node.targets)
    ]
    table = Mock()
    table.update_item.return_value = {}
    scope = dict(
        table=table, base64=base64, json=json, Decimal=Decimal, verbose=False,
        is_history_candidate=Mock(return_value=False),
        store_history=Mock(return_value=False), store_debug=Mock(return_value=False),
        broadcast_live_update=Mock(return_value={}),
    )
    exec(compile(ast.Module(body=nodes, type_ignores=[]), "<candidate>", "exec"), scope)

    def run(topic, raw):
        table.reset_mock()
        result = scope["handler"]({
            "mqttTopic": "mot/release-test/" + topic,
            "receivedAt": 1796050001000,
            "payloadBase64": base64.b64encode(raw.encode()).decode(),
        }, None)
        writes = {
            call.kwargs["Key"]["topicSuffix"]: call.kwargs["ExpressionAttributeValues"][":v"]
            for call in table.update_item.call_args_list
        }
        return result, writes

    for name, values in fixtures.items():
        envelope = dict(version=1, vehicleId="release-test", deviceId="MOT-TEST",
                        sequence=1, sampledAt=1796050000000, values=values)
        for extras in ({}, {"future/test_signal": True}):
            payload = json.dumps({**envelope, "values": {**values, **extras}})
            result, writes = run("telemetry/state/v1", payload)
            expected = json.loads(json.dumps(values), parse_float=Decimal)
            if result.get("stored") != len(expected) or writes != expected:
                raise ValueError(f"{name}: expected every known signal to be stored, got {result}")
        bad = json.dumps({**envelope, "values": {**values, "display/soc": "invalid"}})
        result, writes = run("telemetry/state/v1", bad)
        if result.get("accepted") is not False or writes:
            raise ValueError(f"{name}: invalid known value was accepted")
    result, writes = run("display/soc", "47.5")
    if not result.get("stored") or writes != {"display/soc": Decimal("47.5")}:
        raise ValueError("Legacy single-topic write failed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("evidence", type=Path, help="New private directory for rollback ZIP and diff")
    parser.add_argument("--region", default="eu-north-1")
    parser.add_argument("--function", default="mot-dev-state-ingest")
    parser.add_argument("--reviewed-diff-sha256", help="Exact diff hash explicitly reviewed")
    args = parser.parse_args()
    live = json.loads(subprocess.check_output([
        "aws", "lambda", "get-function", "--region", args.region,
        "--function-name", args.function, "--output", "json",
    ]))
    config = live["Configuration"]
    if config["Handler"] != "index.handler":
        raise ValueError("Unexpected production handler")
    with urllib.request.urlopen(live["Code"]["Location"], timeout=20) as response:
        package = response.read()
    if base64.b64encode(hashlib.sha256(package).digest()).decode() != config["CodeSha256"]:
        raise ValueError("Downloaded ZIP does not match production CodeSha256")
    with zipfile.ZipFile(io.BytesIO(package)) as archive:
        current = archive.read("index.py").decode().rstrip() + "\n"
    candidate = inline_code(args.candidate.read_text(encoding="utf-8"))
    diff = "".join(difflib.unified_diff(
        current.splitlines(keepends=True), candidate.splitlines(keepends=True),
        fromfile="production/index.py", tofile="candidate/index.py",
    ))
    signature = hashlib.sha256(diff.encode()).hexdigest()
    args.evidence.mkdir(mode=0o700)
    (args.evidence / "previous.zip").write_bytes(package)
    (args.evidence / "code.diff").write_text(diff, encoding="utf-8")
    evidence = {
        "functionArn": config["FunctionArn"], "productionRevisionId": config["RevisionId"],
        "productionCodeSha256": config["CodeSha256"],
        "candidateTemplateSha256": hashlib.sha256(args.candidate.read_bytes()).hexdigest(),
        "codeDiffSha256": signature,
    }
    (args.evidence / "preflight.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(json.dumps(evidence, indent=2))
    fixtures = json.loads(Path(__file__).with_name("state_ingest_release_fixtures.json").read_text())
    check_contract(candidate, fixtures)
    if diff and args.reviewed_diff_sha256 != signature:
        raise SystemExit("Code differs from PROD: review code.diff before approval.")
    print("PASS: envelope and legacy write contracts; Lambda code diff accounted for.")


if __name__ == "__main__":
    main()
