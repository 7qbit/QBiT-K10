#!/usr/bin/env python3
"""Validate a raw K10 Pro build and write the manifest the flasher requires.

    python3 tools/k10flash/check_image.py build/K10Test
"""
import hashlib
import json
import struct
import sys
from pathlib import Path

APP_BASE, APP_SIZE = 0x08002000, 0x1E000
SRAM_BASE, SRAM_END = 0x20000000, 0x20004000
TARGET = "uv-k10pro"


class ImageError(Exception):
    pass


def check_vectors(image):
    if not 8 <= len(image) <= APP_SIZE:
        raise ImageError(f"size {len(image)} does not fit the {APP_SIZE} byte application area")
    stack, reset = struct.unpack_from("<II", image)
    if not (SRAM_BASE < stack <= SRAM_END and stack % 4 == 0):
        raise ImageError(f"initial stack pointer 0x{stack:08X} is not in SRAM")
    if not reset & 1:
        raise ImageError("reset vector has no Thumb bit")
    # An image linked for another base (K1: 0x08002800) or one that overlaps the
    # bootloader fails here or in the linker-script check of the build directory.
    if not APP_BASE <= reset - 1 < APP_BASE + len(image):
        raise ImageError(f"reset vector 0x{reset:08X} points outside the image")
    return stack, reset


def cache_options(cache_text):
    options = {}
    for line in cache_text.splitlines():
        if ":" in line and "=" in line and not line.startswith(("#", "/")):
            key, value = line.split("=", 1)
            options[key.split(":", 1)[0]] = value
    return options


def make_manifest(build_dir):
    images = sorted(build_dir.glob("QBiT-K10*.bin"))
    images = [p for p in images if not p.name.endswith((".image.bin", ".assets.bin", ".packed.bin"))]
    if len(images) != 1:
        raise ImageError(f"expected exactly one K10 image in {build_dir}, found {len(images)}")
    options = cache_options((build_dir / "CMakeCache.txt").read_text())
    if options.get("ENABLE_K10", "").upper() not in ("TRUE", "ON", "1"):
        raise ImageError("build does not have ENABLE_K10; wrong target")
    image = images[0].read_bytes()
    stack, reset = check_vectors(image)
    tx = options.get("ENABLE_K10_TX", "").upper() in ("TRUE", "ON", "1")
    return images[0], {
        "target": TARGET, "file": images[0].name, "size": len(image),
        "sha256": hashlib.sha256(image).hexdigest(),
        "stack_pointer": f"0x{stack:08X}", "reset_vector": f"0x{reset:08X}",
        "transmit_enabled": tx,
    }


def main(argv):
    if len(argv) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        image, manifest = make_manifest(Path(argv[0]))
    except (ImageError, OSError) as error:
        print(f"REJECTED: {error}", file=sys.stderr)
        return 1
    path = image.with_suffix(".manifest.json")
    path.write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
