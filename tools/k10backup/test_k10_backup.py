"""Offline tests against a simulated radio on a pseudo terminal.

Run: python3 -m unittest discover -s tools/k10backup -v
Wire vectors are taken from guanzi008/uv-k10pro-web tests/protocol.test.mjs (MIT).
"""
import builtins
import contextlib
import io
import os
import pty
import struct
import tempfile
import threading
import tty
import unittest
from pathlib import Path
from unittest import mock

import k10_backup as k

END = k.CALIBRATION_ADDRESS + 0x1000  # small image keeps the tests fast


def response(command, payload, checksum=0xFFFF):
    body = struct.pack("<HH", command, len(payload)) + payload
    data = k.xor(body + struct.pack("<H", checksum))
    return b"\xab\xcd" + struct.pack("<H", len(body)) + data + b"\xdc\xba"


class FakeRadio:
    def __init__(self, image, **faults):
        self.image, self.faults = bytearray(image), faults
        self.commands, self.reads = [], 0
        self.master, self.slave = pty.openpty()
        tty.setraw(self.slave)
        self.path = os.ttyname(self.slave)
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._serve, daemon=True)
        self.thread.start()

    def _serve(self):
        buffer = bytearray()
        while not self.stop.is_set():
            if not k.select.select([self.master], [], [], 0.02)[0]:
                continue
            buffer += os.read(self.master, 4096)
            while len(buffer) >= 4 and len(buffer) >= struct.unpack_from("<H", buffer, 2)[0] + 8:
                size = struct.unpack_from("<H", buffer, 2)[0] + 8
                frame, buffer = bytes(buffer[:size]), buffer[size:]
                self._handle(k.xor(frame[4:-2]))

    def _handle(self, data):
        body, crc = data[:-2], struct.unpack("<H", data[-2:])[0]
        assert crc == k.crc16_x25(body), "bad request CRC"
        command = struct.unpack_from("<H", body)[0]
        self.commands.append(command)
        if command == k.HELLO:
            self.session = body[4:8]
            payload = (b"8.02.16\0".ljust(16, b"\0") +
                       bytes([self.faults.get("password", 0), 0, 0, 0]) + bytes(self.faults.get("tail", 32)))
            os.write(self.master, b"noise" + response(k.HELLO_REPLY, payload))
            return
        address, count = struct.unpack_from("<IH", body, 4)
        assert body[12:16] == self.session, "wrong session"
        self.reads += 1
        if self.reads == self.faults.get("silent_at"):
            return
        if self.reads == self.faults.get("change_at"):
            self.image[address] ^= 0xFF
        if self.reads == self.faults.get("wrong_address_at"):
            address += 1
        chunk = bytes(self.image[address:address + count])
        os.write(self.master, response(k.READ_REPLY,
                                       struct.pack("<IHH", address, count, 0) + chunk))

    def close(self):
        self.stop.set()
        self.thread.join()
        os.close(self.master)
        os.close(self.slave)


class ProtocolTest(unittest.TestCase):
    def test_request_wire_vectors(self):
        self.assertEqual(k.encode_frame(k.read_body(0x12345678, 0x12100, 4)).hex(),
                         "abcd1000d56e18e62eb00c402535d5406b55dd9213e2dcba")
        self.assertEqual(k.encode_frame(k.hello_body(0x12345678, 1700000000)).hex(),
                         "abcd1c00aa6e10e656c7395221c486251303e980166c14e62e910d402135d5400162dcba")

    def test_response_wire_vector(self):
        buffer = bytearray.fromhex("abcd0800d06e10e62e810d40decadcba")
        self.assertEqual(k.take_frame(buffer).hex(), "c602040000100000")

    def test_partial_and_corrupt_frames(self):
        frame = response(k.READ_REPLY, bytes(12))
        for cut in range(len(frame)):
            self.assertIsNone(k.take_frame(bytearray(frame[:cut])))
        with self.assertRaises(k.BackupError):
            k.take_frame(bytearray(frame[:-1] + b"\0"))
        with self.assertRaises(k.BackupError):
            k.take_frame(bytearray(response(k.READ_REPLY, bytes(12), checksum=0x1234)))

    def test_read_range_is_enforced(self):
        k.read_body(1, k.READ_LIMIT - 128, 128)
        for address, count in ((k.READ_LIMIT - 127, 128), (k.READ_LIMIT, 1), (0, 129), (0, 0), (-1, 4)):
            with self.assertRaises(k.BackupError):
                k.read_body(1, address, count)

    def test_dangerous_commands_cannot_be_sent(self):
        link = object.__new__(k.Link)  # no port: the check must fire before any I/O
        for command in (0x02BE, 0x02C1, 0x02C5, 0x02D8, 0x05DD):
            with self.assertRaisesRegex(k.BackupError, "refusing to send"):
                link.send(struct.pack("<HH", command, 0))


class BackupTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.directory = Path(self.temp.name) / "unit" / "run"
        self.image = bytes(range(256)) * (END // 256)

    def run_against(self, image=None, **faults):
        radio = FakeRadio(self.image if image is None else image, **faults)
        self.addCleanup(radio.close)
        link = k.Link(radio.path, timeout=0.5)
        self.addCleanup(link.close)
        with contextlib.redirect_stdout(io.StringIO()):
            k.run_backup(link, self.directory, end=END)
        return radio

    def test_successful_backup(self):
        radio = self.run_against()
        for name in ("flash_pass1.bin", "flash_pass2.bin"):
            self.assertEqual((self.directory / name).read_bytes(), self.image)
        calibration = (self.directory / "calibration_0x020000_512.bin").read_bytes()
        self.assertEqual(calibration, self.image[0x20000:0x20200])
        self.assertIn('"passes_identical": true', (self.directory / "report.json").read_text())
        self.assertEqual(set(radio.commands), {k.HELLO, k.READ})
        self.assertEqual(radio.commands.count(k.HELLO), 1)

    def test_password_stops_before_reading(self):
        with self.assertRaisesRegex(k.BackupError, "password"):
            self.run_against(password=1)
        self.assertFalse(self.directory.exists())

    def test_blocked_reads_are_detected(self):
        with self.assertRaisesRegex(k.BackupError, "uniform"):
            self.run_against(image=bytes(END))

    def test_silence_is_not_retried(self):
        radio = None
        with self.assertRaisesRegex(k.BackupError, "no reply"):
            radio = FakeRadio(self.image, silent_at=3)
            self.addCleanup(radio.close)
            link = k.Link(radio.path, timeout=0.2)
            self.addCleanup(link.close)
            with contextlib.redirect_stdout(io.StringIO()):
                k.run_backup(link, self.directory, end=END)
        self.assertEqual(radio.reads, 3)

    def test_mismatching_reply_address(self):
        with self.assertRaisesRegex(k.BackupError, "does not match"):
            self.run_against(wrong_address_at=2)

    def test_difference_between_passes(self):
        with self.assertRaisesRegex(k.BackupError, "NOT verified"):
            self.run_against(change_at=END // k.CHUNK + 1)
        self.assertFalse((self.directory / "calibration_0x020000_512.bin").exists())

    def test_wrong_confirmation_opens_nothing(self):
        with mock.patch.object(builtins, "input", return_value="read"), \
                mock.patch.object(k, "Link") as link, \
                contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(k.main(["--port", "/dev/null"]), 1)
        link.assert_not_called()


class FullReadTest(unittest.TestCase):
    def test_long_read_renews_the_session(self):
        sent = []

        class Link:
            def send(self, body): sent.append(body)
            def receive(self, command):
                if command == k.HELLO_REPLY:
                    return b"x".ljust(36, b"\0")
                address, count = struct.unpack_from("<IH", sent[-1], 4)
                return struct.pack("<IHH", address, count, 0) + bytes(count)

        with mock.patch.object(k, "KEEPALIVE_S", 0):
            self.assertEqual(len(k.read_flash(Link(), 1, 256, "t")), 256)
        self.assertEqual([struct.unpack_from("<H", b)[0] for b in sent],
                         [k.HELLO, k.READ, k.HELLO, k.READ])

    def test_hello_layouts(self):
        for size, ok in ((36, True), (52, True), (40, False)):
            class Link:
                def send(self, body): pass
                def receive(self, command, size=size): return b"x".ljust(size, b"\0")
            if ok:
                self.assertEqual(k.hello(Link(), 1)["firmware"], "x")
            else:
                with self.assertRaises(k.BackupError):
                    k.hello(Link(), 1)

    def test_full_limit_only_on_request(self):
        with self.assertRaises(k.BackupError):
            k.read_body(1, k.READ_LIMIT, 128)
        k.read_body(1, k.FULL_LIMIT - 128, 128, k.FULL_LIMIT)
        with self.assertRaises(k.BackupError):
            k.read_body(1, k.FULL_LIMIT - 127, 128, k.FULL_LIMIT)


if __name__ == "__main__":
    unittest.main()
