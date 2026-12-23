# AmigaWork

Native AmigaOS m68k projects, built with GCC.

## Projects

- **AmigaWebIRC** — AmigaOS 3.1 IRC client for 68040+/FPU with TCP and AmiSSL TLS.
- **AmiTelnet** — AmigaOS 3.1 Telnet client for 68040/68060 using `bsdsocket.library`, with IAC negotiation, NAWS, and terminal-type support.
- **AmiJS** — MuJS JavaScript shell for AmigaOS 3.1 with software-float and hardware-FPU engines plus automatic FPU selection.
- **GCC-Native** — AmigaPorts native GCC 16.2-rc28 build system, release manifests, repair instructions, and native C/C++/FPU verification tests.
- **Lua 5.5.1** — AmigaOS 3.1 port for 68040+/FPU.
- **Python 3.11.18** — AmigaOS 3.1 port for 68040+/FPU using ixemul 80.2 and static CPython extensions.
- **AmigaVK 0.1** — 68060+/FPU minimal, non-conformant Vulkan-style CPU renderer with AGA and CyberGraphX RTG backends. See `AmigaVK/API-SUPPORT.md` for its exact scope.
- **AmigaFTP60** — separately maintained FTP server project included in this repository.

`PACKAGES.md` records package and executable SHA-256 identities. Binary archives and executables are distributed separately from the text-source checkout; no binary upload is implied by this repository index. `AMINET-SHA256SUMS.txt` covers every file in the AmiNet delivery, and `AMINET-VERIFICATION.txt` records its emulator tests and hardware-validation limits.

All projects retain their respective upstream and third-party licences. Hardware and emulator validation limits are documented per project rather than treated as universal runtime proof.
