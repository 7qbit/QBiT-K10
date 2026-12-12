#!/usr/bin/env python3
"""Flash a UV-K10 Pro through its bootloader (hold PTT while switching on).

Sends only 0x02D8 and 0x02C1. The first 0x02C1 erases the whole application.
Accepts the stock 8.02.16 file or a build with a manifest from check_image.py.
Used once on a K10 Pro with bootloader 8.02.05, from macOS.
"""
import argparse
import glob
import hashlib
import json
import os
import select
import struct
import sys
import termios
import time
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(TOOLS / "k10backup"), str(TOOLS / "serialtool")]

import _fwcodec  # noqa: E402  (vendor update file format)
from check_image import APP_SIZE, TARGET, ImageError, check_vectors  # noqa: E402
from k10_backup import REPO_ROOT, BackupError, Link, encode_frame, xor  # noqa: E402
from k10_bootloader_listen import describe, find_beacons  # noqa: E402

CONNECT, PROGRAM, PROGRAM_ACK = 0x02D8, 0x02C1, 0x02C2
ALLOWED_COMMANDS = frozenset({CONNECT, PROGRAM})
PAGE = 256
STOCK_SHA256 = "061759672cc69a1b00420ce6fae67b0756d3db111f8fa4329cadc940dcd17f17"
BOOTLOADER_SERIES = "8.02"


class FlashError(Exception):
    pass


def load_image(path, allow_tx=False):
    """Return (raw image, description)."""
    data = path.read_bytes()
    manifest_path = path.with_suffix(".manifest.json")
    if manifest_path.exists():
        manifest = json.loads(manifest_path.read_text())
        if manifest.get("target") != TARGET:
            raise FlashError("manifest is for another target")
        if manifest.get("sha256") != hashlib.sha256(data).hexdigest():
            raise FlashError("image does not match its manifest; run check_image.py again")
        if manifest.get("transmit_enabled") is not False and not allow_tx:
            raise FlashError("this build can transmit; refused without --allow-tx")
        check_vectors(data)
        kind = "own build, TX " + ("ENABLED" if manifest["transmit_enabled"] else "disabled")
        return data, kind
    if _fwcodec.is_packed_image(data):
        raw, version = _fwcodec.decode_packed_image(data)
        if hashlib.sha256(raw).hexdigest() == STOCK_SHA256:
            check_vectors(raw)
            return raw, f"stock firmware {version}"
    raise FlashError("unknown image: neither the pinned stock file nor a build with manifest")


def check_backups(unit_dir):
    """Require a verified flash backup; return the recorded bootloader report."""
    verified = False
    for sums in sorted(unit_dir.glob("*/SHA256SUMS")):
        entries = dict(reversed(line.split()) for line in sums.read_text().splitlines())
        if "calibration_0x020000_512.bin" not in entries:
            continue
        for name, digest in entries.items():
            if hashlib.sha256((sums.parent / name).read_bytes()).hexdigest() != digest:
                raise FlashError(f"backup file {sums.parent / name} is corrupt")
        verified = True
    if not verified:
        raise FlashError(f"no verified flash and calibration backup in {unit_dir}")
    for path in sorted(unit_dir.glob("bootloader_*/report.json"), reverse=True):
        report = json.loads(path.read_text())
        if report.get("device_id_hex") and report.get("all_beacons_identical"):
            return report
    raise FlashError(f"no bootloader report in {unit_dir}; run k10_bootloader_listen.py")


def connect_body(bootloader_version):
    # The bootloader compares these four characters with its own version.
    return struct.pack("<HH4s", CONNECT, 4, bootloader_version[:4].encode("ascii"))


def program_body(cookie, index, total, page):
    if len(page) != PAGE or not 0 <= index < total <= APP_SIZE // PAGE:
        raise FlashError("page outside the application area")
    # Data at body offset 16. qshosfw/kern puts it 4 bytes later.
    return struct.pack("<HHIHHI", PROGRAM, 268, cookie, index, total, 0) + page


def find_ack(buffer):
    """Pop the next 0x02C2 reply as (cookie, index, status), ignoring beacons."""
    while True:
        start = buffer.find(b"\xab\xcd")
        if start < 0 or len(buffer) < start + 4:
            return None
        size = struct.unpack_from("<H", buffer, start + 2)[0]
        end = start + size + 8
        if 4 <= size <= 64:
            if len(buffer) < end:
                return None
            frame = bytes(buffer[start:end])
            if frame[-2:] == b"\xdc\xba":
                del buffer[:end]
                for data in (xor(frame[4:-2]), frame[4:-2]):
                    if size >= 11 and struct.unpack_from("<H", data)[0] == PROGRAM_ACK:
                        return struct.unpack_from("<IHB", data, 4)
                continue
        del buffer[:start + 2]


