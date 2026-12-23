# AmigaFTP60

AmigaFTP60 1.0.0 is an original C++ FTP client and FTP server for classic AmigaOS, compiled for a Motorola 68060. It uses `bsdsocket.library` directly and AmigaDOS for local files and directories.

**Important:** this is plain FTP, not FTPS or SFTP. User names, passwords, commands, and file contents are unencrypted. Use it only on a trusted network or through a secure tunnel.

## What is included

- Interactive FTP client with passive and active IPv4 data connections.
- One-shot binary `get` and `put` commands for scripts and Shell use.
- Binary (`TYPE I`) and ASCII (`TYPE A`) transfers.
- ASCII conversion between local LF and network CRLF line endings.
- Single-session, read/write FTP server with a configurable AmigaDOS root.
- Passive server ports and active client `PORT` support.
- Directory listing, upload, download, append, delete, mkdir, rmdir, rename, size, and modification time.
- Root-jailed virtual paths and active/passive data-peer checks.
- Host-buildable sources, protocol unit tests, and end-to-end socket tests.
- AmigaOS Hunk executable, build instructions, and a PDF user guide.

All application source was written specifically for AmigaFTP60. No application source from another FTP program or project has been incorporated. The compiler, C++ runtime, AmigaOS NDK headers, and operating-system APIs are build/platform dependencies, not copied application code.

## Package layout

```text
AmigaFTP60/
├── AmigaFTP60                 68060 AmigaOS executable
├── Makefile                   Cross-build and host-test targets
├── README.md                  This technical document
├── BUILD-INFO.txt             Reproducible build and verification details
├── server.cfg.example         Commented server configuration
├── docs/
│   ├── AmigaFTP60_User_Guide.pdf
│   └── guide.html             Editable guide source
├── src/
│   ├── main.cpp               CLI, config parsing, interactive shell
│   ├── common.cpp/.hpp        Strings, IPv4/PORT tuples, virtual paths
│   ├── net.cpp/.hpp           Amiga/POSIX socket abstraction
│   ├── files.cpp/.hpp         AmigaDOS/POSIX file abstraction
│   ├── transfer.cpp/.hpp      Binary and ASCII data streams
│   ├── client.cpp/.hpp        FTP control replies and client operations
│   └── server.cpp/.hpp        FTP server state machine
└── tests/
    ├── test_protocol.cpp      Unit tests for parsers and path handling
    └── test_integration.py   Real client/server transfer tests
```

## Runtime requirements

- AmigaOS with a 68060 CPU; AmigaOS 3.x is the intended environment.
- A running TCP/IP stack providing `bsdsocket.library`, such as Roadshow or a compatible AmiTCP-family stack.
- Enough memory for the approximately 490 KiB executable, C++ runtime, transfer buffers, and directory listings.
- An FPU is not explicitly required by the build: `-m68881` is not used.
- `ixemul.library` is not required; the executable is linked with `-noixemul` (libnix).

Copy `AmigaFTP60` to a directory in the Amiga Shell path, or run it with its full path. Make sure the TCP/IP stack is online before starting either client or server.

## Quick start

### Download and upload without entering the interactive client

```text
AmigaFTP60 get 192.168.1.20 amiga secret pub/demo.lha DH0:Downloads/demo.lha
AmigaFTP60 put 192.168.1.20 amiga secret DH0:demo.lha pub/demo.lha
```

The default control port is 21. Add a port and optionally `active` or `passive`:

```text
AmigaFTP60 get 192.168.1.20 amiga secret readme.txt RAM:readme.txt 2121 passive
AmigaFTP60 put 192.168.1.20 amiga secret RAM:readme.txt readme.txt 2121 active
```

One-shot transfers default to passive mode and binary type.

### Interactive client

```text
AmigaFTP60 client
ftp[closed]> login 192.168.1.20 amiga secret
ftp> binary
ftp> ls
ftp> get pub/demo.lha DH0:Downloads/demo.lha
ftp> put DH0:notes.txt notes.txt
ftp> quit
```

Use `open HOST [PORT]` followed by `user NAME [PASSWORD]` if you prefer separate connection and authentication steps.

### Start a server

Create the exposed directory first, then run:

```text
AmigaFTP60 server ROOT=DH0:FTP USER=amiga PASS=change-me PORT=2121
```

Connect from another machine to port 2121. The server accepts one control session at a time. Press Ctrl+C to stop it.

For repeated use, copy `server.cfg.example` to `server.cfg`, edit it, and run:

```text
AmigaFTP60 server CONFIG=server.cfg
```

Command-line `KEY=VALUE` options override values loaded from the configuration file.

## Interactive command reference

