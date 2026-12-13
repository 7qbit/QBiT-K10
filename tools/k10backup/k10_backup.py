#!/usr/bin/env python3
"""Read-only external flash backup of a UV-K10 Pro running stock firmware.

Sends only 0x02BC (hello, also sets the radio clock) and 0x02C3 (read).
Covers 0x000000-0x1FEFFF. Protocol after guanzi008 uv-k10pro-firmware / -web (MIT).
"""
import argparse
import fcntl
import hashlib
import json
import os
import re
import secrets
import select
import struct
import sys
import termios
import time
import tty
from pathlib import Path

HELLO, HELLO_REPLY = 0x02BC, 0x02BD
READ, READ_REPLY = 0x02C3, 0x02C4
ALLOWED_COMMANDS = frozenset({HELLO, READ})

READ_LIMIT = 0x1FF000  # first address that is NOT readable with stock firmware
FULL_LIMIT = 0x400000  # whole chip; needs a build with -DENABLE_K10_FULL_READ=true
CHUNK = 128
# A hello opens a 6 s serial session in this firmware and reads do not extend it.
KEEPALIVE_S = 2.0
CALIBRATION_ADDRESS, CALIBRATION_SIZE = 0x020000, 512
MAX_BODY = 375
XOR_KEY = bytes.fromhex("166c14e62e910d402135d5401303e980")
REPLY_TIMEOUT_S = 2.0
REPO_ROOT = Path(__file__).resolve().parents[2]


class BackupError(Exception):
    pass


def crc16_x25(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x8408 if crc & 1 else 0)
    return crc ^ 0xFFFF


def xor(data):
    return bytes(b ^ XOR_KEY[i % len(XOR_KEY)] for i, b in enumerate(data))


def encode_frame(body):
    payload = body + struct.pack("<H", crc16_x25(body))
    return b"\xab\xcd" + struct.pack("<H", len(body)) + xor(payload) + b"\xdc\xba"


def hello_body(session, utc_seconds):
    # The vendor CPS declares 4 although 24 payload bytes follow. Bytes after the
    # timestamp stay zero (a flag there would make the radio take APRS data).
    return struct.pack("<HHII16x", HELLO, 4, session, utc_seconds)


def read_body(session, address, count, limit=READ_LIMIT):
    if not (1 <= count <= CHUNK and 0 <= address and address + count <= limit):
        raise BackupError(f"refusing read outside 0..0x{limit:06X}: 0x{address:06X}+{count}")
    return struct.pack("<HHIHHI", READ, 12, address, count, 0, session)


def take_frame(buffer):
    """Remove one reply body from `buffer`, or return None if it is incomplete."""
    start = buffer.find(b"\xab\xcd")
    if start < 0:
        del buffer[:max(0, len(buffer) - 1)]  # keep a possible leading 0xAB
        return None
    del buffer[:start]
    if len(buffer) < 4:
        return None
    size = struct.unpack_from("<H", buffer, 2)[0]
    if not 4 <= size <= MAX_BODY:
        raise BackupError(f"implausible reply length {size}")
    if len(buffer) < size + 8:
        return None
    frame = bytes(buffer[:size + 8])
    del buffer[:size + 8]
    if frame[-2:] != b"\xdc\xba":
        raise BackupError("reply has no end marker")
    data = xor(frame[4:-2])
    body, checksum = data[:-2], struct.unpack("<H", data[-2:])[0]
    # Stock sends the constant 0xFFFF on USB instead of a CRC, so replies are not
    # integrity protected. This is why the flash is read twice and compared.
    if checksum not in (0xFFFF, crc16_x25(body)):
        raise BackupError(f"reply checksum mismatch: 0x{checksum:04X}")
    return body


