import subprocess
import sys
from pathlib import Path

if len(sys.argv) != 4:
    raise SystemExit("usage: test_launcher.py VOLAMOS AMIJS AMIJS_DIRECTORY")
volamos, launcher, directory = map(Path, sys.argv[1:])
for path in (launcher, directory / "AmiJS.soft.exe", directory / "AmiJS.fpu.exe"):
    if not path.is_file():
        raise SystemExit(f"FAIL: missing {path}")
script = "AMIGASRC:tests/launcher_args.js"
source_root = Path(__file__).resolve().parent.parent

for cpu in ("68ec040", "68040"):
    command = [str(volamos), "--cpu", cpu, "--sanitize", "--stack", "1M",
               "-V", f"AMIGASRC:{source_root}"]
    if cpu == "68040":
        command.append("--fpsp=full")
    command += [str(launcher.resolve()), str(script), "hello world", "42"]
    result = subprocess.run(command, text=True, capture_output=True, timeout=30)
    output = result.stdout + result.stderr
    assert "AMIGAS_LAUNCHER_ARGUMENTS_PASSED" in output, (cpu, output)
    assert result.returncode == 7, (cpu, result.returncode, output)

print("AmiJS launcher selection, argument forwarding, and exit-status tests passed.")
