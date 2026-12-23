#!/usr/bin/env python3
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / "src" / "AmiWork"
BUILD = ROOT / "build" / "AmiWork-tests"
TOOLBIN = ROOT / "tools" / "amiga-gcc" / "app" / "bin"
NDK = ROOT / "tools" / "amiga-gcc" / "app" / "m68k-amigaos" / "ndk-include"
LIB = ROOT / "tools" / "amiga-gcc" / "app" / "m68k-amigaos" / "lib"
VOLAMOS = ROOT / "tools" / "volamos" / "volamos-v0.28.0-x86_64-pc-windows-gnu" / "volamos.exe"
EXE = BUILD / "AmiWork.exe"

sources = [
    "main.c", "ui.c", "editor.c", "http.c", "github.c", "archive.c", "build.c",
    "vendor/minizip/unzip.c", "vendor/minizip/ioapi.c",
    "vendor/zlib/adler32.c", "vendor/zlib/crc32.c", "vendor/zlib/inffast.c",
    "vendor/zlib/inflate.c", "vendor/zlib/inftrees.c", "vendor/zlib/zutil.c",
]
env = os.environ.copy()
env["PATH"] = str(TOOLBIN) + os.pathsep + env.get("PATH", "")
BUILD.mkdir(parents=True, exist_ok=True)
command = [
    str(TOOLBIN / "m68k-amigaos-gcc.exe"), "-std=c99", "-Wall", "-Wextra",
    "-Werror", "-O2", "-m68040", "-m68881", "-noixemul", "-DUSE_FILE32API",
    "-I", str(NDK), "-I", str(SRC / "vendor" / "zlib"),
    "-I", str(SRC / "vendor" / "minizip"),
]
command += [str(SRC / source) for source in sources]
command += ["-L", str(LIB), "-lamisslstubs", "-o", str(EXE)]
subprocess.run(command, cwd=ROOT, env=env, check=True)

def guest(*args):
    return subprocess.run(
        [str(VOLAMOS), "--cpu", "68040", "--fpsp=full", "--sanitize", str(EXE), *args],
        cwd=ROOT, env=env, text=True, capture_output=True, timeout=60,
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
    [str(TOOLBIN / "m68k-amigaos-objdump.exe"), "-f", str(EXE)],
    text=True, capture_output=True, check=True,
)
assert "file format amiga" in format_result.stdout, format_result.stdout
disassembly = subprocess.run(
    [str(TOOLBIN / "m68k-amigaos-objdump.exe"), "-d", "-m", "m68k:68040", str(EXE)],
    text=True, capture_output=True, check=True,
).stdout
assert re.search(r"\bfp[0-7]\b", disassembly), "No FPU register in application disassembly"
assert re.search(r"\bf[d,s,x]?mul", disassembly), "No runtime FPU multiplication instruction found"
assert re.search(r"\bf(?:move|mul|add|sub|div|cmp|sqrt)", disassembly), "No FPU instruction found"
print("All AmiWork CLI and executable tests passed.")
