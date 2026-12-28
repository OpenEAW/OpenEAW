"""Runs the megextract tool against generated MegaFile fixtures.

Usage: megextract_test.py --exe <path to megextract>
"""

import argparse
import os
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

from make_test_meg import (
    EMPTY,
    ENTRIES,
    ENTRIES_CLEAN,
    ESCAPE,
    README,
    SHIP_A,
    SHIP_B,
    UNITS,
    write,
    write_truncated_payload,
)

EXE = None  # the megextract executable, set by main() from --exe


def run(args, cwd=None):
    """Runs the megextract tool with the given arguments."""
    return subprocess.run([EXE, *args], capture_output=True, text=True, cwd=cwd)


def read(dir, rel):
    """Reads a file under `dir`, addressed with '/' separators."""
    return (dir / rel).read_bytes()


def write_fixture(tmp):
    """Writes the fixture archive into `tmp`, returning its path."""
    meg = tmp / "test.meg"
    write(meg, ENTRIES)
    return meg


def out_path_str(out, name):
    """The path the tool prints for entry `name` on this platform.

    `std::filesystem::path::string()` joins `out_dir` and the normalized entry with
    the native separator and keeps the entry's own '/' separators, so plain
    `Path.__truediv__` normalization must not be applied.
    """
    return str(out) + os.sep + name.replace("\\", "/")


def crc_order(entries):
    """Returns the entries in archive index order.

    The archive stores entries sorted ascending by CRC32 of the stored name;
    Python's sort is stable, so duplicate names keep their order, exactly as
    `make_test_meg.write` lays them out.
    """
    return sorted(entries, key=lambda e: zlib.crc32(e[0].encode("ascii")))


def assert_empty(dir):
    """Asserts that no files were created under `dir`."""
    assert not dir.exists() or not any(dir.rglob("*")), f"output dir not empty: {dir}"


def test_extract_single_entry():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)
        out = tmp / "out"
        r = run(["-e", "DATA\\ART\\SHIP.TGA", "-o", str(out), str(meg)])
        assert r.returncode == 0, r.stderr
        # first index-order match wins: SHIP_A, not the duplicate SHIP_B
        assert read(out, "DATA/ART/SHIP.TGA") == SHIP_A
        # the extracted path is printed to stdout (one path per line)
        assert out_path_str(out, "DATA\\ART\\SHIP.TGA") in r.stdout, r.stdout


def test_single_entry_matches_any_case_and_separator():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)
        out = tmp / "out"
        r = run(["-e", "data/art/ship.tga", "-o", str(out), str(meg)])
        assert r.returncode == 0, r.stderr
        assert read(out, "DATA/ART/SHIP.TGA") == SHIP_A


def test_missing_entry_fails():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)
        out = tmp / "out"
        r = run(["-e", "NOPE.TXT", "-o", str(out), str(meg)])
        assert r.returncode == 1, r.stdout
        assert "NOPE.TXT" in r.stderr, r.stderr
        assert_empty(out)


def test_missing_archive_fails():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        missing = tmp / "nope.meg"
        out = tmp / "out"
        r = run(["-e", "README.TXT", "-o", str(out), str(missing)])
        assert r.returncode == 1, r.stdout
        assert_empty(out)


def test_output_dir_is_created():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)
        out = tmp / "out" / "nested" / "deep"
        r = run(["-e", "DATA\\ART\\SHIP.TGA", "-o", str(out), str(meg)])
        assert r.returncode == 0, r.stderr
        assert read(out, "DATA/ART/SHIP.TGA") == SHIP_A


def test_output_defaults_to_current_directory():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)
        r = run(["-e", "DATA\\ART\\SHIP.TGA", str(meg)], cwd=str(tmp))
        assert r.returncode == 0, r.stderr
        assert read(tmp, "DATA/ART/SHIP.TGA") == SHIP_A


