"""Builds a MegaTexture index (.mtd) fixture for the mtdinfo tests.

The layout is what read_mega_texture reads
(openglyph/src/assets/io/mega_texture.cpp), all integers little-endian:

    uint32  texture count
    for each texture: 64 bytes name (NUL padded) + uint32 x + uint32 y
                      + uint32 width + uint32 height + uint8 bool

The trailing bool is read but discarded by the parser, so any value works.
"""

import struct
from pathlib import Path

RECORD_SIZE = 64 + 4 * 4 + 1  # name + x,y,width,height + bool

# (name, x, y, width, height) tuples, in the order they are written to the file.
TEXTURES = [
    ("SHIP_A", 0, 0, 64, 64),
    ("icon_02", 64, 0, 32, 32),
    ("SHIP_A", 100, 100, 8, 8),  # duplicate name: add_texture ignores it
    ("A", 1, 2, 3, 4),
]

# One texture whose name uses all 64 bytes of the name field, with no NUL terminator.
TEXTURES_64 = [("X" * 64, 0, 0, 4096, 4096)]

# Two entries whose names differ only by case: add_texture treats them as the same name.
CASE_VARIANTS = [("Ship", 1, 2, 3, 4), ("SHIP", 5, 6, 7, 8)]

EMPTY = []


def record_bytes(name, x, y, w, h):
    encoded = name.encode("ascii")
    if len(encoded) > 64:
        raise ValueError(f"name too long: {name}")
    return encoded.ljust(64, b"\x00") + struct.pack("<IIII", x, y, w, h) + b"\x01"


def write(path, textures=TEXTURES):
    """Writes an .mtd index to `path`; textures are written in list order."""
    data = struct.pack("<I", len(textures))
    for texture in textures:
        data += record_bytes(*texture)
    Path(path).write_bytes(data)


def write_truncated(path, keep):
    """Writes write()'s bytes for TEXTURES, truncated to `keep` bytes."""
    full = struct.pack("<I", len(TEXTURES))
    for texture in TEXTURES:
        full += record_bytes(*texture)
    Path(path).write_bytes(full[:keep])


if __name__ == "__main__":
    import sys

    write(sys.argv[1], TEXTURES)
