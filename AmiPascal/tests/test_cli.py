#!/usr/bin/env python3
"""Verify AmiPascal CLI behavior and Amiga 68040/FPU output."""

from pathlib import Path
import subprocess
import sys

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from build_support.amiga import OBJDUMP, run_guest

EXE = REPO / "AmiPascal/build/AmiPascal.exe"
OPTIONS = [
    "--compile", "--rebuild", "--run", "--compiler", "--mode", "--output",
    "--unit", "--include", "--define", "--debug", "--release", "--help", "--version",
]


def guest(*args, expected=0):
    result = run_guest(EXE, args=args, timeout=120)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode != expected:
        raise AssertionError(f"{args}: expected {expected}, got {result.returncode}")
    return result.stdout + result.stderr


def main():
    version = guest("--version")
    for word in ("68040", "FPU", "MMU"):
        assert word in version, (word, version)
    help_text = guest("--help")
    for option in OPTIONS:
        assert option in help_text, option
    guest("--mode", "invalid", "PROGDIR:hello.pas", expected=10)
    guest("--output", "RAM:bad;name", "PROGDIR:hello.pas", expected=10)
    guest("--compile", expected=10)
    guest(
        "--compile", "--compiler", "PROGDIR:missing-fpc", "PROGDIR:hello.pas",
        expected=20,
    )
    headers = subprocess.run(
        [str(OBJDUMP), "-f", str(EXE)], text=True, capture_output=True, check=True
    ).stdout
    assert "file format amiga" in headers, headers
    instructions = subprocess.run(
        [str(OBJDUMP), "-d", "-m", "m68k:68040", str(EXE)],
        text=True, capture_output=True, check=True,
    ).stdout
    assert "fdmul" in instructions.lower() or "fmul" in instructions.lower(), (
        "no 68040 FPU multiplication instruction found"
    )
    print("CLI, HUNK and FPU checks passed")


if __name__ == "__main__":
    main()
