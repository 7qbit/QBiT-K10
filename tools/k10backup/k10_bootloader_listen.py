#!/usr/bin/env python3
"""Record the K10 Pro bootloader beacon. The port is opened read-only.

Beacon layout after guanzi008 uv-k10pro-firmware (MIT).
"""
import argparse
import glob
import hashlib
import json
import os
import re
import select
import struct
import sys
import termios
import time
import tty
from pathlib import Path

from k10_backup import REPO_ROOT, BackupError, save, xor

BEACON = 0x02C0
BEACON_BODY = 36
BEACONS_NEEDED = 5
MAX_CAPTURE = 64 * 1024


def find_beacons(capture):
    """Return all (body, encoding) beacons in the captured bytes; junk is skipped."""
    found = []
    start = capture.find(b"\xab\xcd")
    while start >= 0:
        frame = capture[start:start + BEACON_BODY + 8]
        if (len(frame) == BEACON_BODY + 8 and frame[-2:] == b"\xdc\xba"
                and struct.unpack_from("<H", frame, 2)[0] == BEACON_BODY):
            # The two analyses do not say for sure whether the beacon is
            # obfuscated, so accept whichever form yields the expected header.
            for encoding, data in (("xor", xor(frame[4:-2])), ("plain", bytes(frame[4:-2]))):
                if struct.unpack_from("<HH", data) == (BEACON, BEACON_BODY - 4):
                    found.append((data[:BEACON_BODY], encoding))
                    break
        start = capture.find(b"\xab\xcd", start + 2)
    return found


def describe(body, encoding):
    version = body[20:36].split(b"\0")[0].decode("ascii", "replace")
    return {"bootloader_version": version, "encoding": encoding,
            "device_id_hex": body[4:20].hex()}


def open_read_only(path):
    fd = os.open(path, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        tty.setraw(fd)
        attrs = termios.tcgetattr(fd)
        attrs[2] |= termios.CLOCAL | termios.CREAD
        attrs[4] = attrs[5] = termios.B38400
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
    except BaseException:
        os.close(fd)
        raise
    return fd


def listen(patterns, seconds):
    """Collect bytes, following the port as it disappears and reappears."""
    capture = bytearray()
    fd, ports = None, []
    deadline = time.monotonic() + seconds
    try:
        while time.monotonic() < deadline and len(capture) < MAX_CAPTURE:
            if fd is None:
                matches = sorted(p for pattern in patterns for p in glob.glob(pattern))
                if not matches:
                    time.sleep(0.05)
                    continue
                try:
                    fd = open_read_only(matches[0])
                except (OSError, termios.error):
                    time.sleep(0.05)  # the device node is not ready yet
                    continue
                ports.append(matches[0])
                print(f"  listening on {matches[0]}", flush=True)
            try:
                if not select.select([fd], [], [], 0.1)[0]:
                    if os.path.exists(ports[-1]):
                        continue
                    raise OSError("port gone")
                data = os.read(fd, 4096)
                if not data:
                    raise OSError("port closed")
            except OSError:
                os.close(fd)
                fd = None
                print("  port disappeared, waiting for it to come back", flush=True)
                time.sleep(0.05)
                continue
            capture += data
            if len(find_beacons(capture)) >= BEACONS_NEEDED:
                break
    finally:
        if fd is not None:
            os.close(fd)
    return bytes(capture), ports


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", action="append",
                        help="port or glob (default: all USB serial ports of the radio kind)")
    parser.add_argument("--unit", default="k10pro-01")
    parser.add_argument("--seconds", type=float, default=180)
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,40}", args.unit):
        parser.error("--unit may only contain letters, digits, '_' and '-'")

    print("Listening only, nothing is sent. Now: switch the radio OFF, then hold PTT and\n"
          "switch it ON. The screen stays dark in bootloader mode.", flush=True)
    capture, ports = listen(args.port or ["/dev/cu.usbmodem*", "/dev/ttyACM*"], args.seconds)
    if not capture:
        print("FAILED: not a single byte received.", file=sys.stderr)
        return 2

    directory = REPO_ROOT / "backups" / args.unit / time.strftime("bootloader_%Y-%m-%d_%H%M%S")
    directory.mkdir(parents=True, exist_ok=False)
    beacons = find_beacons(capture)
    report = {"ports": ports, "bytes": len(capture), "beacons": len(beacons),
              "capture_sha256": hashlib.sha256(capture).hexdigest()}
    if beacons:
        report.update(describe(*beacons[-1]))
        report["all_beacons_identical"] = len({body for body, _ in beacons}) == 1
    save(directory / "capture.bin", capture)
    save(directory / "report.json", (json.dumps(report, indent=2) + "\n").encode())

    print(f"Saved to {directory}")
    if len(beacons) < BEACONS_NEEDED or not report["all_beacons_identical"]:
        print(f"INCONCLUSIVE: {len(capture)} bytes, {len(beacons)} beacon(s).", file=sys.stderr)
        return 2
    print(f"Bootloader version: {report['bootloader_version']!r} "
          f"({report['beacons']} identical beacons, {report['encoding']})")
    print("Leave bootloader mode: switch OFF, then ON without PTT.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (BackupError, OSError) as error:
        print(f"FAILED: {error}", file=sys.stderr)
        sys.exit(2)
