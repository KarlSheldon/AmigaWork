# Native GCC for AmigaOS

This folder contains the AmigaPorts GCC 16.2-rc28 toolchain that **runs on AmigaOS**, not just a PC cross-compiler. The official native archive supplies GCC, G++, Objective-C, CPP, assembler, linker, binutils, C/C++ runtimes, headers, multilibs, SDKs, and documentation.

The C, C++, and 68881/FPU compiler paths were exercised under volamos on a 68040 profile. Each test compiled on the emulated Amiga and the resulting program ran successfully. Real-hardware validation is still recommended.

## Install on AmigaOS 3.1

1. Extract `m68k-amigaos-gcc-16.2-rc28-m68k-amigaos.lha` to a volume with about 300 MB free.

   **Important:** the official release has two defective members. Some extractors report a CRC/data error for `m68k-amigaos/libnix/lib/libsocket.a` and `m68k-amigaos/libnix/lib/libm020/libsocket.a`. The supplied `fixes` directory contains replacements from the same release's Windows cross-toolchain; both have the same target and exact source manifest. Copy them over the extracted files:

   ```text
   copy AmiNet:GCC-Native/fixes/libsocket.a Work:gcc/m68k-amigaos/libnix/lib/
   copy AmiNet:GCC-Native/fixes/libm020/libsocket.a Work:gcc/m68k-amigaos/libnix/lib/libm020/
   ```

   Adjust the source paths if the package is elsewhere. The `original-SHA256.txt` file records the untouched upstream archive hash; `fixes/SHA256SUMS.txt` records the replacement hashes.

2. Assign the installation and add its tools to the Shell path. Replace `Work:gcc` with the extracted directory:

   ```text
   assign GCC: Work:gcc
   path GCC:bin add
   path GCC:libexec/gcc/m68k-amigaos/16 add
   ```

3. Use a large stack for the compiler, particularly C++:

   ```text
   stack 8388608
   ```

4. If your C runtime needs a temporary-directory setting, point it at an existing writable directory:

   ```text
   set TMPDIR T:
   set TEMP T:
   ```

## Compile

C using libnix (no ixemul library required):

```text
gcc -m68040 -noixemul hello.c -o hello
```

C++:

```text
g++ -m68040 -noixemul hello.cpp -o hello
```

Hardware floating point for 68040/68060:

```text
gcc -m68040 -m68881 -noixemul fpu.c -o fpu -lm
```

Without `-m68881`, GCC uses software floating point. Use `-m68060` instead of `-m68040` only for binaries intended solely for 68060. Real 68040/68060 systems should have the normal CPU support library installed to emulate instructions removed from those FPU implementations.

The C++ standard library is memory-hungry. The emulator C++ smoke test used 512 MB RAM and an 8 MB stack; smaller native C programs need substantially less.

## Source and rebuild

`GCC-Native-source.zip` contains:

- the build-system repository at tag `v16.2-rc28`, commit `e25e3fa31a7d08693ca1e6b087f60ef77732b86a`;
- every release-tagged source module listed in `MODULE-MANIFEST.txt`, with each commit verified;
- GMP, MPC, MPFR, NDK, ixemul, VBCC target, zlib, libpng, and FreeType source archives, with hashes checked against `default-archives`;
- the original native archive's `.manifest` and upstream license notices.

On a supported build host, first build the cross-toolchain and then the native distribution:

```sh
make all PREFIX="$HOME/m68k-amigaos-gcc"
make m68k-amigaos-native NATIVE_PREFIX="$HOME/native-amigaos-gcc"
make m68k-amigaos-native-lha
```

See `m68k-amigaos-gcc/doc/build.md` inside the source archive for host prerequisites. The native build was not repeated here; the delivered binary is the official release, with only the two socket-library replacements documented above.

## Tests

With Python 3 and volamos 0.28.0 on the host, and an extracted/repaired native tree:

```sh
python tests/test_native.py /path/to/volamos /path/to/m68k-amigaos-gcc-16.2
```

The test covers `gcc --version`, native C compilation/execution, native C++ compilation/execution, and `-m68040 -m68881` compilation/execution. It uses `-save-temps=obj` to avoid a volamos temporary-file path limitation; that option is not required for normal Amiga use.

## Licensing

GCC and binutils are GPLv3; runtime libraries carry their stated exceptions. Other included projects retain their respective licenses. See `m68k-amigaos-gcc/COPYING`, `COPYING-THIRD-PARTY.md`, and the license files within each source module in the source archive. No license or copyright notices have been removed.
