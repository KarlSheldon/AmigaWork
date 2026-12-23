# Build verification — CPython 3.11.18 AmigaOS 68040+/FPU

## Source integrity

Official `Python-3.11.18.tgz`:

```text
5f62711b12470fd435f83f1451c1b1ef4a179aebc715c716874b0967567d814e
```

Unmodified Aminet `ixemul-80.2-m68k.lha`:

```text
5a4341e4d75dbfeb4a55167becb052fbe33d6e8cc067c4bca21a35c6623960c3
```

`AMIGA-PORT.patch` passed `patch --dry-run -p1` against a newly extracted copy of the official archive. The separate `AMIGA-PORT-SOURCE.patch` contains the hand-written source and compatibility changes without the large generated frozen `getpath.h`; it also passed a dry run. Use the complete `AMIGA-PORT.patch` with `build-amiga.sh`.

## Clean build

A new native CPython 3.11.18 bootstrap was compiled from the delivered archive. A separate pristine target extraction was then patched, configured, compiled, archived, and linked for `m68k-amigaos` using the delivered script. No object files, target configuration, or generated Makefiles from the earlier working tree were reused. A second fresh-target run of the unchanged final script completed all checks and exited successfully.

Resulting files:

```text
6443da658f63f613d9da0a846676c9425000bcf0b1761793b435542a2d808a0b  python
d553994481de6a3afa11e3752f03be27305f2eca5f1ebf8bca6239a16799388b  libpython3.11.a
```

The `python` output is 7,006,052 bytes and is identified as an AmigaOS `loadseg()`able executable. `libpython3.11.a` is supplied for static embedding and relinking work.

Target configuration checks:

- `-m68040 -m68881 -mcrt=ixemul` in the compile/link flags.
- `DYNLOADFILE=dynload_stub.o`.
- `MACHDEP_OBJS=Amiga/amiga_compat.o`.
- `HAVE_PTHREAD_STUBS=1` and `SIZEOF_WCHAR_T=4`.
- `Modules/Setup.local` selects `*static*`.
- `ac_cv_type_socklen_t=yes`; no incompatible `socklen_t` macro appears in `pyconfig.h`.
- Host `pkg-config` is disabled.

The linked interpreter exports static initializers for `math`, `_socket`, `_decimal`, `_pickle`, `binascii`, and `pyexpat`. Disassembly contains native FPU instructions including `fcmpd`, `fmovex`, `fmoved`, and related operations. The `$STACK:1048576` cookie is present.

## Included ixemul runtime

```text
5e1bdb143e8019d2beab790661a24fa273cc13bdd585f3c9593296e28b47fd59  LIBS/ixemul.library
778ce37d350ddf657f40eab2de663548d3efb29eba1336cda365c86e12a53873  LIBS/ixnet.library
```

The runtime's embedded identification is `ixemul 80.2 [68020, fpu, amigaos] (30.10.26)`. It is the FPU variant installed with the Bebbo toolchain. The accompanying unmodified Aminet archive contains the corresponding source and licenses but, despite its README, no system runtime binaries.

## Runtime validation boundary

No successful Amiga runtime test is claimed. Vamos/machine68k failed during ixemul startup in `CopyMem` before `main()` for both Python and a minimal ixemul test program. Therefore the failure does not validate or invalidate CPython's own runtime logic. Run `smoke_test.py` on real 68040/68060 hardware or a complete Amiga emulator with ixemul 80.2 installed.

The smoke test covers version/platform reporting, arbitrary-precision integers, floating-point math, complex math, Unicode, `nl_langinfo`, decimal, pickle, Expat, built-in hashing, binascii, socket import, Amiga absolute paths, file and directory I/O, and the expected safe `NotImplementedError` from `fcntl.lockf()`.
