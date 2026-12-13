#!/usr/bin/env python3
"""Install overlay apps (.app) on a UV-K10 Pro that runs QBiT-K10.

Without files it only lists the app slots. With files it shows the plan, asks
for confirmation, then writes and reads back each app. It uses the firmware's
app slot commands only, so the radio itself keeps every write inside the app
region of the external flash. Run it with the radio switched on normally.
"""
import argparse
import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "k10backup"))
import k10_backup as k10  # noqa: E402  (serial port and reply framing)

SESSION, SESSION_REPLY = 0x0514, 0x0515
INFO, ERASE, WRITE, VALIDATE, READ = 0x0730, 0x0732, 0x0734, 0x0736, 0x0760

SLOTS = 46
HEADER = struct.Struct("<4sHBBIIHH16s16sIIHH")
MAGIC = b"FAP1"
COMMITTED = 0x0001
ASSET_OFFSET, ASSET_MAX = 0x100, 0xF00
CODE_OFFSET, CODE_MAX = 0x1000, 0x1000
CHUNK = 128
ERRORS = ["ok", "slot", "magic", "ABI", "not committed", "size", "CRC", "link address",
          "session", "missing capability"]


class InstallError(Exception):
    pass


def crc_xmodem(data):
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def encode_frame(body):
    payload = body + struct.pack("<H", crc_xmodem(body))
    return b"\xab\xcd" + struct.pack("<H", len(body)) + k10.xor(payload) + b"\xdc\xba"


class Link(k10.Link):
    ALLOWED = frozenset({SESSION, INFO, ERASE, WRITE, VALIDATE, READ})

    def request(self, command, data):
        if command not in self.ALLOWED:
            raise InstallError(f"refusing to send command 0x{command:04X}")
        frame = encode_frame(struct.pack("<HH", command, len(data)) + data)
        k10.os.write(self.fd, frame)
        return self.receive(SESSION_REPLY if command == SESSION else command + 1)


def parse_app(blob):
    """Split a .app file into name, header, assets and code."""
    if len(blob) < HEADER.size:
        raise InstallError("too short for an app")
    fields = HEADER.unpack_from(blob)
    magic, version, code_size, flags = fields[0], fields[1], fields[4], fields[7]
    name, asset_size = fields[8], fields[12]
    if magic != MAGIC or version != 1 or not flags & COMMITTED:
        raise InstallError("not an app file")
    if not (2 <= code_size <= CODE_MAX and asset_size <= ASSET_MAX
            and len(blob) == HEADER.size + asset_size + code_size):
        raise InstallError("app sizes do not match the file")
    assets = blob[HEADER.size:HEADER.size + asset_size]
    code = blob[HEADER.size + asset_size:]
    return name.split(b"\0")[0].decode("ascii", "replace"), blob[:HEADER.size], assets, code


def check(reply, slot, action):
    if len(reply) < 2 or reply[0] != slot:
        raise InstallError(f"{action}: unexpected reply for slot {slot}")
    if reply[1]:
        reason = ERRORS[reply[1]] if reply[1] < len(ERRORS) else reply[1]
        raise InstallError(f"{action}: slot {slot} refused ({reason})")


def scan(link):
    """Per slot: the app name, "" for a blank slot, None for unknown content."""
    names = []
    for slot in range(SLOTS):
        reply = link.request(INFO, bytes([slot]))
        header = reply[2:2 + HEADER.size]
        if len(header) != HEADER.size or reply[0] != slot:
            raise InstallError(f"unexpected slot info for slot {slot}")
        if header[:4] == MAGIC:
            names.append(HEADER.unpack(header)[8].split(b"\0")[0].decode("ascii", "replace"))
        else:
            names.append("" if header == b"\xff" * HEADER.size else None)
    return names


def plan(names, apps):
    """Give every app the slot of its name, else the first blank one."""
    taken = {}
    for name, *_ in apps:
        if name in taken:
            raise InstallError(f"{name} is listed twice")
        free = (s for s, n in enumerate(names) if n == "" and s not in taken.values())
        slot = names.index(name) if name in names else next(free, None)
        if slot is None:
            raise InstallError("no free app slot")
        taken[name] = slot
    return [taken[name] for name, *_ in apps]


def write(link, session, slot, offset, data):
    for start in range(0, len(data), CHUNK):
        part = data[start:start + CHUNK]
        args = struct.pack("<BBIHI", slot, 0, offset + start, len(part), session)
        check(link.request(WRITE, args + part), slot, "write")


def verify(link, session, slot, offset, data):
    for start in range(0, len(data), CHUNK):
        part = data[start:start + CHUNK]
        args = struct.pack("<BBIHI", slot, 0, offset + start, len(part), session)
        reply = link.request(READ, args)
        check(reply, slot, "read")
        if reply[8:] != part:
            raise InstallError(f"read back differs in slot {slot} at 0x{offset + start:04X}")


def install(link, session, slot, app):
    _, header, assets, code = app
    check(link.request(ERASE, struct.pack("<BBI", slot, 0, session)), slot, "erase")
    # The header goes last: until then the slot does not count as an app
    parts = ((CODE_OFFSET, code), (ASSET_OFFSET, assets), (0, header))
    for offset, data in parts:
        write(link, session, slot, offset, data)
    for offset, data in parts:
        verify(link, session, slot, offset, data)
    check(link.request(VALIDATE, bytes([slot])), slot, "validate")


def run(link, apps, ask=input, say=print):
    session = int(time.time()) & 0xFFFFFFFF   # the radio also sets its clock from it
    reply = link.request(SESSION, struct.pack("<I", session))
    say(f"Radio firmware: {reply[:16].split(bytes(1))[0].decode('ascii', 'replace')}")
    names = scan(link)
    say(f"Installed apps: {', '.join(n for n in names if n) or 'none'}")
    if not apps:
        return
    slots = plan(names, apps)
    for (name, *_), slot in zip(apps, slots):
        say(f"  {name:16} -> slot {slot} ({'update' if names[slot] else 'new'})")
    expected = f"INSTALL {len(apps)}"
    if ask(f"This writes to the external flash. Type '{expected}' to continue: ") != expected:
        raise InstallError("not confirmed, nothing written")
    for app, slot in zip(apps, slots):
        install(link, session, slot, app)
        say(f"  {app[0]}: written and verified")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", required=True, help="serial port of the radio")
    parser.add_argument("apps", nargs="*", type=Path, help=".app files to install")
    args = parser.parse_args()
    try:
        apps = [parse_app(path.read_bytes()) for path in args.apps]
        link = Link(args.port, drop_modem_lines=False)
        try:
            run(link, apps)
        finally:
            link.close()
    except (InstallError, k10.BackupError, OSError) as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
