# AmiJS

MuJS JavaScript for AmigaOS 3.1, cross-compiled with GCC for 68040/68060. The package contains one automatic launcher and two complete engines:

- `AmiJS.exe`: checks Exec FPU flags and starts the appropriate engine.
- `AmiJS.fpu.exe`: built with `-m68881`; uses an available 68881, 68882, 68040 FPU, or 68060 FPU.
- `AmiJS.soft.exe`: built with `-msoft-float`; does not require an FPU.

MuJS is an embeddable JavaScript interpreter. This package provides its interactive shell and script runner; it is not a web browser and has no DOM, networking, or Node.js APIs.

## Run

Keep all three executables in the same directory. From an Amiga Shell:

```text
AmiJS.exe
AmiJS.exe script.js
AmiJS.exe script.js "argument with spaces" 42
```

With no script, AmiJS starts an interactive prompt. MuJS shell options include `-i` (interactive after a script), `-s` (strict mode), `-R limit` (instruction limit), and `-M limit` (memory limit). You can also invoke either engine directly; this is useful for troubleshooting FPU support.

The `hello.js` example prints a message, a square root, and the number of script arguments:

```text
AmiJS.exe examples/hello.js test
```

A 256 KB or larger Shell stack is recommended for complex scripts:

```text
STACK 262144
AmiJS.exe script.js
```

## FPU notes

The launcher recognizes `AFF_68881`, `AFF_68882`, and `AFF_FPU40`. Full 68040 and 68060 processors therefore select the FPU build automatically. On systems without an FPU, it selects the software-float build.

Real 68040/68060 systems need their normal `68040.library` or `68060.library` support installed so unimplemented transcendental FPU instructions are handled by the CPU support package. The emulator tests used volamos `--fpsp=full`. If the FPU engine is troublesome on a particular accelerator setup, use `AmiJS.soft.exe` directly.

## Build from source

The source snapshot is pinned to MuJS commit `a968144dcf3516635e3cb02d1849ccb4401d3668` (2026-11-23). The upstream source is unmodified. `one.c`, `astnames.h`, `opnames.h`, and `utfdata.h` are included, so no host code-generation step is needed.

With `m68k-amigaos-gcc` on your PATH:

```sh
sh build.sh build
```

Set `NDK_INCLUDE` to the toolchain's `m68k-amigaos/ndk-include` directory for the launcher:

```sh
NDK_INCLUDE=/opt/amiga/m68k-amigaos/ndk-include sh build.sh build
```

The engine builds disable readline and require only GCC, the Amiga C runtime, and `libm`. They use `-noixemul`, so `ixemul.library` is not required.

## Tests

Install Python 3 on the host and use volamos 0.28.0 or newer:

```sh
python tests/test_engines.py /path/to/volamos build
python tests/test_launcher.py /path/to/volamos build/AmiJS.exe build
```

The engine tests cover arithmetic, non-integral division, strings, arrays, objects, closures, exceptions, JSON, regular expressions, square roots, and transcendental math. The launcher tests verify both CPU branches, quoted argument forwarding, and exit status propagation. All these checks passed in volamos; real 68040/68060 hardware testing is still recommended.

## Licenses

MuJS is ISC-licensed by Artifex Software; see `mujs/COPYING`. The Amiga launcher and packaging scripts are MIT-licensed; see `LICENSE`.
