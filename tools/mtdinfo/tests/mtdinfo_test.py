"""Runs the mtdinfo tool against generated MegaTexture index fixtures.

Usage: mtdinfo_test.py --exe <path to mtdinfo>
"""

import subprocess
import sys
import tempfile
from pathlib import Path

from make_test_mtd import (
    CASE_VARIANTS,
    EMPTY,
    RECORD_SIZE,
    TEXTURES,
    TEXTURES_64,
    write,
    write_truncated,
)

EXE = None  # the mtdinfo executable, set by main() from --exe


def run(args, cwd=None):
    """Runs the mtdinfo tool with the given arguments."""
    return subprocess.run([EXE, *args], capture_output=True, text=True, cwd=cwd)


def expected_line(name, x, y, w, h):
    return f"{name} x={x} y={y} width={w} height={h}"


def test_list_all_prints_every_texture_in_file_order():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, TEXTURES)
        r = run([str(mtd)])
        # first-write-wins, so the duplicated SHIP_A line is the 0,0,64,64 one
        assert r.stdout.splitlines() == [
            expected_line("SHIP_A", 0, 0, 64, 64),
            expected_line("icon_02", 64, 0, 32, 32),
            expected_line("A", 1, 2, 3, 4),
        ], r.stdout
        assert r.returncode == 0, r.stderr


def test_list_all_prints_nothing_for_empty_index():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, EMPTY)
        r = run([str(mtd)])
        assert r.stdout == "", r.stdout
        assert r.returncode == 0, r.stderr


def test_list_all_prints_a_64_character_name():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, TEXTURES_64)
        name = TEXTURES_64[0][0]
        r = run([str(mtd)])
        assert r.stdout.splitlines() == [expected_line(name, 0, 0, 4096, 4096)], r.stdout
        assert r.returncode == 0, r.stderr


def test_missing_positional_fails():
    r = run([])
    assert r.returncode == 1, (r.returncode, r.stderr)
    assert "missing option" in r.stderr, r.stderr
    assert r.stdout == "", r.stdout


def test_single_texture_prints_one_line():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, TEXTURES)
        r = run(["-t", "icon_02", str(mtd)])
        assert r.stdout.splitlines() == [expected_line("icon_02", 64, 0, 32, 32)], r.stdout
        assert r.returncode == 0, r.stderr


def test_single_texture_matches_any_case():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, TEXTURES)
        r = run(["-t", "ICON_02", str(mtd)])
        # upper case finds the entry stored as icon_02; the stored name is printed
        assert r.stdout.splitlines() == [expected_line("icon_02", 64, 0, 32, 32)], r.stdout
        assert r.returncode == 0, r.stderr


def test_single_texture_returns_first_duplicate_rectangle():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, TEXTURES)
        r = run(["-t", "SHIP_A", str(mtd)])
        # first-write-wins: 0,0,64,64, not the later 100,100,8,8
        assert r.stdout.splitlines() == [expected_line("SHIP_A", 0, 0, 64, 64)], r.stdout
        assert r.returncode == 0, r.stderr


def test_missing_texture_fails():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, TEXTURES)
        r = run(["-t", "NOPE", str(mtd)])
        assert r.returncode == 1, (r.returncode, r.stderr)
        assert "NOPE" in r.stderr, r.stderr
        assert r.stdout == "", r.stdout


def test_missing_file_fails():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "nope.mtd"
        r = run([str(mtd)])
        assert r.returncode == 1, (r.returncode, r.stderr)
        assert "error:" in r.stderr, r.stderr
        assert r.stdout == "", r.stdout


def test_truncated_index_fails():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        # count + one complete record + a partial second record
        write_truncated(mtd, 4 + RECORD_SIZE + (RECORD_SIZE - 41))
        r = run([str(mtd)])
        # no rectangle may be printed from half-read data
        assert r.returncode == 1, (r.returncode, r.stderr)
        assert r.stdout == "", r.stdout


def test_single_texture_on_empty_index_fails():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, EMPTY)
        r = run(["-t", "SHIP_A", str(mtd)])
        assert r.returncode == 1, (r.returncode, r.stderr)
        assert r.stdout == "", r.stdout


def test_list_all_collapses_case_insensitive_duplicates():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, CASE_VARIANTS)
        r = run([str(mtd)])
        # names differing only by case are duplicates: the first spelling, printed once
        assert r.stdout.splitlines() == [expected_line("Ship", 1, 2, 3, 4)], r.stdout
        assert r.returncode == 0, r.stderr


def test_single_texture_case_variant_returns_first_rectangle():
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        mtd = tmp / "test.mtd"
        write(mtd, CASE_VARIANTS)
        r = run(["-t", "SHIP", str(mtd)])
        # first-write-wins across case variants: 1,2,3,4, not 5,6,7,8
        assert r.stdout.splitlines() == [expected_line("Ship", 1, 2, 3, 4)], r.stdout
        assert r.returncode == 0, r.stderr


def main():
    global EXE
    import argparse

    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    EXE = parser.parse_args().exe

    tests = [v for k, v in sorted(globals().items()) if k.startswith("test_")]
    failures = 0
    for test in tests:
        try:
            test()
            print(f"PASS {test.__name__}")
        except AssertionError as e:
            failures += 1
            print(f"FAIL {test.__name__}: {e}")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
