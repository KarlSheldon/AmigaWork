#!/usr/bin/env python3
"""Cross-compile and run AmiPascal tests in the 68040 guest."""

from pathlib import Path
import sys

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from build_support.amiga import compile_exe, run_guest

ROOT = REPO / "AmiPascal"
BUILD = ROOT / "build/tests"
VOLUME = BUILD / "volume"


def run_document():
    exe = compile_exe(
        BUILD / "test_document.exe",
        [ROOT / "tests/test_document.c", ROOT / "source/document.c"],
    )
    result = run_guest(exe, volumes=[f"TEST:{VOLUME}"], timeout=120)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode:
        raise SystemExit(result.returncode)


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    VOLUME.mkdir(parents=True, exist_ok=True)
    suite = sys.argv[1] if len(sys.argv) > 1 else "document"
    if suite != "document":
        raise SystemExit(f"unknown test suite: {suite}")
    run_document()


if __name__ == "__main__":
    main()
