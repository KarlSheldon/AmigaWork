#!/usr/bin/env python3
"""Build and verify AmiTelnet against the shared Amiga runtime."""

from pathlib import Path
import subprocess
import sys

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from build_support.amiga import OBJDUMP, VOLAMOS, compile_exe, run_guest

ROOT = REPO / "AmiTelnet"
RUNTIME = REPO / "AmiRuntime"
BUILD = ROOT / "build"
INCLUDES = [ROOT, RUNTIME / "include"]


def run_python(script, *args):
    subprocess.run(
        [sys.executable, str(script), *map(str, args)],
        cwd=REPO,
        check=True,
    )


def main():
    protocol = BUILD / "test_telnet.exe"
    runner = BUILD / "run_redirected.exe"
    program = ROOT / "AmiTelnet.exe"

    compile_exe(protocol, [ROOT / "tests/test_telnet.c", ROOT / "telnet.c"], INCLUDES)
    result = run_guest(protocol)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode:
        raise SystemExit(result.returncode)

    compile_exe(runner, [ROOT / "tests/run_redirected.c"], INCLUDES)
    compile_exe(
        program,
        [
            ROOT / "main.c",
            ROOT / "telnet.c",
            RUNTIME / "src/amiga_net.c",
            RUNTIME / "src/amiga_tls.c",
        ],
        INCLUDES,
        libraries=["-lamisslstubs"],
    )
    run_python(ROOT / "tests/test_network_integration.py")
    run_python(ROOT / "tests/test_cli.py", VOLAMOS, program)
    run_python(ROOT / "tests/test_network.py", VOLAMOS, program, runner)

    inspection = subprocess.run(
        [str(OBJDUMP), "-f", str(program)],
        text=True,
        capture_output=True,
        check=True,
    )
    if "file format amiga" not in inspection.stdout:
        raise SystemExit("AmiTelnet.exe is not an Amiga HUNK executable")
    print("AmiTelnet build, protocol, CLI, network, and HUNK tests passed.")


if __name__ == "__main__":
    main()
