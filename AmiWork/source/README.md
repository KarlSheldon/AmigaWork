# AmiWork 1.0.0

AmiWork is a native AmigaOS 3.1 GitHub source-snapshot client, plain-text code editor, and GNU compiler frontend for full 68040 or 68060 systems with an FPU and MMU. It supports a dedicated AGA screen and the active RTG/Workbench public screen.

## Requirements

- AmigaOS 3.1 (V39) or later, full 68040/68060 with FPU and MMU; at least 16 MiB RAM recommended.
- Normal vendor 68040.library/68060.library and CPU support packages.
- AGA for the 640x256 four-colour PAL high-resolution mode, or Picasso96/CyberGraphX for public-screen RTG output.
- A running TCP/IP stack with bsdsocket.library v4+ for checkout.
- AmiSSL 6.x and a current CA certificate installation. HTTPS requires TLS 1.2+, SNI, valid CA chain, and matching hostname.
- Native AmigaPorts GCC 16.2 installed with `GCC:` assigned to its root. C, C++, and Objective-C frontends are included in that distribution. Other language drivers must be installed separately under `GCC:bin`.
- An 8 MiB stack is recommended for C++, Make, and large projects. AmiWork requests this stack for compiler child processes.

## Use

Start without arguments for the graphical editor. Click a field to focus it; Tab cycles fields. The editor supports typing, Backspace/Delete, arrow keys, mouse cursor placement, and vertical/horizontal scrolling to keep the cursor visible.

Buttons:

- **Checkout** downloads `OWNER/REPO`'s default-branch ZIP snapshot through GitHub's API and extracts it below Dest. This is not a Git clone and has no history or branch-switching support.
- **Open** and **Save** use the File path. **Make** runs `GCC:bin/make` in the Make directory.
- The language button cycles C, C++, Objective-C, Objective-C++, Fortran, Ada, Go, D, Modula-2, COBOL, and Rust. **Build** saves modified text and compiles File.
- **AGA/RTG** recreates the display without discarding the document or fields. **Quit** exits.

Compiler output is `T:amiwork-build.log`; compiler status is shown in the application. Output replaces the source's final extension with `.exe`.

CLI:

```text
AmiWork --checkout OWNER/REPO DEST
AmiWork --build FILE
AmiWork --build-cpp FILE
AmiWork --build-lang LANG FILE
AmiWork --version
```

Languages accepted by `--build-lang`: `c`, `c++`, `objc`, `objc++`, `fortran`, `ada`, `go`, `d`, `modula2`, `cobol`, and `rust`. Drivers are respectively GCC, G++, GCC with `-x objective-c` and `-lobjc`, G++ with Objective-C++ and `-lobjc`, GFortran, GNATmake, GCCGo, GDC, GM2, GCOBOL, and GCCRS. Only frontends actually installed on the Amiga can run. The supplied AmigaPorts native GCC contains C, C++, and Objective-C; Objective-C++ and the remaining languages are integration points, not bundled or runtime-verified compilers.

For private repositories, set the `GITHUB_TOKEN` shell variable to a least-privilege token. It is sent only to `api.github.com`, never to redirect targets, destination archives, logs, or status messages. Public checkouts do not need a token.

## Safety and limits

Only verified HTTPS URLs and same/path-relative HTTPS redirects are accepted. ZIP extraction rejects absolute, volume-qualified, traversal, empty-component, control-character, and malformed paths. Limits are 1 MiB editor text, 512 MiB downloaded data, 512 MiB expanded archive data, and 10,000 ZIP entries. Partial downloads/extractions can consume disk space and are not automatically rolled back.

Paths passed to compilers accept printable ASCII but reject quotes, control characters, shell metacharacters, and wildcard patterns. Checkout and Make are synchronous; the UI does not remain responsive while they run.

## Build from source

The source includes zlib 1.3.1 and MiniZip. A host `make` invocation expects the workspace's `tools/amiga-gcc` cross-toolchain; otherwise set `CC`, `NDK`, and `LIB` to your own m68k-amigaos GCC installation:

```text
make CC=/path/to/m68k-amigaos-gcc NDK=/path/to/ndk-include LIB=/path/to/lib
```

The exact target options are `-m68040 -m68881 -noixemul`; warnings are errors. AmiSSL stubs are linked with `-lamisslstubs`. No ixemul.library is required.

Physical AGA, RTG, live GitHub/TLS, UI interaction, and native compiler execution require testing on the target Amiga. Emulator verification is recorded separately in `VERIFICATION.txt` and is not a hardware guarantee.

## Third-party software

zlib and MiniZip retain their upstream notices in `vendor/`. AmiSSL is a runtime dependency and is not redistributed with AmiWork. GNU compiler distributions and their frontends are separately licensed, primarily under the GNU GPL with their runtime exceptions; install and redistribute them under their own terms.
