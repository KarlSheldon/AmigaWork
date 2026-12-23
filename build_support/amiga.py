"""Cross-compile AmigaOS executables and run them in the test guest."""

import os
from pathlib import Path
import subprocess


def _find_workspace():
    configured = os.environ.get("AMIGA_WORKSPACE")
    candidates = [Path(configured).resolve()] if configured else []
    candidates.extend(Path(__file__).resolve().parents)
    tool = Path("tools/amiga-gcc/app/bin/m68k-amigaos-gcc.exe")
    for candidate in candidates:
        if (candidate / tool).is_file():
            return candidate
    raise RuntimeError(
        "Amiga GCC was not found; set AMIGA_WORKSPACE to the task workspace"
    )


WORKSPACE = _find_workspace()
TOOLBIN = WORKSPACE / "tools/amiga-gcc/app/bin"
M68K = WORKSPACE / "tools/amiga-gcc/app/m68k-amigaos"
CC = TOOLBIN / "m68k-amigaos-gcc.exe"
OBJDUMP = TOOLBIN / "m68k-amigaos-objdump.exe"
VOLAMOS = (
    WORKSPACE
    / "tools/volamos/volamos-v0.28.0-x86_64-pc-windows-gnu/volamos.exe"
)
CFLAGS = [
    "-std=c99",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-O2",
    "-m68040",
    "-m68881",
    "-noixemul",
]


def compile_exe(output, sources, includes=(), libraries=(), extra=()):
    """Compile sources into one AmigaOS 68040/FPU executable."""
    output = Path(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    command = [
        str(CC),
        *CFLAGS,
        "-I",
        str(M68K / "include"),
        "-I",
        str(M68K / "ndk-include"),
    ]
    command += [item for path in includes for item in ("-I", str(path))]
    command += [str(path) for path in sources]
    command += list(extra)
    command += ["-L", str(M68K / "lib"), *libraries, "-o", str(output)]
    subprocess.run(command, check=True)
    return output


def run_guest(exe, args=(), volumes=(), timeout=60):
    """Run an Amiga executable with the deterministic 68040 guest settings."""
    command = [str(VOLAMOS), "--cpu", "68040", "--fpsp=full", "--sanitize"]
    command += [item for volume in volumes for item in ("-V", str(volume))]
    command += [str(Path(exe).resolve()), *map(str, args)]
    return subprocess.run(
        command, text=True, capture_output=True, timeout=timeout, check=False
    )
