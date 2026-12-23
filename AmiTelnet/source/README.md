# AmiTelnet 1.0.0

A small command-line Telnet client for AmigaOS 3.1 on 68040 and 68060 systems. It uses `bsdsocket.library` directly and does not require ixemul or an FPU.

## Run

Copy `AmiTelnet.exe` anywhere in your Amiga path, then open a Shell:

```text
AmiTelnet.exe hostname
AmiTelnet.exe -p 2323 hostname
AmiTelnet.exe -e hostname
```

Options:

- `-p port`: TCP port, 1–65535; default 23.
- `-e`: always echo typed characters locally, even when the server offers remote echo.
- `--help`: show command help.
- `--version`: show the version.
- Ctrl-C: disconnect and exit.

A working Amiga TCP/IP stack providing `bsdsocket.library` version 4 or newer is required. Host names are resolved through that stack. The client supports DNS, IPv4, Telnet IAC negotiation, ECHO, suppress-go-ahead, terminal type (`ANSI`), window size (80x24), escaped IAC bytes, and Ctrl-C. It is a terminal/Shell client, not a GUI or SSH client.

**Telnet sends passwords and session data without encryption. Use it only on trusted networks or for legacy systems.**

## Build

Use an `m68k-amigaos-gcc` cross-toolchain with Amiga NDK headers. From this source directory:

```sh
make NDK_INCLUDE=/path/to/m68k-amigaos/ndk-include
```

The build uses `-m68040 -msoft-float -noixemul`. The resulting Amiga HUNK executable runs on 68040 and 68060 and makes no FPU calls.

## Tests

With [volamos](https://github.com/pmprog/volamos) available:

```sh
make test VOLAMOS=/path/to/volamos NDK_INCLUDE=/path/to/m68k-amigaos/ndk-include
```

The tests cover fragmented Telnet negotiation, option replies, terminal-type subnegotiation, escaped bytes, input encoding, CLI validation, executable format, and a loopback TCP integration session. The integration test checks NAWS, terminal type, redirected console input, and data received from the server. It launches the client through an AmigaDOS redirection helper because volamos 0.28.0 does not correctly report host-pipe readiness through `WaitForChar`.

The delivered executable passed these tests in volamos as a 68040. Real-hardware testing with an Amiga TCP/IP stack is still recommended.

## Files

- `main.c`: Amiga console, socket, and command-line handling.
- `telnet.c`, `telnet.h`: testable Telnet protocol engine.
- `tests/`: protocol, CLI, loopback network, and AmigaDOS redirection tests.
- `LICENSE`: license for AmiTelnet.