class Link:
    """Serial connection that only lets allow-listed requests out."""

    def __init__(self, path, timeout=REPLY_TIMEOUT_S, drop_modem_lines=True):
        self.timeout = timeout
        self.buffer = bytearray()
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            self._configure(drop_modem_lines)
        except BaseException:
            os.close(self.fd)
            raise

    def _configure(self, drop_modem_lines):
        fcntl.ioctl(self.fd, termios.TIOCEXCL)
        tty.setraw(self.fd)
        attrs = termios.tcgetattr(self.fd)
        attrs[2] |= termios.CLOCAL | termios.CREAD
        attrs[4] = attrs[5] = termios.B38400
        termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
        if drop_modem_lines:
            try:  # match the vendor tool: DTR and RTS off
                fcntl.ioctl(self.fd, termios.TIOCMBIC,
                            struct.pack("i", termios.TIOCM_DTR | termios.TIOCM_RTS))
            except OSError:
                pass  # pseudo terminals used by the tests have no modem lines
        termios.tcflush(self.fd, termios.TCIOFLUSH)

    def close(self):
        # Linux keeps the exclusive flag as long as anyone else holds the port.
        try:
            fcntl.ioctl(self.fd, termios.TIOCNXCL)
        except OSError:
            pass  # device already gone
        os.close(self.fd)

    def send(self, body):
        command = struct.unpack_from("<H", body)[0]
        if command not in ALLOWED_COMMANDS:
            raise BackupError(f"refusing to send command 0x{command:04X}")
        pending = memoryview(encode_frame(body))
        deadline = time.monotonic() + self.timeout
        while pending:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not select.select([], [self.fd], [], remaining)[1]:
                raise BackupError("timeout while sending")
            pending = pending[os.write(self.fd, pending):]

    def receive(self, expected_command):
        deadline = time.monotonic() + self.timeout
        while True:
            body = take_frame(self.buffer)
            if body is not None:
                break
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not select.select([self.fd], [], [], remaining)[0]:
                raise BackupError("no reply from the radio (not retrying)")
            data = os.read(self.fd, 4096)
            if not data:
                raise BackupError("radio disconnected")
            self.buffer += data
        if len(body) < 4:
            raise BackupError("reply too short")
        command, length = struct.unpack_from("<HH", body)
        if command != expected_command or length != len(body) - 4:
            raise BackupError(f"unexpected reply 0x{command:04X}, length {length}")
        return body[4:]


def hello(link, session):
    link.send(hello_body(session, int(time.time())))
    payload = link.receive(HELLO_REPLY)
    # Stock answers with 52 bytes, this firmware with 36; the fields used here
    # sit at the same offsets (this firmware has no parameter version: 0).
    if len(payload) not in (36, 52):
        raise BackupError(f"unknown hello reply layout ({len(payload)} bytes)")
    info = {
        "firmware": payload[:16].split(b"\0")[0].decode("ascii", "replace").strip(),
        "password_set": payload[16],
        "lock_flag": payload[17],
        "params_version": payload[18],
    }
    # With a password or lock the radio may answer reads with zeros instead of an
    # error. Authentication is deliberately not implemented.
    if info["password_set"] or info["lock_flag"]:
        raise BackupError(f"radio reports password/lock state {info}; no data was read")
    return info


def read_chunk(link, session, address, count, limit=READ_LIMIT):
    link.send(read_body(session, address, count, limit))
    payload = link.receive(READ_REPLY)
    if len(payload) != count + 8 or struct.unpack_from("<IHH", payload) != (address, count, 0):
        raise BackupError(f"reply does not match request at 0x{address:06X}")
    return payload[8:]


def read_flash(link, session, end, label):
    data = bytearray()
    renewed = time.monotonic()
    for address in range(0, end, CHUNK):
        if time.monotonic() - renewed >= KEEPALIVE_S:
            hello(link, session)
            renewed = time.monotonic()
        data += read_chunk(link, session, address, min(CHUNK, end - address), end)
        if address % 0x10000 == 0:
            print(f"  {label}: 0x{address:06X} / 0x{end:06X}", flush=True)
    return bytes(data)


