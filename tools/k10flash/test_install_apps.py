import struct
import unittest

import install_apps as tool


def make_app(name, code=b"\x70\x47" * 100, assets=b"abc"):
    header = tool.HEADER.pack(tool.MAGIC, 1, 2, 3, len(code), 0, 0, tool.COMMITTED,
                              name.encode(), b"1.0", 0x20000280, 0, len(assets), 0)
    return header + assets + code


class FakeRadio:
    """The firmware's side of the app slot commands, over a RAM flash."""

    def __init__(self):
        self.slots = [bytearray(b"\xff" * 0x2000) for _ in range(tool.SLOTS)]
        self.session = None
        self.writes = 0

    def request(self, command, data):
        if command == tool.SESSION:
            self.session = struct.unpack("<I", data)[0]
            return b"test".ljust(16, b"\0")
        slot = data[0]
        flash = self.slots[slot]
        if command == tool.INFO:
            return bytes([slot, 0]) + flash[:64]
        if command == tool.VALIDATE:
            return bytes([slot, 0])
        if command == tool.ERASE:
            self.writes += 1
            flash[:] = b"\xff" * 0x2000
            return bytes([slot, 0 if struct.unpack_from("<I", data, 2)[0] == self.session else 8])
        _, _, offset, length, session = struct.unpack_from("<BBIHI", data)
        assert session == self.session
        if command == tool.WRITE:
            self.writes += 1
            flash[offset:offset + length] = data[12:12 + length]
            return bytes([slot, 0])
        return struct.pack("<BBHI", slot, 0, length, offset) + flash[offset:offset + length]


def run(radio, apps, answer):
    tool.run(radio, [tool.parse_app(a) for a in apps], ask=lambda _: answer, say=lambda _: None)


class InstallTest(unittest.TestCase):
    def test_installs_into_free_slots_and_updates_in_place(self):
        radio = FakeRadio()
        radio.slots[0][:4] = b"junk"                       # unknown content stays
        run(radio, [make_app("SW Radio"), make_app("Beacon")], "INSTALL 2")
        self.assertEqual(radio.slots[0][:4], b"junk")
        self.assertEqual(radio.slots[1][:64], make_app("SW Radio")[:64])
        self.assertEqual(radio.slots[1][0x100:0x103], b"abc")
        self.assertEqual(radio.slots[2][0x1000:0x10C8], b"\x70\x47" * 100)

        run(radio, [make_app("Beacon", code=b"\x00\xbf" * 8)], "INSTALL 1")
        self.assertEqual(radio.slots[2][0x1000:0x1010], b"\x00\xbf" * 8)
        self.assertEqual(radio.slots[3][:4], b"\xff" * 4)

    def test_nothing_is_written_without_confirmation(self):
        radio = FakeRadio()
        with self.assertRaises(tool.InstallError):
            run(radio, [make_app("SW Radio")], "yes")
        self.assertEqual(radio.writes, 0)

    def test_rejects_broken_files(self):
        for blob in (b"", make_app("X")[:-1], b"XXXX" + make_app("X")[4:]):
            with self.assertRaises(tool.InstallError):
                tool.parse_app(blob)

    def test_frame(self):
        self.assertEqual(tool.crc_xmodem(b"123456789"), 0x31C3)
        frame = tool.encode_frame(b"\x14\x05\x04\x00abcd")
        self.assertEqual((frame[:4], frame[-2:]), (b"\xab\xcd\x08\x00", b"\xdc\xba"))


if __name__ == "__main__":
    unittest.main()