class Bootloader:
    def __init__(self, link):
        self.link = link

    def send(self, body):
        command = struct.unpack_from("<H", body)[0]
        if command not in ALLOWED_COMMANDS:
            raise FlashError(f"refusing to send command 0x{command:04X}")
        pending = memoryview(encode_frame(body))
        deadline = time.monotonic() + 5
        while pending:
            if not select.select([], [self.link.fd], [], max(0, deadline - time.monotonic()))[1]:
                raise FlashError("timeout while sending")
            pending = pending[os.write(self.link.fd, pending):]

    def _read(self, deadline):
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([self.link.fd], [], [], remaining)[0]:
            return False
        data = os.read(self.link.fd, 4096)
        if not data:
            raise FlashError("radio disconnected")
        self.link.buffer += data
        return True

    def wait_beacon(self, seconds):
        termios.tcflush(self.link.fd, termios.TCIFLUSH)  # only fresh beacons count
        self.link.buffer.clear()
        deadline = time.monotonic() + seconds
        while True:
            beacons = find_beacons(bytes(self.link.buffer))
            if len(beacons) >= 2:
                return describe(*beacons[-1])
            if not self._read(deadline):
                raise FlashError("no bootloader beacon (hold PTT while switching on)")

    def wait_ack(self, seconds):
        deadline = time.monotonic() + seconds
        while True:
            ack = find_ack(self.link.buffer)
            if ack:
                return ack
            if not self._read(deadline):
                raise FlashError("no acknowledgement")


def check_radio(seen, recorded):
    if seen["device_id_hex"] != recorded["device_id_hex"]:
        raise FlashError("this is not the radio the backup belongs to")
    version = seen["bootloader_version"]
    if version != recorded["bootloader_version"] or not version.startswith(BOOTLOADER_SERIES):
        raise FlashError(f"unexpected bootloader version {version!r}")


def program(bootloader, image, version, cookie, first_timeout=15.0, timeout=3.0):
    image += b"\xff" * (-len(image) % PAGE)
    total = len(image) // PAGE
    for _ in range(3):
        bootloader.send(connect_body(version))
        time.sleep(0.1)
    bootloader.link.buffer.clear()
    for index in range(total):
        try:
            bootloader.send(program_body(cookie, index, total,
                                         image[index * PAGE:(index + 1) * PAGE]))
            ack = bootloader.wait_ack(first_timeout if index == 0 else timeout)
            if ack != (cookie, index, 0):
                raise FlashError(f"bad acknowledgement {ack}")
        except (FlashError, OSError) as error:
            if index == 0 and "bad acknowledgement" in str(error) and ack[2] == 1:
                state = "The bootloader refused the version; nothing was erased."
            else:
                state = ("The application may be erased or incomplete. The bootloader is "
                         "untouched: switch off, enter it again with PTT and flash once more.")
            raise FlashError(f"page {index}/{total}: {error}. {state} Not retrying.") from error
        if index % 32 == 0 or index == total - 1:
            print(f"  page {index + 1}/{total}", flush=True)
    return total


def connect(patterns, seconds=120):
    """Wait for the beacon. The port vanishes while the radio is switched off, so
    keep reopening it until a bootloader talks. Nothing is sent here."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        for path in sorted(p for pattern in patterns for p in glob.glob(pattern)):
            link = None
            try:
                # DTR stays on: that is how the beacon was received on our radio.
                link = Link(path, drop_modem_lines=False)
                bootloader = Bootloader(link)
                return bootloader, bootloader.wait_beacon(1.0)
            except (FlashError, OSError, termios.error):
                if link:
                    link.close()
        time.sleep(0.1)
    raise FlashError("no bootloader beacon (hold PTT while switching on)")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("image", type=Path)
    parser.add_argument("--unit", default="k10pro-01")
    parser.add_argument("--port")
    parser.add_argument("--allow-tx", action="store_true", help="accept a build that can transmit")
    parser.add_argument("--check-only", action="store_true", help="validate files, open nothing")
    args = parser.parse_args(argv)
    try:
        image, kind = load_image(args.image, args.allow_tx)
        recorded = check_backups(REPO_ROOT / "backups" / args.unit)
        digest = hashlib.sha256(image).hexdigest()
        print(f"Target     : {TARGET}, unit {args.unit}\nImage      : {args.image}\n"
              f"Type       : {kind}\nSize       : {len(image)} bytes\nSHA-256    : {digest}\n"
              f"Bootloader : {recorded['bootloader_version']} (recorded)")
        if args.check_only:
            print("Files are OK. Nothing was opened or sent.")
            return 0

        print("Put the radio into bootloader mode: OFF, then hold PTT and switch ON.")
        time.sleep(0.1)
        bootloader, seen = connect([args.port] if args.port else
                                   ["/dev/cu.usbmodem*", "/dev/ttyACM*"])
        try:
            check_radio(seen, recorded)
            phrase = f"FLASH {digest[:8]}"
            print(f"Bootloader found. Flashing ERASES the current firmware.")
            try:
                answer = input(f"Type '{phrase}' to continue: ")
            except EOFError:
                answer = ""
            if answer != phrase:
                print("Aborted, nothing was sent.")
                return 1
            seen = bootloader.wait_beacon(5)  # still there, still the same radio
            check_radio(seen, recorded)
            program(bootloader, image, seen["bootloader_version"], int(time.time()) & 0xFFFFFFFF)
        finally:
            bootloader.link.close()
    except (FlashError, ImageError, BackupError, OSError, ValueError) as error:
        print(f"FAILED: {error}", file=sys.stderr)
        return 2
    print("All pages acknowledged. The bootloader starts the firmware by itself.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
