# Amiga Node-Style Runtime, DOM, and Network Integration Design

Date: 2026-12-23
Status: Approved architecture

## Purpose

Extend the existing AmiJS, AmiWork, and AmiTelnet projects with a shared native network/event layer, Node-style JavaScript APIs, and an embeddable DOM engine with AGA and RTG rendering. The result targets AmigaOS 3.1 on full 68040 or 68060 systems with an FPU and MMU.

The implementation will be cross-compiled with GCC and delivered with complete source in the Google Drive `AmigaWork` folder. Every produced executable will also be committed and pushed to GitHub `KarlSheldon/AmigaWork` on every build.

## Goals

1. Provide one maintained network abstraction instead of independent AmiJS, AmiWork, and AmiTelnet socket implementations.
2. Keep AmiWork responsive during DNS, connection, download, and checkout operations.
3. Add documented Node-style modules and CommonJS loading to the existing MuJS engine.
4. Provide a native DOM tree, HTML subset parser, event dispatch, and lightweight renderer.
5. Integrate JavaScript execution and DOM previews into AmiWork without losing AGA/RTG display switching.
6. Preserve existing safety checks, emulator tests, executable formats, and no-ixemul operation.

## Compatibility boundaries

This is not a port of V8, the full Node.js distribution, npm, or a complete web browser. JavaScript remains single-threaded and cooperative on one MuJS state. Callback APIs use an event loop; they do not imply preemptive JavaScript threads.

The first release does not provide worker threads, cluster, npm dependency installation, full ECMAScript 2020, full HTML5 error recovery, CSS layout, image codecs, or complete browser compatibility. Unsupported APIs fail explicitly and are listed in the compatibility documentation.

The MMU is a target-system assumption. The runtime does not install an MMU manager, implement virtual memory, or require a specific MMU setup beyond the user's normal 68040/68060 support packages.

## Target and dependencies

- AmigaOS 3.1 V39 or later.
- Full Motorola 68040 or 68060 with FPU and MMU.
- Normal vendor 68040/68060 CPU and FPU support libraries.
- AGA for the existing custom-screen output, or Picasso96/CyberGraphX-compatible RTG through a public Workbench screen.
- `bsdsocket.library` v4 or later and a running TCP/IP stack.
- AmiSSL 6.x and a current CA certificate installation for HTTPS.
- Existing zlib and MiniZip sources for AmiWork archive extraction.
- GCC cross-toolchain supporting `-m68040 -m68881 -noixemul`.

No new dependency may require ixemul. Third-party code and notices remain separately identified and licensed.

## Source and component boundaries

Existing authoritative sources remain in the AmiJS, AmiWork, and AmiTelnet projects. Two new focused components are added:

- `AmiRuntime`: shared networking, event-loop, JavaScript runtime support, DOM, and rendering interfaces.
- `AmiDOM`: standalone DOM preview/test executable and examples.

Shared interfaces are separated into network, event loop, Node-style bindings, DOM, and graphics units. Each unit has a narrow C interface and host-testable parsing or state-machine code. Amiga library calls are isolated behind adapters so parser and API logic can be tested on the host.

## Shared network and event core

### Network contexts

Each application or JavaScript runtime owns a network context. The context tracks open sockets, DNS requests, timeouts, memory limits, and AmiSSL state. Global library bases in the existing programs are replaced by explicit ownership and balanced cleanup.

The core provides bounded TCP client/server operations, DNS lookup, connection state machines, streaming reads and writes, cancellation, and error reporting. It handles nonblocking and interrupted operations without spinning or repeatedly sleeping in the UI thread.

DNS runs through an isolated resolver task with its own library context and message port. Only completed address results cross back to the caller's event loop. A resolver failure produces an asynchronous error rather than freezing the UI.

### TLS and HTTP

HTTPS uses AmiSSL with TLS 1.2 or newer, CA-chain verification, SNI, and hostname verification. The HTTP parser handles status lines, bounded headers, content-length bodies, chunked bodies, trailers, EOF-delimited bodies, and malformed-input rejection.

Downloads stream to their destination rather than requiring the complete document in memory. AmiWork retains its existing download, extraction, and redirect limits. GitHub credentials are sent only to `api.github.com` and are never forwarded to redirect targets or written to logs.

### Event loop

A single event dispatcher combines socket readiness, timer expiry, resolver replies, console input, and Intuition messages. Amiga `bsdsocket` waiting and Exec signal handling are hidden behind the event adapter. Applications poll or wait through one interface rather than implementing separate loops.

JavaScript callbacks execute only between native state transitions. Native code returns to the dispatcher before invoking another callback, preventing recursive network callbacks and simplifying MuJS stack ownership. Cancellation and application shutdown close all owned resources before library teardown.

## AmiJS Node-style runtime

### CommonJS

The loader supports built-in modules, relative files, explicit Amiga paths, `index.js`, and a `package.json` main entry. Each module receives `module`, `exports`, `require`, `__filename`, and `__dirname`. The cache is installed before evaluation so circular dependencies return partial exports consistently.

Resolution rejects malformed paths and reports the original module name and resolved path in errors. Native built-ins are registered by name and share the runtime's event and network contexts.

### Initial modules and globals

