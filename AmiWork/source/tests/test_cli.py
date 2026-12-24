#!/usr/bin/env python3
"""Build AmiWork and verify CLI, HUNK format, and FPU instructions."""

from pathlib import Path
import re
import subprocess
import sys

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO))

from build_support.amiga import OBJDUMP, compile_exe, run_guest

SRC = REPO / "AmiWork/source"
BUILD = REPO / "AmiWork/build/tests"
EXE = BUILD / "AmiWork.exe"
SOURCES = [
    "main.c",
    "ui.c",
    "editor.c",
    "checkout.c",
    "github.c",
    "archive.c",
    "build.c",
    "../../AmiRuntime/src/http.c",
    "../../AmiRuntime/src/http_parse.c",
    "../../AmiRuntime/src/url.c",
    "../../AmiRuntime/src/amiga_net.c",
    "../../AmiRuntime/src/amiga_tls.c",
    "vendor/minizip/unzip.c",
    "vendor/minizip/ioapi.c",
    "vendor/zlib/adler32.c",
    "vendor/zlib/crc32.c",
    "vendor/zlib/inffast.c",
    "vendor/zlib/inflate.c",
    "vendor/zlib/inftrees.c",
    "vendor/zlib/zutil.c",
]


def guest(*args):
    return run_guest(EXE, args=args, timeout=60)


def main():
    ui_source = (SRC / "ui.c").read_text()
    main_source = (SRC / "main.c").read_text()
    makefile = (SRC / "Makefile").read_text()
    assert "checkout_poll(&ui->checkout)" in ui_source
    assert "https_download(" not in ui_source
    assert "archive_extract(" not in ui_source
    assert "checkout_poll(&job)" in main_source
    assert "https_download(" not in main_source
    assert "checkout.c" in makefile and "amiga_net.c" in makefile

    compile_exe(
        EXE,
        [SRC / source for source in SOURCES],
        [SRC / "vendor/zlib", SRC / "vendor/minizip", REPO / "AmiRuntime/include"],
        libraries=["-lamisslstubs"],
        extra=["-DUSE_FILE32API"],
    )
    version = guest("--version")
    assert version.returncode == 0, version.stderr
    assert "AmiWork 1.0.0" in version.stdout, version.stdout
    assert "68040" in version.stdout and "FPU" in version.stdout, version.stdout
    assert guest("--not-an-option").returncode != 0
    help_result = guest("--help")
    assert help_result.returncode == 0 and "--build-lang" in help_result.stdout
    assert guest("--checkout", "only-owner").returncode != 0
    assert guest("--build", "RAM:bad;name.c").returncode != 0
    assert guest("--build-lang", "not-a-language", "RAM:source.m").returncode != 0
    assert guest("--build-lang", "objc", "RAM:bad;name.m").returncode != 0

    format_result = subprocess.run(
        [str(OBJDUMP), "-f", str(EXE)], text=True, capture_output=True, check=True
    )
    assert "file format amiga" in format_result.stdout, format_result.stdout
    disassembly = subprocess.run(
        [str(OBJDUMP), "-d", "-m", "m68k:68040", str(EXE)],
        text=True,
        capture_output=True,
        check=True,
    ).stdout
    assert re.search(r"\bfp[0-7]\b", disassembly), "No FPU register in application disassembly"
    assert re.search(r"\bf[d,s,x]?mul", disassembly), "No runtime FPU multiplication instruction found"
    assert re.search(r"\bf(?:move|mul|add|sub|div|cmp|sqrt)", disassembly), "No FPU instruction found"
    print("All AmiWork CLI and executable tests passed.")


if __name__ == "__main__":
    main()
