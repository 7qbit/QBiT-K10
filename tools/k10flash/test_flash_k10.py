"""Offline tests against a simulated bootloader (behaviour as replayed for 8.01.10)."""
import builtins
import contextlib
import hashlib
import io
import json
import os
import pty
import select
import struct
import tempfile
import threading
import tty
import unittest
from pathlib import Path
from unittest import mock

import flash_k10 as f
from k10_backup import crc16_x25, xor

UID = bytes(range(16))


def frame(body):
    data = xor(body + b"\xff\xff")
    return b"\xab\xcd" + struct.pack("<H", len(body)) + data + b"\xdc\xba"


class FakeBootloader:
    def __init__(self, series=b"8.02", silent_at=None, uid=UID, delay=0.0):
        self.delay = delay
        self.series, self.silent_at, self.uid = series, silent_at, uid
        self.flash, self.commands, self.admitted = bytearray(b"OLD" * 1000), [], False
        self.master, self.slave = pty.openpty()
        tty.setraw(self.slave)
        self.path = os.ttyname(self.slave)
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._serve, daemon=True)
        self.thread.start()

    def _serve(self):
        buffer = bytearray()
        self.talking = True
        self.stop.wait(self.delay)  # radio not yet in bootloader mode
        while not self.stop.is_set():
            if self.talking:
                body = struct.pack("<HH16s16s", 0x02C0, 32, self.uid, b"8.02.05")
                os.write(self.master, frame(body))
            if not select.select([self.master], [], [], 0.02)[0]:
                continue
            buffer += os.read(self.master, 4096)
            while len(buffer) >= 4 and len(buffer) >= struct.unpack_from("<H", buffer, 2)[0] + 8:
                size = struct.unpack_from("<H", buffer, 2)[0] + 8
                packet, buffer = bytes(buffer[:size]), buffer[size:]
                self._handle(xor(packet[4:-2]))

    def _handle(self, data):
        body = data[:-2]
        assert struct.unpack("<H", data[-2:])[0] == crc16_x25(body), "bad request CRC"
        command = struct.unpack_from("<H", body)[0]
        self.commands.append(command)
        if command == 0x02D8:
            self.admitted = body[4:8] == self.series
            return
        assert command == 0x02C1 and len(body) == 272
        cookie, index, total, _ = struct.unpack_from("<IHHI", body, 4)
        self.talking = False  # beacons stop once programming starts
        if index == self.silent_at:
            return
        status = 0 if self.admitted else 1
        if status == 0:
            if index == 0:
                self.flash = bytearray(b"\xff" * f.APP_SIZE)
            self.flash[index * 256:(index + 1) * 256] = body[16:272]
        os.write(self.master, frame(struct.pack("<HHIHB3x", 0x02C2, 8, cookie, index, status)))

    def close(self):
        self.stop.set()
        self.thread.join()
        os.close(self.master)
        os.close(self.slave)


def own_image(size=5000):
    return struct.pack("<II", 0x20004000, 0x08002101) + bytes(i % 251 for i in range(size - 8))


