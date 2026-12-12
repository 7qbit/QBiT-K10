import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

import check_image as c

GUARD_DIR = Path(__file__).resolve().parents[2] / "App"


def image(stack=0x20004000, reset=0x08002101, size=1024):
    return struct.pack("<II", stack, reset) + bytes(size - 8)


class VectorTest(unittest.TestCase):
    def test_valid(self):
        c.check_vectors(image())

    def test_rejected(self):
        for bad in (image(stack=0x20004004), image(stack=0x10000000), image(reset=0x08002100),
                    image(reset=0x08000101), image(reset=0x08002901),  # K1-style base
                    image(size=c.APP_SIZE + 4), b"\0" * 4):
            with self.assertRaises(c.ImageError):
                c.check_vectors(bad)

    def test_manifest_reports_transmit_state_and_target(self):
        with tempfile.TemporaryDirectory() as temp:
            build = Path(temp)
            (build / "QBiT-K10-test.bin").write_bytes(image())
            cache = build / "CMakeCache.txt"
            cache.write_text("ENABLE_K10:BOOL=TRUE\nENABLE_K10_TX:BOOL=FALSE\n")
            self.assertFalse(c.make_manifest(build)[1]["transmit_enabled"])
            cache.write_text("ENABLE_K10:BOOL=FALSE\n")
            with self.assertRaisesRegex(c.ImageError, "wrong target"):
                c.make_manifest(build)


@unittest.skipUnless(shutil.which("cc"), "no host C compiler")
class TxGuardTest(unittest.TestCase):
    def test_transmit_bits_are_cleared_and_others_kept(self):
        program = r'''
#include <assert.h>
#include "driver/k10_tx_guard.h"
int main(void) {
    for (unsigned v = 0; v <= 0xFFFF; v++) {
        assert(K10_BlockTxBits(0x30, v) == (v & ~0x0008u));
        assert(K10_BlockTxBits(0x33, v) == (v & ~0x0020u));
        assert(K10_BlockTxBits(0x36, v) == (v & 0x007Fu));
        assert(K10_BlockTxBits(0x47, v) == v);
    }
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as temp:
            source, binary = Path(temp, "t.c"), Path(temp, "t")
            source.write_text(program)
            subprocess.run(["cc", "-Wall", "-Werror", "-I", str(GUARD_DIR), str(source),
                            "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    unittest.main()