| Command | Action |
|---|---|
| `open HOST [PORT]` | Connect and read the server greeting. |
| `login HOST USER PASS [PORT]` | Connect and authenticate in one step. |
| `user USER [PASS]` | Authenticate the current connection. |
| `passive` | Use PASV for subsequent transfers; default. |
| `active` | Use a local listener and PORT for subsequent transfers. |
| `binary` | Use `TYPE I`; default. |
| `ascii` | Use `TYPE A` and convert text newlines. |
| `pwd` | Print the remote working directory. |
| `cd PATH`, `cdup` | Change remote directory. |
| `ls [PATH]`, `dir [PATH]` | Detailed remote listing. |
| `nlist [PATH]` | Names-only remote listing. |
| `get REMOTE [LOCAL]` | Download; local name defaults to the remote leaf name. |
| `put LOCAL [REMOTE]` | Upload; remote name defaults to the local leaf name. |
| `append LOCAL [REMOTE]` | Append a local file to a remote file. |
| `size REMOTE` | Display the remote file size. |
| `delete REMOTE` | Delete a remote file. |
| `mkdir PATH`, `rmdir PATH` | Create or remove an empty remote directory. |
| `rename FROM TO` | Send RNFR followed by RNTO. |
| `quote COMMAND` | Send one raw FTP command and display its reply. |
| `status` | Show connection, data mode, and transfer type. |
| `close` | Close the control socket without sending QUIT. |
| `help` | Display commands. |
| `quit`, `bye`, `exit` | Send QUIT if connected and leave. |

Commands such as `cd` and `quote` consume the remainder of the line and can accept spaces. `get`, `put`, `append`, and `rename` use whitespace-separated arguments, so avoid spaces in those file names. For unambiguous scripting, avoid spaces in all FTP names.

## Server configuration

| Key | Default | Meaning |
|---|---:|---|
| `ROOT` | required | AmigaDOS directory exposed as virtual `/`. |
| `USER` | required unless anonymous | Exact, case-sensitive account name. |
| `PASS` | required unless anonymous | Password; `PASS=` explicitly allows an empty password. |
| `PORT` | `2121` | Control listen port. Set 21 for the standard FTP port. |
| `BIND` | `0.0.0.0` | Numeric IPv4 listen address. |
| `ADVERTISE` | automatic | IPv4 address sent in PASV replies; mainly for NAT. |
| `PASVMIN` | `50000` | First passive data port. |
| `PASVMAX` | `50100` | Last passive data port. |
| `ANONYMOUS` | `no` | Allow user `anonymous` with any password. |
| `TIMEOUT` | `300` | Idle control timeout, 30–86400 seconds. |

The passive range must be ordered, start at port 1024 or higher, and contain at most 1001 ports. Passive listeners bind to the local address used by the control connection. `ADVERTISE` changes only the address sent to the client; it does not create NAT forwarding.

Anonymous users receive the same read/write root access as the configured account. Do not enable anonymous mode on a writable directory exposed to an untrusted network.

## Server command support

| Area | Commands |
|---|---|
| Session | USER, PASS, QUIT, NOOP, SYST, FEAT, HELP, CLNT, STAT |
| Navigation | PWD/XPWD, CWD/XCWD, CDUP/XCUP |
| Data setup | PASV, PORT, TYPE A/I, STRU F, MODE S |
| Transfer | LIST, NLST, RETR, STOR, APPE |
| File operations | DELE, MKD/XMKD, RMD/XRMD, RNFR/RNTO, SIZE, MDTM |
| Compatibility | ALLO is accepted as a no-op; ABOR between commands closes prepared data state |
| Explicitly unavailable | REST, EPSV, IPv6, TLS/AUTH TLS, recursive operations |

The server sends `502` for unsupported commands. ABOR is not asynchronous because the server deliberately performs one operation at a time.

## Code details

### `common.cpp`: validation and protocol values

- Parses strict six-octet PASV/PORT tuples and dotted-quad IPv4 addresses without depending on optional resolver extensions.
- Formats PORT/PASV values in network order.
- Implements the multiline-safe reply metadata used by the client.
- Normalizes virtual paths, removes `.` and `..`, clamps parent traversal at virtual `/`, rejects volume/assign names (`:`), backslashes, control characters, overlong components, and oversized paths.
- Maps a validated virtual path to the configured AmigaDOS root. For example, root `DH0:FTP` plus `/docs/a.txt` becomes `DH0:FTP/docs/a.txt`.

### `net.cpp`: small portability layer

On AmigaOS it opens `bsdsocket.library` and calls its socket entry points. On a POSIX host it uses the equivalent sockets API. This conditional layer lets the same protocol state machines run in integration tests without replacing their logic.

Features include:

- Hostname resolution through `gethostbyname`.
- Non-blocking connect with a bounded wait and `SO_ERROR` verification.
- `WaitSelect` on AmigaOS and `select` on the host for readiness/timeouts.
- Listen, accept, peer/local address queries, complete sends, receive, half-close, and cleanup.

### `files.cpp`: local file semantics

AmigaOS builds use `Lock`, `Examine`, `ExNext`, `CreateDir`, `DeleteFile`, and `Rename`. A `FileInfoBlock` is allocated with `AllocDosObject`. Amiga `DateStamp` values are converted to Unix timestamps for LIST and MDTM formatting.

POSIX builds use `stat`, directory streams, and the corresponding file calls. The FTP server never receives an unvalidated local path from the client.

### `transfer.cpp`: data streams