class Base(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.image = self.root / "QBiT-K10-test.bin"
        self.image.write_bytes(own_image())
        self.manifest(transmit_enabled=False)
        unit = self.root / "backups" / "k10pro-01"
        (unit / "run").mkdir(parents=True)
        (unit / "run" / "calibration_0x020000_512.bin").write_bytes(b"cal")
        (unit / "run" / "SHA256SUMS").write_text(
            f"{hashlib.sha256(b'cal').hexdigest()}  calibration_0x020000_512.bin\n")
        (unit / "bootloader_1").mkdir()
        (unit / "bootloader_1" / "report.json").write_text(json.dumps(
            {"device_id_hex": UID.hex(), "bootloader_version": "8.02.05",
             "all_beacons_identical": True}))

    def manifest(self, **changes):
        data = self.image.read_bytes()
        manifest = {"target": "uv-k10pro", "sha256": hashlib.sha256(data).hexdigest()}
        self.image.with_suffix(".manifest.json").write_text(json.dumps(manifest | changes))

    def flash(self, answer=None, **options):
        radio = FakeBootloader(**options)
        self.addCleanup(radio.close)
        phrase = "FLASH " + hashlib.sha256(self.image.read_bytes()).hexdigest()[:8]
        out, err = io.StringIO(), io.StringIO()
        with mock.patch.object(f, "REPO_ROOT", self.root), \
                mock.patch.object(builtins, "input", return_value=answer or phrase), \
                contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = f.main([str(self.image), "--port", radio.path])
        return radio, code, err.getvalue()


class FlashTest(Base):
    def test_complete_flash(self):
        radio, code, error = self.flash()
        self.assertEqual(code, 0, error)
        self.assertEqual(bytes(radio.flash[:5000]), own_image())
        self.assertEqual(set(radio.flash[5000:]), {0xFF})
        self.assertEqual(set(radio.commands), {0x02D8, 0x02C1})

    def test_waits_until_the_bootloader_appears(self):
        radio, code, error = self.flash(delay=1.5)
        self.assertEqual(code, 0, error)

    def test_wrong_confirmation_sends_nothing(self):
        radio, code, _ = self.flash(answer="yes")
        self.assertEqual((code, radio.commands), (1, []))

    def test_refused_version_erases_nothing(self):
        radio, code, error = self.flash(series=b"9.99")
        self.assertEqual(code, 2)
        self.assertIn("nothing was erased", error)
        self.assertEqual(bytes(radio.flash[:3]), b"OLD")
        self.assertEqual(radio.commands.count(0x02C1), 1)

    def test_other_radio_is_refused(self):
        radio, code, error = self.flash(uid=bytes(16))
        self.assertEqual((code, radio.commands), (2, []))
        self.assertIn("not the radio", error)

    def test_missing_ack_is_not_retried(self):
        with mock.patch.object(f.program, "__defaults__", (0.5, 0.3)):
            radio, code, error = self.flash(silent_at=2)
        self.assertEqual(code, 2)
        self.assertIn("Not retrying", error)
        self.assertEqual(radio.commands.count(0x02C1), 3)


class WireTest(unittest.TestCase):
    def test_packets_match_the_web_flasher_used_on_hardware(self):
        self.assertEqual(f.connect_body("8.02.05").hex(), "d8020400" + b"8.02".hex())
        body = f.program_body(0x11223344, 1, 465, bytes(range(256)))
        self.assertEqual(body[:16].hex(), "c1020c0144332211" "0100d10100000000")
        self.assertEqual(body[16:], bytes(range(256)))


class GateTest(Base):
    def test_transmit_build_needs_flag(self):
        self.manifest(transmit_enabled=True)
        with self.assertRaisesRegex(f.FlashError, "can transmit"):
            f.load_image(self.image)
        f.load_image(self.image, allow_tx=True)

    def test_changed_or_unknown_images_are_refused(self):
        self.manifest(transmit_enabled=False, target="uv-k1")
        with self.assertRaisesRegex(f.FlashError, "another target"):
            f.load_image(self.image)
        self.manifest(transmit_enabled=False)
        self.image.write_bytes(own_image(5004))
        with self.assertRaisesRegex(f.FlashError, "does not match"):
            f.load_image(self.image)
        self.image.with_suffix(".manifest.json").unlink()
        with self.assertRaisesRegex(f.FlashError, "unknown image"):
            f.load_image(self.image)

    def test_backup_is_required_and_verified(self):
        unit = self.root / "backups" / "k10pro-01"
        (unit / "run" / "calibration_0x020000_512.bin").write_bytes(b"bad")
        with self.assertRaisesRegex(f.FlashError, "corrupt"):
            f.check_backups(unit)
        with self.assertRaisesRegex(f.FlashError, "no verified"):
            f.check_backups(self.root / "nothing")

    def test_forbidden_commands(self):
        for command in (0x02BE, 0x02C5, 0x05DD):
            with self.assertRaisesRegex(f.FlashError, "refusing"):
                f.Bootloader(None).send(struct.pack("<HH", command, 0))


if __name__ == "__main__":
    unittest.main()
