"""Offline tests with a simulated bootloader on a pseudo terminal."""
import contextlib
import io
import json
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
import k10_bootloader_listen as listener


def beacon(version=b"8.01.10", obfuscate=True):
    body = struct.pack("<HH16s16s", 0x02C0, 32, bytes(range(16)), version)
    data = body + b"\xff\xff"
    return b"\xab\xcd" + struct.pack("<H", len(body)) + (k.xor(data) if obfuscate else data) + b"\xdc\xba"


class ParseTest(unittest.TestCase):
    def test_both_encodings_and_junk(self):
        for obfuscate, encoding in ((True, "xor"), (False, "plain")):
            found = listener.find_beacons(b"8.01.10\0junk\xab\xcd" + beacon(obfuscate=obfuscate) * 2)
            self.assertEqual(len(found), 2)
            info = listener.describe(*found[0])
            self.assertEqual((info["bootloader_version"], info["encoding"]), ("8.01.10", encoding))

    def test_truncated_or_other_frames_are_ignored(self):
        self.assertEqual(listener.find_beacons(beacon()[:-1]), [])
        self.assertEqual(listener.find_beacons(b"\xab\xcd\x24\x00" + bytes(38) + b"\xdc\xba"), [])


class ListenTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.master, slave = pty.openpty()
        tty.setraw(slave)
        self.path = os.ttyname(slave)
        self.addCleanup(os.close, self.master)
        self.addCleanup(os.close, slave)

    def run_main(self, payload):
        stop = threading.Event()

        def radio():
            while not stop.wait(0.05):
                os.write(self.master, payload)

        thread = threading.Thread(target=radio, daemon=True)
        if payload:
            thread.start()
        try:
            with mock.patch.object(listener, "REPO_ROOT", self.root), \
                    contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                return listener.main(["--port", self.path, "--seconds", "1"])
        finally:
            stop.set()
            if payload:
                thread.join()

    def report(self):
        return json.loads(next(self.root.glob("backups/k10pro-01/*/report.json")).read_text())

    def test_reads_version_without_sending(self):
        self.assertEqual(self.run_main(beacon()), 0)
        self.assertEqual(self.report()["bootloader_version"], "8.01.10")
        os.set_blocking(self.master, False)
        with self.assertRaises(BlockingIOError):  # the tool wrote nothing back
            os.read(self.master, 1)

    def test_unknown_data_is_kept_and_reported_inconclusive(self):
        self.assertEqual(self.run_main(b"something else"), 2)
        self.assertEqual(self.report()["beacons"], 0)

    def test_silence_creates_nothing(self):
        self.assertEqual(self.run_main(b""), 2)
        self.assertFalse((self.root / "backups").exists())

    def test_descriptor_is_read_only(self):
        fd = listener.open_read_only(self.path)
        self.addCleanup(os.close, fd)
        with self.assertRaises(OSError):
            os.write(fd, b"x")


if __name__ == "__main__":
    unittest.main()
