#!/usr/bin/env python3
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from build_support.amiga import CC, VOLAMOS, WORKSPACE, compile_exe, run_guest

assert WORKSPACE.is_dir(), WORKSPACE
assert CC.name == "m68k-amigaos-gcc.exe"
assert VOLAMOS.name == "volamos.exe"
assert CC.is_file(), CC
assert VOLAMOS.is_file(), VOLAMOS
assert callable(compile_exe)
assert callable(run_guest)
print("Amiga build support discovery tests passed.")
