# Lua 5.5.1 for AmigaOS 3.1 — 68040+/FPU

Native Lua interpreter, bytecode compiler, and static library. The port uses ISO C/libnix with no ixemul dependency and no direct MMU programming.

- `lua`, `luac`, and `liblua.a` are in the complete package.
- `AMIGA-PORT.patch` applies to pristine Lua 5.5.1.
- `build-amiga.sh` verifies and downloads the official upstream archive, applies the patch, and cross-builds with Bebbo GCC.
- Default module paths use `PROGDIR:lua/5.5/`; dynamic C modules, POSIX, readline, and `io.popen` are disabled.
- Both executables request a 262144-byte stack.

The supplied binaries were run under Vamos with its 68040 CPU setting. The smoke script and compiled-bytecode path returned `AMIGA_LUA_TEST_OK`. Some Vamos/machine68k FPU operations remain incomplete, so the full math library still needs real-hardware or complete-FPU emulator validation.
