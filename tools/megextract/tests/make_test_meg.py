"""Builds a MegaFile (.meg) archive fixture for the megextract tests.

The archive layout is defined by MegaFile::extract_metadata
(openglyph/src/io/meg_file.cpp), read in this order, all integers little-endian:

    uint32  name count
    uint32  info count
    for each name:  uint16 length + name bytes
    for each entry: uint32 crc32, file_index, file_size, file_offset, file_name_index
    payload blobs at absolute file_offset

The reader verifies that the entries are sorted ascending by crc32. file_index is
never read, so any value works. khepri's CRC32 is standard reflected CRC-32, so
zlib.crc32 produces matching values.
"""

import struct
import zlib
from pathlib import Path

SHIP_A = b"\x01\x02\x03\x04" * 4  # 16 bytes
SHIP_B = b"\xff" * 8
UNITS = b'<units><unit name="x"/></units>'
README = b"hello\n"
EMPTY = b""
ESCAPE = b"nope"

# (stored name, content). Uppercase names with '\' separators, as archives store them.
ENTRIES = [
    ("DATA\\ART\\SHIP.TGA", SHIP_A),
    ("DATA\\XML\\UNITS.XML", UNITS),
    ("README.TXT", README),
    ("DATA\\ART\\EMPTY.BIN", EMPTY),
    ("DATA\\ART\\SHIP.TGA", SHIP_B),  # duplicate name, sorts adjacent to the first
    ("..\\ESCAPE.TXT", ESCAPE),  # escapes the output directory
]

ENTRIES_CLEAN = [e for e in ENTRIES if e[0] != "..\\ESCAPE.TXT"]


def write(path, entries=ENTRIES):
    """Writes the archive built from `entries` to `path`."""
    header = 8  # two uint32s
    names = [e[0].encode("ascii") for e in entries]
    namesize = sum(2 + len(n) for n in names)  # uint16 length + bytes
    infosize = 20 * len(entries)  # 5 uint32s per entry
    offset = header + namesize + infosize  # first payload byte

    # Each info is (crc32, file_index, file_size, file_offset, file_name_index);
    # file_index and file_name_index are the entry's position in `entries`.
    infos = []
    for i, (name, content) in enumerate(entries):
        infos.append((zlib.crc32(name.encode("ascii")), i, len(content), offset, i))
        offset += len(content)

    # The reader requires entries sorted ascending by crc32. Python's sort is
    # stable, so duplicate names stay adjacent in their original order.
    infos.sort(key=lambda info: info[0])

    data = bytearray()
    data += struct.pack("<II", len(entries), len(entries))
    for name in names:
        data += struct.pack("<H", len(name)) + name
    for crc, file_index, size, file_offset, name_index in infos:
        data += struct.pack("<IIIII", crc, file_index, size, file_offset, name_index)
    # Payload blobs are laid out in entries order, so each info's file_offset
    # (assigned in entries order) is the absolute position of its blob.
    for _, content in entries:
        data += content

    Path(path).write_bytes(data)


def payload_start(entries):
    """The absolute offset of the first payload byte in the archive built from `entries`."""
    header = 8  # two uint32s
    namesize = sum(2 + len(e[0].encode("ascii")) for e in entries)
    return header + namesize + 20 * len(entries)


def write_truncated_payload(path, entries=ENTRIES_CLEAN, keep=0):
    """Writes the archive from `entries`, then drops all but `keep` payload bytes.

    The metadata stays intact, so `MegaFile`'s payload bounds check is what rejects the
    archive: the payload of the first entry that runs past the end of the file is truncated.
    """
    path = Path(path)
    write(path, entries)
    data = path.read_bytes()
    path.write_bytes(data[: payload_start(entries) + keep])
