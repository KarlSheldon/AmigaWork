import shutil
import subprocess
import sys
from pathlib import Path

if len(sys.argv) not in (3, 4):
    raise SystemExit("usage: test_native.py VOLAMOS EXTRACTED_NATIVE_DIR [WORK_DIR]")
volamos = Path(sys.argv[1]).resolve()
native = Path(sys.argv[2]).resolve()
work = Path(sys.argv[3]).resolve() if len(sys.argv) == 4 else Path(__file__).resolve().parent / "work"
tests = Path(__file__).resolve().parent
work.mkdir(parents=True, exist_ok=True)
for source in ("hello.c", "hello.cpp", "fpu.c"):
    shutil.copy2(tests / source, work / source)

def run(command, timeout=300):
    result = subprocess.run([str(v) for v in command], text=True,
                            capture_output=True, timeout=timeout)
    if result.returncode:
        raise AssertionError((command, result.returncode, result.stdout, result.stderr))
    return result.stdout + result.stderr

base = [volamos, "--no-defaults", "--cpu", "68040", "--stack", "8M",
        "-V", f"NATIVE:{native}", "-V", f"WORK:{work}",
        "-a", "T:WORK:", "--path", "NATIVE:libexec/gcc/m68k-amigaos/16/",
        "--path", "NATIVE:bin", "--var", "TMPDIR=WORK:", "--var", "TEMP=WORK:",
        "--cwd", "WORK:"]
assert "16.2.1b" in run(base + [native / "bin/gcc", "--version"])

run(base + [native / "bin/gcc", "-save-temps=obj", "-m68040", "-noixemul",
            "hello.c", "-o", "hello"])
assert "NATIVE_AMIGA_GCC_C_PASSED" in run([volamos, "--cpu", "68040", "--sanitize", work / "hello"])

run(base + [native / "bin/gcc", "-save-temps=obj", "-m68040", "-m68881", "-noixemul",
            "fpu.c", "-o", "fpu", "-lm"])
assert "NATIVE_AMIGA_GCC_FPU_PASSED" in run([
    volamos, "--cpu", "68040", "--fpsp=full", "--sanitize", work / "fpu"])

run([volamos, "--no-defaults", "--cpu", "68040", "--ram", "512M", "--stack", "8M",
     "-V", f"NATIVE:{native}", "-V", f"WORK:{work}", "-a", "T:WORK:",
     "--path", "NATIVE:libexec/gcc/m68k-amigaos/16/", "--path", "NATIVE:bin",
     "--var", "TMPDIR=WORK:", "--var", "TEMP=WORK:", "--cwd", "WORK:",
     native / "bin/g++", "-save-temps=obj", "-m68040", "-noixemul",
     "hello.cpp", "-o", "hello-cxx"])
assert "NATIVE_AMIGA_GCC_CXX_PASSED" in run([
    volamos, "--cpu", "68040", "--sanitize", work / "hello-cxx"])

print("Native Amiga GCC version, C, C++, and FPU compile/run tests passed.")
