# CPython 3.11.18 for AmigaOS 3.1 — 68040+/FPU

This package contains a native AmigaOS cross-build of CPython 3.11.18, its complete Python standard-library sources, the Amiga port patch, a reproducible GCC build script, and the required ixemul 80.2 runtime.

## Status and requirements

- **CPU:** Motorola 68040 or 68060 with a working hardware FPU. 68040LC/68LC040 systems without an FPU are not supported.
- **FPU:** required. The executable contains native 68881-style floating-point instructions and uses the toolchain's m68020/68881 C99 math archive.
- **MMU:** not required. No MMU-specific feature, virtual-memory manager, or enforced memory-protection setup is used.
- **OS:** AmigaOS 3.1 or later 3.x, with enough free RAM for a roughly 6.7 MiB executable and Python's heap. A 1 MiB initial stack is requested by the executable.
- **POSIX runtime:** `ixemul.library` **80.2 or newer compatible release**, 68020+/FPU variant. The startup object used by this build explicitly requires ixemul 80 or newer; ixemul 47/48 is not a substitute.
- **Networking:** optional. Importing and using sockets requires the supplied compatible `ixnet.library` and an installed Amiga TCP/IP stack providing `bsdsocket.library`. IPv6 is disabled.

CPython and its enabled extension modules are statically linked into `python`. This does **not** eliminate the runtime dependency on `ixemul.library`; networking may additionally open `ixnet.library` and the system TCP/IP stack.

## Installation

1. Make a directory such as `DH0:Python` and copy these items into it:

   - `python`
   - the complete `Lib` directory
   - `smoke_test.py` (optional)

   The interpreter is configured to find its standard library at `PROGDIR:Lib`, so `Lib` must remain beside the executable. Volume and assign names such as `DH0:`, `PROGDIR:`, and `WORK:` are handled as Amiga absolute paths. Python path lists use a semicolon (`;`), because a colon separates an Amiga volume or assign from its path.

2. Back up any existing ixemul installation. If `LIBS:ixemul.library` is older than 80.2, copy:

   ```text
   LIBS/ixemul.library  ->  LIBS:ixemul.library
   LIBS/ixnet.library   ->  LIBS:ixnet.library
   ```

   Reboot, or otherwise ensure that no old resident ixemul/ixnet version remains in use. Do not mix these runtime files with old ixemul startup objects or development headers when rebuilding software.

3. From an Amiga Shell, run:

   ```text
   DH0:Python/python -c "import sys, math; print(sys.version); print(math.sqrt(2))"
   DH0:Python/python PROGDIR:smoke_test.py
   ```

   Adjust the executable path if the current directory differs. The second command assumes the Shell's program directory is the Python installation directory.

The binary contains the ixemul stack cookie `$STACK:1048576`. Very deeply recursive programs may still need a larger Shell stack. Python recursion limits should be kept conservative on memory-constrained systems.

## Included modules and limitations

Enabled static modules include `_socket`, `math`, `cmath`, `_decimal`, `_pickle`, `binascii`, `pyexpat`, and CPython's built-in MD5, SHA-1, SHA-2, SHA-3, and BLAKE2 implementations. The normal pure-Python standard library is supplied under `Lib`.

Important target limitations:

- **Single-threaded build:** CPython's pthread stubs are used. This is not a preemptive Python-thread implementation; do not rely on `threading` for concurrent execution.
- **No dynamic native extensions:** C extension loading is disabled. Add extensions to `Modules/Setup.local` and rebuild as static modules.
- **No TLS modules:** OpenSSL `_ssl` and `_hashlib` are not included. `ssl`, `https`, and other TLS-dependent code therefore will not work merely because the pure-Python files exist.
- **Unavailable optional native modules:** zlib, liblzma, SQLite, readline, ctypes, Tk, and other dependencies not supplied for this target are absent. Their pure-Python wrappers may exist in `Lib` but cannot provide the missing native functionality.
- **No bundled pip:** `ensurepip` is disabled and no package installer is bundled.
- **Record locking:** ixemul declares POSIX record locking unimplemented. `fcntl.lockf()` deliberately raises `NotImplementedError` instead of calling an unsafe or nonexistent interface.
- **Other POSIX gaps:** unsupported ixemul/AmigaOS operations may raise `OSError` or `NotImplementedError`. This port does not turn AmigaOS into a complete modern POSIX system.
- **Locale:** the added `nl_langinfo()` and wide-character locale fallbacks implement a small C/ISO-8859-1 locale surface, not full system locale support.

