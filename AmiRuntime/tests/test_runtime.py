#!/usr/bin/env python3
"""Build and execute AmiRuntime tests on the m68k guest."""

from pathlib import Path
import sys

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from build_support.amiga import compile_exe, run_guest


def run_test(name, sources, includes=(), libraries=()):
    root = REPO / "AmiRuntime"
    exe = root / "build" / "tests" / f"{name}.exe"
    compile_exe(
        exe,
        sources,
        includes=[root / "include", *includes],
        libraries=libraries,
    )
    result = run_guest(exe)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode != 0:
        raise SystemExit(result.returncode)
    expected = f"{name} tests passed"
    if expected not in result.stdout:
        raise SystemExit(f"missing success marker: {expected}")


def main():
    suite = sys.argv[1] if len(sys.argv) > 1 else "event"
    if suite == "event":
        run_test(
            "event",
            [REPO / "AmiRuntime/tests/test_event.c", REPO / "AmiRuntime/src/event.c"],
        )
    elif suite == "parse":
        run_test(
            "url",
            [REPO / "AmiRuntime/tests/test_url.c", REPO / "AmiRuntime/src/url.c"],
        )
        run_test(
            "http_parse",
            [
                REPO / "AmiRuntime/tests/test_http_parse.c",
                REPO / "AmiRuntime/src/http_parse.c",
            ],
        )
        print("parse tests passed")
    elif suite == "http":
        run_test(
            "http",
            [
                REPO / "AmiRuntime/tests/test_http_state.c",
                REPO / "AmiRuntime/src/http.c",
                REPO / "AmiRuntime/src/http_parse.c",
                REPO / "AmiRuntime/src/url.c",
            ],
        )
    elif suite == "native":
        run_test(
            "native",
            [
                REPO / "AmiRuntime/tests/test_native_api.c",
                REPO / "AmiRuntime/src/amiga_net.c",
                REPO / "AmiRuntime/src/amiga_tls.c",
            ],
            libraries=["-lamisslstubs"],
        )
    else:
        raise SystemExit(f"unknown test suite: {suite}")


if __name__ == "__main__":
    main()
