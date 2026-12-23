import subprocess
import sys
from pathlib import Path

if len(sys.argv) != 3:
    raise SystemExit("usage: test_engines.py VOLAMOS AMIJS_DIRECTORY")
volamos, directory = map(Path, sys.argv[1:])
source_root = Path(__file__).resolve().parent.parent
script = "AMIGASRC:tests/engine_tests.js"

for cpu, binary, fpsp in (
    ("68ec040", "AmiJS.soft.exe", False),
    ("68040", "AmiJS.fpu.exe", True),
):
    executable = directory / binary
    if not executable.is_file():
        raise SystemExit(f"FAIL: missing {executable}")
    command = [str(volamos), "--cpu", cpu, "--sanitize", "--stack", "1M",
               "-V", f"AMIGASRC:{source_root}"]
    if fpsp:
        command.append("--fpsp=full")
    command += [str(executable.resolve()), script]
    result = subprocess.run(command, text=True, capture_output=True, timeout=30)
    output = result.stdout + result.stderr
    assert result.returncode == 0, (binary, result.returncode, output)
    assert "AMIGAS_ENGINE_TESTS_PASSED" in output, (binary, output)

print("AmiJS software-float and hardware-FPU engine tests passed.")
