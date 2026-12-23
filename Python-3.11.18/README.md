# Python 3.11.18 for AmigaOS 3.1 — 68040+/FPU

This port uses ixemul 80.2, static CPython/extensions, Amiga-native `PROGDIR:Lib` discovery, semicolon path lists, and Amiga volume/assign-aware paths. The complete package contains the official source archive, full build patch (including generated `getpath.h`), `python`, `libpython3.11.a`, standard library, ixemul runtime/source, and documentation.

`build-amiga.sh` shows the reproducible build, but requires the complete `AMIGA-PORT.patch` and official `source/Python-3.11.18.tgz` from that package. `AMIGA-PORT-SOURCE.patch` is human-readable and intentionally excludes the large generated frozen header; it is not a substitute for the complete patch.

Optional OpenSSL, zlib, liblzma, SQLite, readline, ctypes, and Tk modules are not supplied. Single-threaded pthread stubs are used. Runtime startup under Vamos/machine68k was blocked by an ixemul failure before `main()`; real Amiga or complete-emulator validation remains required.
