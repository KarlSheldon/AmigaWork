#!/usr/bin/env python3
"""Build and run the complete AmiWork target test suite."""

from pathlib import Path
import subprocess
import sys

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO))

from build_support.amiga import VOLAMOS, compile_exe, run_guest

SRC = REPO / "AmiWork/source"
BUILD = REPO / "AmiWork/build/tests"
VOLUME = BUILD / "volume"
INCLUDES = [SRC / "vendor/zlib", SRC / "vendor/minizip", REPO / "AmiRuntime/include"]
RUNTIME = [
    "../../AmiRuntime/src/http.c",
    "../../AmiRuntime/src/http_parse.c",
    "../../AmiRuntime/src/url.c",
    "../../AmiRuntime/src/amiga_net.c",
    "../../AmiRuntime/src/amiga_tls.c",
]
ZLIB = [
    "vendor/minizip/unzip.c",
    "vendor/minizip/ioapi.c",
    "vendor/zlib/adler32.c",
    "vendor/zlib/crc32.c",
    "vendor/zlib/inffast.c",
    "vendor/zlib/inflate.c",
    "vendor/zlib/inftrees.c",
    "vendor/zlib/zutil.c",
]


def compile_test(name, sources, libraries=()):
    exe = BUILD / f"{name}.exe"
    compile_exe(
        exe,
        [SRC / "tests" / f"{name}.c", *[SRC / source for source in sources]],
        INCLUDES,
        libraries=libraries,
        extra=["-DUSE_FILE32API"],
    )
    return exe


def run_test(exe, mapped=False):
    volumes = [f"TEST:{VOLUME}"] if mapped else []
    result = run_guest(exe, volumes=volumes, timeout=120)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode:
        raise SystemExit(result.returncode)


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    VOLUME.mkdir(parents=True, exist_ok=True)
    editor = compile_test("test_editor", ["editor.c"])
    http = compile_test("test_http", ["http.c", "github.c"], ["-lamisslstubs"])
    archive = compile_test("test_archive", ["archive.c", *ZLIB])
    checkout = compile_test(
        "test_checkout", ["checkout.c", "github.c", "archive.c", *ZLIB, *RUNTIME], ["-lamisslstubs"]
    )
    build = compile_test("test_build", ["build.c"])
    subprocess.run([sys.executable, str(SRC / "tests/make_archives.py"), str(VOLUME)], check=True)
    run_test(editor, mapped=True)
    run_test(http)
    run_test(archive, mapped=True)
    run_test(checkout, mapped=True)
    run_test(build)
    subprocess.run([sys.executable, str(SRC / "tests/test_cli.py")], cwd=REPO, check=True)
    print("All AmiWork test suites passed.")


if __name__ == "__main__":
    main()