- Uses a 16 KiB transfer buffer.
- Binary mode performs unchanged byte copies.
- ASCII upload normalizes LF, CRLF, and lone CR to network CRLF.
- ASCII download converts network CRLF and lone CR to local LF while preserving state across buffer boundaries.
- Waits up to 60 seconds for data readability during a transfer.
- Limits a client directory listing held in memory to 8 MiB.

### `client.cpp`: control and data sequencing

The client reads and validates three-digit replies, including multiline replies terminated by the matching `XYZ ` line. Password commands are masked in console output.

Passive transfer sequence:

```text
PASV -> 227 -> connect data socket -> RETR/STOR/LIST -> 125/150
     -> transfer -> close data -> 226
```

Active transfer sequence:

```text
listen on ephemeral port -> PORT -> 200 -> RETR/STOR/LIST -> 125/150
     -> accept data connection -> transfer -> close data -> 226
```

A failed download removes its partial local file. Local files are opened in binary mode; newline conversion is performed explicitly only for ASCII mode.

### `server.cpp`: session state

Each accepted control connection tracks authentication, current virtual directory, transfer type, rename source, and prepared passive/active data state. The listener remains available for the next session after the current client disconnects.

Security-related behavior:

- Every local operation starts with virtual-path normalization and root mapping.
- `PORT` must name the same IPv4 peer as the control connection and a port of 1024 or higher.
- A passive data connection must also come from the control peer.
- A failed new STOR removes the partial destination. APPE can leave appended bytes after a failed transfer.
- The server logs commands but masks PASS.
- Only one control session is served at a time; there is no process/thread creation.

## Building from source

Tested cross-compiler: AmigaDev `m68k-amigaos-g++` 16.2.1b (16.2-rc28). A compatible Amiga GCC toolchain with C++17, NDK, and libnix support is required.

With the compiler on `PATH`:

```sh
make amiga
```

Or set the compiler explicitly:

```sh
make amiga CROSS_CXX=/opt/amiga/bin/m68k-amigaos-g++
```

The link is equivalent to:

```sh
m68k-amigaos-g++ -std=c++17 -Os -m68060 -fomit-frame-pointer \
  -Wall -Wextra -Wpedantic -DAMIGAFTP60_VERSION=\"1.0.0\" \
  src/common.cpp src/net.cpp src/files.cpp src/transfer.cpp \
  src/client.cpp src/server.cpp src/main.cpp \
  -o AmigaFTP60 -noixemul
```

`-noixemul` is intentionally last. Do not replace it with an ixemul runtime unless you also retest the executable and install its additional runtime dependency.

## Tests

Build and run on a POSIX host with Python 3:

```sh
make test
```

The tests compile the same sources; only the small network and file abstraction branches differ.

Unit coverage:

- Virtual path normalization and traversal rejection.
- Amiga volume-root mapping.
- PORT/PASV tuple parsing and malformed values.
- IPv4 conversion and PWD quoting.

Integration coverage:

- Passive binary PUT and GET.
- Active binary PUT and GET.
- ASCII upload, APPE, and download.
- Interactive directory, rename, size, MDTM, and NOOP commands.
- Root confinement and rejection of cross-host active PORT.
- FEAT and NLST through an independent FTP test client.

The supplied executable was checked with `file` as an **AmigaOS loadseg()ble executable/binary** and its `help` command was successfully launched under vamos with 68K CPU emulation. Physical-Amiga testing and emulated network transfers have not been performed in this environment; final on-system network validation is still required, particularly with the chosen TCP/IP stack.

## Troubleshooting

### `Cannot open bsdsocket.library`

Start the TCP/IP stack and verify that networking works in another Amiga application. The program cannot start the stack for you.

### Passive transfers time out

Check that the PASV port range is free. For a server behind NAT, forward the control port and every passive port, and set `ADVERTISE` to the public IPv4 address. If the server has multiple interfaces, ensure the client can reach the address used by the control connection.

### Active transfers time out

Active FTP requires the remote server to connect back to the Amiga. Allow inbound access to the ephemeral local port or use passive mode. Active mode is often blocked by NAT and firewalls.

### A file changes size in ASCII mode

This is expected: CRLF and LF have different byte lengths. Use binary mode for archives, executables, images, audio, and Amiga binary data.

### Cannot delete or rename

Check that the file exists, is not a directory, and is not protected by AmigaDOS. RMD removes only empty directories. The FTP account has the same access to everything below ROOT; there is no read-only mode in version 1.0.0.

### Large files or listings

Classic AmigaDOS and the supplied metadata interface use 32-bit file sizes. Treat files approaching 4 GiB as unsupported until tested with your filesystem. Split extremely large directory listings or use a smaller directory if the 8 MiB client listing limit is reached.

## Process exit status

- `0`: command or transfer succeeded.
- `1`: runtime, connection, login, transfer, or server failure.
- `2`: invalid command-line usage or configuration.

## Version 1.0.0 limits

- IPv4 only; no EPSV or IPv6.
- Plain FTP only; no encryption.
- One server session and one transfer at a time.
- No REST/resume, recursive directory transfer, background transfer queue, or Workbench GUI.
- No read-only server role or per-user permission database.
- Physical-Amiga and emulated-network compatibility must be verified on the target system.
