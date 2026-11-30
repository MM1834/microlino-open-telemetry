#!/usr/bin/env python3
"""Reset the controlled B.025 test unit immediately after a pending OTA boot."""

import argparse
import sys
import time

import serial


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", required=True)
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()

    deadline = time.monotonic() + args.timeout
    with serial.Serial(args.port, args.baud, timeout=0.2) as connection:
        while time.monotonic() < deadline:
            raw = connection.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").rstrip()
            print(line, flush=True)
            if "activation record running=" not in line or "state=2" not in line:
                continue
            print("REMOTE_OTA_PENDING_DETECTED: asserting hardware reset", flush=True)
            connection.dtr = False
            connection.rts = True
            time.sleep(0.1)
            connection.rts = False
            print("REMOTE_OTA_PENDING_RESET_TRIGGERED", flush=True)
            return 0
    print("REMOTE_OTA_PENDING_RESET_TIMEOUT", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
