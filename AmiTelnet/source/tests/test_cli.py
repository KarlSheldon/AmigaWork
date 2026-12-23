#!/usr/bin/env python3
import subprocess
import sys
from pathlib import Path

if len(sys.argv) != 3:
    raise SystemExit("usage: test_cli.py VOLAMOS AMITELNET")
volamos, program = sys.argv[1:]
if not Path(program).is_file():
    raise SystemExit("FAIL: AmiTelnet executable is missing")

def run(*args):
    return subprocess.run([volamos, "--cpu", "68040", program, *args],
                          text=True, capture_output=True, timeout=20)

version = run("--version")
assert version.returncode == 0, version.stderr
assert "AmiTelnet 1.0" in version.stdout, version.stdout

help_result = run("--help")
assert help_result.returncode == 0, help_result.stderr
assert "Usage: AmiTelnet" in help_result.stdout, help_result.stdout

missing = run()
assert missing.returncode != 0
assert "host" in (missing.stdout + missing.stderr).lower()

bad_port = run("-p", "not-a-port", "localhost")
assert bad_port.returncode != 0
assert "port" in (bad_port.stdout + bad_port.stderr).lower()
print("AmiTelnet CLI tests passed.")
