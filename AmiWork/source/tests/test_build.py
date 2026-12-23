#!/usr/bin/env python3
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / "src" / "AmiWork"
BUILD = ROOT / "build" / "AmiWork-tests"
VOLUME = BUILD / "volume"
TOOLBIN = ROOT / "tools" / "amiga-gcc" / "app" / "bin"
M68K = ROOT / "tools" / "amiga-gcc" / "app" / "m68k-amigaos"
VOLAMOS = ROOT / "tools" / "volamos" / "volamos-v0.28.0-x86_64-pc-windows-gnu" / "volamos.exe"
CC = TOOLBIN / "m68k-amigaos-gcc.exe"
ENV = os.environ.copy()
ENV["PATH"] = str(TOOLBIN) + os.pathsep + ENV.get("PATH", "")
BUILD.mkdir(parents=True, exist_ok=True)
VOLUME.mkdir(parents=True, exist_ok=True)

def compile_test(name, sources, *extra):
    command = [
        str(CC), "-std=c99", "-Wall", "-Wextra", "-Werror", "-O2",
        "-m68040", "-m68881", "-noixemul", "-DUSE_FILE32API",
        "-I", str(M68K / "include"), "-I", str(M68K / "ndk-include"),
        "-I", str(SRC / "vendor" / "zlib"), "-I", str(SRC / "vendor" / "minizip"),
        str(SRC / "tests" / (name + ".c")),
    ]
    command += [str(SRC / source) for source in sources]
    command += list(extra)
    command += ["-o", str(BUILD / (name + ".exe"))]
    subprocess.run(command, cwd=ROOT, env=ENV, check=True)

def run_test(name, mapped=False):
    command = [str(VOLAMOS), "--cpu", "68040", "--fpsp=full", "--sanitize", "--timeout", "120"]
    if mapped:
        command += ["-V", "TEST:" + str(VOLUME)]
    command += [str(BUILD / (name + ".exe"))]
    subprocess.run(command, cwd=ROOT, env=ENV, check=True)

compile_test("test_editor", ["editor.c"])
compile_test("test_http", ["http.c", "github.c"], "-L", str(M68K / "lib"), "-lamisslstubs")
compile_test("test_archive", [
    "archive.c", "vendor/minizip/unzip.c", "vendor/minizip/ioapi.c",
    "vendor/zlib/adler32.c", "vendor/zlib/crc32.c", "vendor/zlib/inffast.c",
    "vendor/zlib/inflate.c", "vendor/zlib/inftrees.c", "vendor/zlib/zutil.c",
])
compile_test("test_build", ["build.c"])
subprocess.run(["python", str(SRC / "tests" / "make_archives.py"), str(VOLUME)], check=True)
run_test("test_editor", mapped=True)
run_test("test_http")
run_test("test_archive", mapped=True)
run_test("test_build")
subprocess.run(["python", str(SRC / "tests" / "test_cli.py")], cwd=ROOT, env=ENV, check=True)
print("All AmiWork test suites passed.")