def test_extract_all_recreates_tree():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = tmp / "test.meg"
        write(meg, ENTRIES_CLEAN)  # no escaping entry
        out = tmp / "out"
        r = run(["-o", str(out), str(meg)])
        assert r.returncode == 0, r.stderr

        # last entry wins the duplicated name; zero-length entry yields an empty file
        assert read(out, "DATA/ART/SHIP.TGA") == SHIP_B
        assert read(out, "DATA/XML/UNITS.XML") == UNITS
        assert read(out, "README.TXT") == README
        assert read(out, "DATA/ART/EMPTY.BIN") == EMPTY

        # exactly these four files exist under the output dir
        files = {p.relative_to(out).as_posix() for p in out.rglob("*") if p.is_file()}
        assert files == {"DATA/ART/SHIP.TGA", "DATA/ART/EMPTY.BIN",
                         "DATA/XML/UNITS.XML", "README.TXT"}, files

        # stdout is exactly the four output paths, one per line, in archive index order
        expected = [out_path_str(out, e[0]) for e in crc_order(ENTRIES_CLEAN)]
        assert r.stdout.splitlines() == expected, r.stdout


def test_extract_all_refuses_escaping_entry():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)  # full ENTRIES, including the escaping entry
        out = tmp / "out"
        # snapshot the set of files under the test's own temp dir before the run;
        # snapshotting the system temp dir (tmp.parent) fails spuriously in CI,
        # because other processes write there.
        files_before = {p for p in tmp.rglob("*") if p.is_file()}
        r = run(["-o", str(out), str(meg)])
        assert r.returncode == 1, r.stdout
        assert "..\\ESCAPE.TXT" in r.stderr, r.stderr
        # the whole archive is refused atomically: nothing was written
        assert_empty(out)
        assert not (tmp / "ESCAPE.TXT").exists()
        gained = {p for p in tmp.rglob("*") if p.is_file()} - files_before
        assert not gained, f"temp dir gained files: {gained}"


def test_extract_all_overwrites_existing_output():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = tmp / "test.meg"
        write(meg, ENTRIES_CLEAN)
        out = tmp / "out"
        ship = out / "DATA" / "ART" / "SHIP.TGA"
        ship.parent.mkdir(parents=True)
        ship.write_bytes(b"junk")
        r = run(["-o", str(out), str(meg)])
        assert r.returncode == 0, r.stderr
        assert read(out, "DATA/ART/SHIP.TGA") == SHIP_B


def test_corrupt_archive_fails_before_writing():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = write_fixture(tmp)  # full fixture
        data = meg.read_bytes()
        meg.write_bytes(data[: len(data) // 2])  # truncate to half its size
        out = tmp / "out"
        r = run(["-o", str(out), str(meg)])
        assert r.returncode == 1, r.stdout
        assert_empty(out)
        # the failure must come from reading the archive, not from option parsing
        assert "missing option" not in r.stderr, r.stderr


def test_truncated_payload_fails_before_writing():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = tmp / "test.meg"
        # metadata intact, so the bounds check is what rejects the archive;
        # every payload is dropped
        write_truncated_payload(meg, ENTRIES_CLEAN, keep=0)
        out = tmp / "out"
        files_before = {p for p in tmp.rglob("*") if p.is_file()}

        r = run(["-o", str(out), str(meg)])
        assert r.returncode == 1, r.stdout

        # MegaFile reports a corrupt index as an invalid format, without naming the entry
        assert "invalid format" in r.stderr, r.stderr

        # payload bounds are checked when the archive is opened, so nothing was written
        assert_empty(out)
        gained = {p for p in tmp.rglob("*") if p.is_file()} - files_before
        assert not gained, f"temp dir gained files: {gained}"

        assert "missing option" not in r.stderr, r.stderr


def test_truncated_payload_fails_single_entry_extraction():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        meg = tmp / "test.meg"
        # SHIP_A is first in the payload layout, so it stays fully intact; later payloads drop
        write_truncated_payload(meg, ENTRIES_CLEAN, keep=len(SHIP_A))
        out = tmp / "out"

        r = run(["-e", "DATA\\ART\\SHIP.TGA", "-o", str(out), str(meg)])
        # the requested entry is in bounds, so it is the later entries that make the archive
        # invalid, and MegaFile refuses the archive as a whole, before any entry is handed out
        assert r.returncode == 1, r.stdout
        assert "invalid format" in r.stderr, r.stderr
        assert_empty(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, help="path to the megextract executable")
    args = parser.parse_args()

    global EXE
    EXE = args.exe

    tests = [(name, fn) for name, fn in sorted(globals().items())
             if name.startswith("test_") and callable(fn)]

    failures = 0
    for name, fn in tests:
        try:
            fn()
            print(f"PASS {name}")
        except Exception as e:
            failures += 1
            print(f"FAIL {name}: {e!r}")

    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
