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
- **AmigaDrive 0.1** — native Google Drive connector and system-drive handler project for 68040+/FPU.
- **AmigaJSON 0.1** — JSON editor, datatype, query/validation support, and bounded Duktape scripting engine.
- **AmigaMarkdown 0.1** — Markdown/ASCII viewer and rendered datatype for AGA and RTG systems.
- **AmigaPDF 0.1** — PDF reader, editor, file-printer device, and rendered picture datatype.
- **AmigaSDL3 0.1** — bounded AmigaSDL3 compatibility implementation with AGA and RTG output.
- **AmigaWebTypes 0.1** — modern image, font, text, sound, video, Office, and SQLite datatype collection. DOCX/XLSX/PPTX/RTF render through `office.datatype`; legacy Office formats are recovery previews only.
- **AmigaX 0.1** — bounded X11-style server/compatibility project for AmigaOS 3.1+ with AGA and RTG output.
- **AmigaFTP60** — separately maintained FTP server project included in this repository.

`PACKAGES.md` records earlier package and executable SHA-256 identities. `GITHUB-SYNC-MANIFEST.md` and `GITHUB-SYNC-SHA256SUMS.txt` identify the ten current source/executable ZIP archives prepared for the `releases/` directory. A manifest entry alone does not claim that a binary archive is hosted; binary synchronization is complete only after the uploaded ZIP checksums are verified.

`AMINET-SHA256SUMS.txt` covers every file in the AmiNet delivery, and `AMINET-VERIFICATION.txt` records its emulator tests and hardware-validation limits.

All projects retain their respective upstream and third-party licences. Hardware and emulator validation limits are documented per project rather than treated as universal runtime proof.