- `process`: arguments, exit status, environment lookup, current directory, and platform information.
- `console`: formatted diagnostic output without binary-data truncation.
- `Buffer`: bounded binary allocation, byte access, string encoding, slicing, and concatenation.
- `EventEmitter`: registration, one-shot listeners, removal, emission, and listener errors.
- `fs`: synchronous file operations plus callback-based `readFile` and `writeFile` scheduled through the runtime.
- `path`: Amiga volume/directory handling and portable separators without silently applying POSIX semantics.
- `os`: CPU/FPU identification and memory information available through Exec.
- `url`: bounded parsing and formatting for HTTP and HTTPS URLs.
- `dns`: asynchronous IPv4 lookup.
- `net`: TCP connection, server, data, end, close, and error operations.
- `http` and `https`: request/get objects, request bodies, response headers/status, streaming data, completion, abort, and errors.
- Timers: timeout and interval registration, cancellation, and deterministic event-loop ordering.

Minimal readable/writable stream behavior is provided only where needed by files and networking. APIs outside the documented subset report an explicit unsupported-function error.

## DOM engine

### Tree and JavaScript bindings

A document owns every node created for it, including detached nodes. JavaScript wrappers are non-owning and keep their document alive through a registry reference; wrapper finalizers release only that reference. Nodes remain valid until their document has no live wrappers or the embedding application explicitly disposes it. Disposal invalidates all associated wrappers before freeing the tree.

The initial API includes `Document`, `Node`, `Element`, `Text`, and `Comment`; document creation; node insertion, removal, and replacement; attributes; parent/child traversal; text access; `getElementById`; tag/class lookup; and simple tag, ID, and class selectors.

Events support target dispatch, bubbling, listener removal, cancellation, and default-action suppression. Listener exceptions are reported without corrupting the tree or leaving locks held.

### HTML subset and documents

The parser accepts a bounded, documented HTML subset with elements, attributes, text, comments, void elements, the named entities `amp`, `lt`, `gt`, `quot`, and `apos`, plus decimal and hexadecimal numeric entities. It produces a native DOM tree and rejects input exceeding configured node, depth, attribute, or text limits. Unsupported markup is preserved as text or reported according to parser mode; it is never silently executed.

Network-loaded scripts and event attributes do not execute automatically in AmiWork. JavaScript runs only through an explicit user action or an embedding application's documented API call.

## AGA and RTG renderer

The renderer implements block and inline text layout, headings, paragraphs, lists, keyboard/mouse focus movement, scrolling, and dirty-region redraw. Activating a focused link emits a DOM event; no navigation occurs unless the embedding application explicitly handles that event. The renderer maps a small logical palette to the existing four-colour AGA screen and uses suitable pens on an RTG public screen.

Display switching recreates graphics resources while preserving the document, DOM tree, editor text, and runtime state. DOM code has no direct Intuition dependency; rendering consumes an immutable layout snapshot so DOM mutation and drawing errors remain isolated.

## AmiWork and AmiTelnet integration

AmiWork gains JavaScript execution, DOM loading/preview, asynchronous checkout progress, cancellation, and status reporting. Archive extraction is an incremental state machine that yields between entries and between bounded write chunks, so responsiveness does not end when downloading finishes. Existing compiler invocation and archive validation remain intact. Checkout and preview use the same network context and HTTPS policy.

AmiTelnet keeps its tested protocol parser while moving socket ownership, connection handling, and nonblocking I/O to the shared core. Its console behavior and Telnet negotiation remain compatible.

## Error handling and resource safety

Native APIs return structured status codes and bounded diagnostic text. JavaScript failures include stable error names and numeric codes where applicable. EventEmitter-based objects report asynchronous failures through `error` events; uncaught callback exceptions are reported and produce a nonzero script exit status.

Every open library, socket, resolver task, timer, file, TLS session, DOM wrapper, and graphics resource has one owner and a defined cleanup path. Initial per-runtime limits are 16 MiB for a Buffer or in-memory response, 32 KiB for HTTP response headers, 4 KiB for a URL, 10,000 DOM nodes, 256 levels of DOM depth, 64 attributes per element, and 4 MiB of DOM text. Streaming file downloads retain AmiWork's separate 512 MiB limit. Limits are checked before allocation, and exceeding one produces a bounded error rather than truncation. Partial downloads and build outputs are reported and are not described as successful results.

## Verification strategy

Each stage includes host unit tests and an Amiga cross-build. Parser, CommonJS resolution, EventEmitter, Buffer, URL, HTTP, DOM, and layout tests run on the host where practical. JavaScript integration tests run under the Amiga emulator with local TCP/HTTP fixtures and deterministic event scheduling.

Build verification checks warning-free compilation, Amiga HUNK output, required 68040/FPU instructions, and absence of an ixemul dependency. Existing AmiJS, AmiTelnet, and AmiWork regression suites must continue to pass.

AGA/RTG interaction, physical TCP/IP stack behavior, AmiSSL CA configuration, native compiler execution, and real 68040/68060 hardware behavior require target testing. Emulator results are not presented as physical-hardware guarantees.

## Delivery and acceptance criteria

Implementation proceeds in four verified stages:

1. Shared network/event core plus AmiTelnet and AmiWork migration.
2. AmiJS CommonJS and Node-style modules.
3. DOM engine, renderer, AmiDOM, and AmiWork integration.
4. Full regression testing, documentation, Google Drive delivery, and GitHub synchronization.

A stage is accepted only when its sources build successfully, its automated tests pass, and every generated executable is committed and pushed to GitHub. The final Google Drive `AmigaWork` package contains updated executables, complete source, examples, module/DOM compatibility documentation, dependency notes, a tested source ZIP, SHA-256 checksums, and verification results.

The final release is accepted when an Amiga script can load local and built-in modules, perform an asynchronous network request, construct and mutate a DOM, render it through the selected display adapter, and shut down cleanly; AmiWork can perform a responsive checkout; and all existing regression suites still pass.