def check_plausible(data):
    calibration = data[CALIBRATION_ADDRESS:CALIBRATION_ADDRESS + CALIBRATION_SIZE]
    if len(set(calibration)) == 1:
        raise BackupError(f"calibration area is uniform (0x{calibration[0]:02X}); "
                          "the radio probably blocked the read")
    return calibration


def save(path, data):
    """Write once (never overwrite), flush to disk and verify by reading back."""
    with open(path, "xb") as handle:
        handle.write(data)
        handle.flush()
        os.fsync(handle.fileno())
    if path.read_bytes() != data:
        raise BackupError(f"read-back of {path} differs")
    path.chmod(0o444)
    return hashlib.sha256(data).hexdigest()


def run_backup(link, directory, end=READ_LIMIT):
    session = secrets.randbits(32)
    info = hello(link, session)
    print(f"Radio firmware: {info['firmware']!r}, parameter version {info['params_version']}")
    directory.mkdir(parents=True, exist_ok=False)

    first = read_flash(link, session, end, "pass 1")
    calibration = check_plausible(first)
    sums = {"flash_pass1.bin": save(directory / "flash_pass1.bin", first)}
    second = read_flash(link, session, end, "pass 2")
    sums["flash_pass2.bin"] = save(directory / "flash_pass2.bin", second)

    differing = [f"0x{a:06X}" for a in range(0, end, 0x1000)
                 if first[a:a + 0x1000] != second[a:a + 0x1000]]
    if not differing:
        sums["calibration_0x020000_512.bin"] = save(
            directory / "calibration_0x020000_512.bin", calibration)

    save(directory / "SHA256SUMS",
         "".join(f"{digest}  {name}\n" for name, digest in sums.items()).encode())
    report = dict(info, range_start="0x000000", range_end_exclusive=f"0x{end:06X}",
                  passes_identical=not differing, differing_sectors=differing)
    if end == FULL_LIMIT:
        # A 2 MiB chip would ignore the top address bit and repeat the lower half.
        half = FULL_LIMIT // 2
        report["upper_half_mirrors_lower"] = first[half:] == first[:half]
        report["upper_half_blank"] = first[half:] == b"\xff" * half
    save(directory / "report.json", (json.dumps(report, indent=2) + "\n").encode())
    if differing:
        raise BackupError(f"the two passes differ in sectors {differing}; "
                          "backup is NOT verified")
    return sums["flash_pass1.bin"]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", required=True, help="e.g. /dev/cu.usbmodem...")
    parser.add_argument("--unit", default="k10pro-01",
                        help="your label for this radio (the USB serial is not unique)")
    parser.add_argument("--full", action="store_true",
                        help="all 4 MiB; only works with an ENABLE_K10_FULL_READ build")
    args = parser.parse_args(argv)
    end = FULL_LIMIT if args.full else READ_LIMIT
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,40}", args.unit):
        parser.error("--unit may only contain letters, digits, '_' and '-'")
    directory = REPO_ROOT / "backups" / args.unit / time.strftime("%Y-%m-%d_%H%M%S")

    print(f"""Target   : {args.port}
Sends    : 0x02BC hello (SETS THE RADIO CLOCK to the current UTC time)
           0x02C3 read, 0x000000-0x{end - 1:06X}, twice
Never    : write, erase or bootloader commands
Saves to : {directory}""")
    try:
        answer = input("Type READ to start: ")
    except EOFError:
        answer = ""
    if answer != "READ":
        print("Aborted, nothing was opened or sent.")
        return 1

    try:
        link = Link(args.port)
        try:
            digest = run_backup(link, directory, end)
        finally:
            link.close()
    except (BackupError, OSError) as error:
        print(f"FAILED: {error}", file=sys.stderr)
        return 2
    print(f"OK: both passes identical, SHA-256 {digest}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