## ixemul source and runtime provenance

`ixemul/ixemul-80.2-m68k.lha` is the unmodified Aminet release downloaded from:

<https://aminet.net/dev/lib/ixemul-80.2-m68k.lha>

SHA-256:

```text
5a4341e4d75dbfeb4a55167becb052fbe33d6e8cc067c4bca21a35c6623960c3
```

The Aminet archive includes the complete ixemul source and development files. Despite its release notes listing system runtime binaries, its actual 1,699-file archive contains no `libs/ixemul.library` or `libs/ixnet.library` entries. Consequently, the two runtime files under this package's `LIBS/` directory were taken from the installed Bebbo toolchain's `m68k-amigaos/ixemul/libs-020fpu` directory. The included `ixemul.library` identifies itself as:

```text
ixemul 80.2 [68020, fpu, amigaos] (30.10.26)
```

The original Aminet archive is retained so the corresponding source and per-file licenses accompany the runtime. See `ixemul/COPYRIGHT`, `COPYING`, `COPYING.LIB`, and the source archive's `LICENSES.README`. CPython's license is in `LICENSE-Python.txt` and in the official source archive.

## Rebuilding on a host computer

Requirements:

- A Unix-like host with a C compiler, make, tar, patch, and SHA-256 tools.
- The Bebbo m68k-amigaos GCC toolchain, tested with GCC 6.5.0b.
- ixemul 80.2 development headers, startup objects, and libraries installed in that toolchain.
- The toolchain's `lib/libm020/libm881/libm.a` C99 math archive.

The supplied official archive is verified before compilation. Its SHA-256 must be:

```text
5f62711b12470fd435f83f1451c1b1ef4a179aebc715c716874b0967567d814e
```

Run:

```sh
sh build-amiga.sh /path/to/fast/build/storage
```

The script builds a fresh native CPython bootstrap, extracts another pristine source tree, applies `AMIGA-PORT.patch`, configures the m68k target, builds all enabled extensions statically, verifies key symbols and the stack cookie, and replaces the package's `python` and `libpython3.11.a` outputs.

Defaults can be overridden with environment variables:

```sh
AMIGA_PREFIX=/opt/amiga JOBS=4 sh build-amiga.sh /path/to/build
```

`BUILD_PYTHON=/path/to/native/python` may specify an existing CPython 3.11.18 bootstrap, but omitting it gives the cleanest self-contained rebuild. Host `pkg-config` is deliberately disabled to prevent Linux libraries from leaking into the Amiga build.

The build uses `-m68040 -m68881 -mcrt=ixemul`, disables shared libraries and IPv6, uses `dynload_stub.o`, and supplies small compatibility implementations for missing wide-character and locale routines. Incompatible newlib headers are kept out of ixemul's C library interface.

The official `source/Python-3.11.18.tgz` and binary runtime files are in the complete ZIP package rather than this text-source repository.

## Verification and runtime-testing boundary

Build-time checks performed for this delivery include:

- Valid AmigaOS `loadseg()`able executable format.
- Successful compile and link of the interpreter and static library.
- Static initializers for math, socket, decimal, pickle, binascii, and Expat.
- Native FPU instructions in the disassembly.
- The 1 MiB stack cookie in the linked executable.
- A patch dry-run against a newly extracted official archive.
- A clean rebuild using the delivered archive, patch, and build script.

Runtime success is **not claimed**. Under Vamos/machine68k, ixemul startup failed in `CopyMem` before `main()`. A minimal ixemul test executable failed in the same way, so this did not establish a CPython logic failure. The supplied `smoke_test.py` must be run on real 68040/68060 hardware or a complete Amiga emulator before treating this build as runtime-validated.
