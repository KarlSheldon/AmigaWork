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


def run_suite(name, sources):
    exe = compile_exe(
        BUILD / f"test_{name}.exe",
        [ROOT / f"tests/test_{name}.c", *[ROOT / "source" / source for source in sources]],
    )
    result = run_guest(exe, volumes=[f"TEST:{VOLUME}"], timeout=120)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode:
        raise SystemExit(result.returncode)


def run_document():
    run_suite("document", ["document.c"])


def run_history():
    run_suite("history", ["document.c", "history.c"])


def run_highlight():
    run_suite("highlight", ["highlight.c"])


def run_project():
    run_suite("project", ["project.c"])


def run_diagnostics():
    run_suite("diagnostics", ["diagnostics.c"])


def run_compiler():
    run_suite("compiler", ["project.c", "compiler.c"])
    compile_exe(
        ROOT / "build/AmiPascal.exe",
        [ROOT / "source/main.c", ROOT / "source/project.c", ROOT / "source/compiler.c"],
    )


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    VOLUME.mkdir(parents=True, exist_ok=True)
    suites = {
        "document": run_document,
        "history": run_history,
        "highlight": run_highlight,
        "project": run_project,
        "diagnostics": run_diagnostics,
        "compiler": run_compiler,
    }
    selected = sys.argv[1:] or [
        "document", "history", "highlight", "project", "diagnostics", "compiler",
    ]
    for suite in selected:
        if suite not in suites:
            raise SystemExit(f"unknown test suite: {suite}")
        suites[suite]()


if __name__ == "__main__":
    main()
