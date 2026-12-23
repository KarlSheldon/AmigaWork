# Amiga Shared Network and Event Foundation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a tested AmigaOS 3.1 event, TCP, TLS, HTTP, and asynchronous checkout foundation shared by AmiJS, AmiTelnet, AmiWork, and AmiMail.

**Architecture:** Pure C state machines and parsers sit behind small Amiga adapters. One explicit runtime owns timers, sockets, DNS work, and HTTP operations; applications poll it from their UI or console loop without global socket-library ownership.

**Tech Stack:** C99, GCC `m68k-amigaos-gcc`, AmigaOS V39, `bsdsocket.library` v4+, AmiSSL 6.x, Python 3 test drivers, volamos 0.28.0.

## Global Constraints

- Target AmigaOS 3.1 V39 with full 68040/68060, FPU, MMU, and vendor CPU support.
- Compile target code with `-std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul`.
- Use TLS 1.2+, CA verification, SNI, and hostname verification.
- Never forward Authorization to another host or place tokens in URLs/logs.
- Bound every URL, header, allocation, DNS result, and message queue.
- Do not require ixemul or a host C compiler.
- Commit and push every generated executable on every build.

---

## File Map

- `build_support/amiga.py`: locate the workspace GCC/volamos tools, compile Amiga binaries, and run guests.
- `AmiRuntime/include/ami_event.h`: timer queue and dispatcher interface.
- `AmiRuntime/src/event.c`: deterministic timer and callback queue.
- `AmiRuntime/include/ami_url.h`: bounded HTTP/HTTPS URL value and parser.
- `AmiRuntime/src/url.c`: URL parser and redirect resolver.
- `AmiRuntime/include/ami_http.h`: request/response parser and operation interface.
- `AmiRuntime/src/http_parse.c`: incremental response parser independent of sockets.
- `AmiRuntime/src/http.c`: asynchronous operation state machine over a transport interface.
- `AmiRuntime/src/amiga_net.c`: bsdsocket, DNS task, timer, and Exec signal adapter.
- `AmiRuntime/src/amiga_tls.c`: AmiSSL transport and certificate policy.
- `AmiRuntime/tests/test_*.c`: target-side unit and integration fixtures.
- `AmiRuntime/tests/test_runtime.py`: compile/run driver.
- `AmiTelnet/main.c`: replace private socket ownership with `AmiRuntime`.
- `AmiWork/source/http.c`, `archive.c`, `ui.c`: incremental download/extraction and cancellation.

### Task 1: Reusable Amiga Test Driver

**Files:**
- Create: `build_support/__init__.py`
- Create: `build_support/amiga.py`
- Create: `AmiRuntime/tests/test_build_support.py`

**Interfaces:**
- Produces: `compile_exe(output, sources, includes=(), libraries=(), extra=())`, `run_guest(exe, args=(), volumes=(), timeout=60)`, and `WORKSPACE`, `CC`, `OBJDUMP`, `VOLAMOS`.

- [ ] **Step 1: Write the failing test**

```python
from pathlib import Path
from build_support.amiga import CC, VOLAMOS, compile_exe

assert CC.name == "m68k-amigaos-gcc.exe"
assert VOLAMOS.name == "volamos.exe"
assert CC.is_file() and VOLAMOS.is_file()
```

- [ ] **Step 2: Run test to verify it fails**

Run: `python AmiRuntime/tests/test_build_support.py`
Expected: FAIL with `ModuleNotFoundError: build_support`.

- [ ] **Step 3: Implement the build helper**

```python
import os
from pathlib import Path
import subprocess

WORKSPACE = Path(os.environ.get("AMIGA_WORKSPACE", Path(__file__).resolve().parents[3]))
TOOLBIN = WORKSPACE / "tools/amiga-gcc/app/bin"
M68K = WORKSPACE / "tools/amiga-gcc/app/m68k-amigaos"
CC = TOOLBIN / "m68k-amigaos-gcc.exe"
OBJDUMP = TOOLBIN / "m68k-amigaos-objdump.exe"
VOLAMOS = WORKSPACE / "tools/volamos/volamos-v0.28.0-x86_64-pc-windows-gnu/volamos.exe"
CFLAGS = ["-std=c99", "-Wall", "-Wextra", "-Werror", "-O2", "-m68040", "-m68881", "-noixemul"]

def compile_exe(output, sources, includes=(), libraries=(), extra=()):
    output = Path(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    command = [str(CC), *CFLAGS, "-I", str(M68K / "include"), "-I", str(M68K / "ndk-include")]
    command += ["-I", str(path) for path in includes]
    command += [str(path) for path in sources]
    command += list(extra) + ["-L", str(M68K / "lib"), *libraries, "-o", str(output)]
    subprocess.run(command, check=True)
    return output

def run_guest(exe, args=(), volumes=(), timeout=60):
    command = [str(VOLAMOS), "--cpu", "68040", "--fpsp=full", "--sanitize"]
    command += [item for volume in volumes for item in ("-V", str(volume))]
    command += [str(Path(exe).resolve()), *map(str, args)]
    return subprocess.run(command, text=True, capture_output=True, timeout=timeout)
```

- [ ] **Step 4: Run test to verify it passes**

Run: `python AmiRuntime/tests/test_build_support.py`
Expected: exit 0 and both tool paths found.

- [ ] **Step 5: Commit**

```bash
git add --sparse build_support AmiRuntime/tests/test_build_support.py
git commit -m "test: add reusable Amiga build driver"
```

### Task 2: Deterministic Timer and Callback Queue

**Files:**
- Create: `AmiRuntime/include/ami_event.h`
- Create: `AmiRuntime/src/event.c`
- Create: `AmiRuntime/tests/test_event.c`
- Create: `AmiRuntime/tests/test_runtime.py`

**Interfaces:**
- Produces: `ae_init`, `ae_after`, `ae_cancel`, `ae_due`, `ae_step`, `ae_free`; callbacks receive `void *context` and return void.

- [ ] **Step 1: Write the failing C test**

```c
#include <assert.h>
#include <string.h>
#include "ami_event.h"
static int calls;
static void tick(void *ctx) { calls += *(int *)ctx; }
int main(void) {
    ae_loop loop;
    int one = 1;
    ae_id id;
    assert(ae_init(&loop, 8));
    id = ae_after(&loop, 25, tick, &one);
    assert(id != 0 && ae_due(&loop, 24) == 0);
    assert(ae_due(&loop, 25) == 1);
    ae_step(&loop, 25);
    assert(calls == 1 && ae_cancel(&loop, id) == 0);
    ae_free(&loop);
    return 0;
}
```

- [ ] **Step 2: Compile and run to verify failure**

Run: `python AmiRuntime/tests/test_runtime.py event`
Expected: compilation FAIL because `ami_event.h` is absent.

- [ ] **Step 3: Implement the queue**

```c
#include <stdlib.h>
#include <string.h>
#include "ami_event.h"

int ae_init(ae_loop *loop, unsigned capacity) {
    if (!loop || !capacity || capacity > AE_MAX_TIMERS) return 0;
    memset(loop, 0, sizeof(*loop));
    loop->items = calloc(capacity, sizeof(ae_timer));
    if (!loop->items) return 0;
    loop->capacity = capacity;
    loop->next_id = 1;
    return 1;
}

ae_id ae_after(ae_loop *loop, unsigned delay, ae_callback fn, void *ctx) {
    unsigned i;
    if (!loop || !fn) return 0;
    for (i = 0; i < loop->capacity; ++i) if (!loop->items[i].active) {
        ae_id id = loop->next_id++;
        if (!id) id = loop->next_id++;
        loop->items[i].id = id;
        loop->items[i].due = loop->now + delay;
        loop->items[i].fn = fn;
        loop->items[i].ctx = ctx;
        loop->items[i].active = 1;
        return id;
    }
    return 0;
}
```

Add fixed-capacity cancellation, absolute-deadline lookup, `ae_step` clock advancement, and safe cleanup; callbacks are copied before invocation so cancellation during a callback cannot access a freed slot.

- [ ] **Step 4: Run event tests and regressions**

Run: `python AmiRuntime/tests/test_runtime.py event`
Expected: `event tests passed` and exit 0.

- [ ] **Step 5: Commit**

```bash
git add --sparse build_support AmiRuntime
git commit -m "feat: add deterministic Amiga event queue"
```

### Task 3: URL and Incremental HTTP Parsing

**Files:**
- Create: `AmiRuntime/include/ami_url.h`, `AmiRuntime/include/ami_http.h`
- Create: `AmiRuntime/src/url.c`, `AmiRuntime/src/http_parse.c`
- Create: `AmiRuntime/tests/test_url.c`, `AmiRuntime/tests/test_http_parse.c`

**Interfaces:**
- Produces: `au_parse`, `au_redirect`, `ahp_init`, `ahp_feed`, `ahp_finish`, `ahp_free`.
- `ahp_feed` consumes arbitrary byte boundaries and reports `AHP_MORE`, `AHP_DONE`, or `AHP_ERROR`.

- [ ] **Step 1: Write parser tests**

```c
#include <assert.h>
#include <string.h>
#include "ami_url.h"
#include "ami_http.h"
int main(void) {
    ami_url url;
    ahp parser;
    const char *a = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhe";
    const char *b = "llo";
    assert(au_parse("https://example.com:443/a?q=1", &url));
    assert(!au_parse("http://example.com:0/", &url));
    assert(ahp_init(&parser, 1024, 1024));
    assert(ahp_feed(&parser, a, strlen(a)) == AHP_MORE);
    assert(ahp_feed(&parser, b, strlen(b)) == AHP_DONE);
    assert(parser.status == 200 && parser.body_size == 5);
    assert(memcmp(parser.body, "hello", 5) == 0);
    ahp_free(&parser);
    return 0;
}
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiRuntime/tests/test_runtime.py parse`
Expected: compilation FAIL because parser files are absent.

- [ ] **Step 3: Implement bounded parsing**

```c
int au_parse(const char *text, ami_url *out) {
    const char *host, *end, *path;
    unsigned long port = 443;
    if (!text || !out) return 0;
    if (!strncmp(text, "https://", 8)) { host = text + 8; }
    else if (!strncmp(text, "http://", 7)) { host = text + 7; port = 80; }
    else return 0;
    end = host;
    while (*end && *end != '/' && *end != ':') ++end;
    if (end == host || (size_t)(end - host) >= sizeof(out->host)) return 0;
    memset(out, 0, sizeof(*out));
    memcpy(out->host, host, (size_t)(end - host));
    path = strchr(end, '/');
    if (!path) path = "/";
    if (strlen(path) >= sizeof(out->path)) return 0;
    strcpy(out->path, path);
    out->port = (unsigned short)port;
    out->tls = strncmp(text, "https://", 8) == 0;
    return 1;
}
```

Add strict decimal port parsing, host validation, content-length/chunked states, trailer termination, EOF bodies, and rejection before any fixed buffer is exceeded.

- [ ] **Step 4: Run parser tests**

Run: `python AmiRuntime/tests/test_runtime.py parse`
Expected: `parse tests passed` and exit 0.

- [ ] **Step 5: Commit**

```bash
git add --sparse AmiRuntime
git commit -m "feat: add bounded URL and HTTP parsers"
```

### Task 4: Asynchronous Transport and AmiSSL

**Files:**
- Create: `AmiRuntime/include/ami_net.h`
- Create: `AmiRuntime/src/amiga_net.c`, `AmiRuntime/src/amiga_tls.c`, `AmiRuntime/src/http.c`
- Create: `AmiRuntime/tests/test_http_state.c`

**Interfaces:**
- Produces: `an_open`, `an_close`, `an_connect_start`, `an_poll`, `an_read`, `an_write`, `an_resolve_start`, `ah_request`, `ah_poll`, `ah_cancel`.
- Transport callbacks use `AMI_WANT_READ`, `AMI_WANT_WRITE`, `AMI_EOF`, and bounded positive byte counts.

- [ ] **Step 1: Write state-machine tests with a mock transport**

```c
#include <assert.h>
#include "ami_http.h"
int main(void) {
    ah_operation op;
    mock_transport transport;
    mock_init(&transport);
    mock_queue_read(&transport, "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\n\r\n");
    assert(ah_request(&op, &transport.io, "https://example.com/resource", "GET", NULL, 0));
    while (ah_poll(&op) == AMI_PENDING) mock_advance(&transport);
    assert(op.status == 204 && op.error == 0);
    ah_cancel(&op);
    mock_free(&transport);
    return 0;
}
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiRuntime/tests/test_runtime.py http`
Expected: compilation FAIL because the operation interface is absent.

- [ ] **Step 3: Implement explicit ownership and state transitions**

```c
static int valid_method(const char *method) {
    return method && (!strcmp(method, "GET") || !strcmp(method, "POST") ||
                      !strcmp(method, "PATCH") || !strcmp(method, "DELETE"));
}

static void *ami_memdup(const void *src, size_t size) {
    void *copy = malloc(size ? size : 1U);
    if (copy && size) memcpy(copy, src, size);
    return copy;
}

int ah_request(ah_operation *op, const ami_transport *io, const char *url,
               const char *method, const void *body, size_t body_size) {
    memset(op, 0, sizeof(*op));
    op->io = io;
    op->state = AH_RESOLVE;
    if (!au_parse(url, &op->url)) return 0;
    if (!valid_method(method) || body_size > AH_BODY_LIMIT) return 0;
    if (body_size && !(op->body = ami_memdup(body, body_size))) return 0;
    op->body_size = body_size;
    op->method = method;
    return 1;
}
```

Implement resolver/connect/TLS/write/read/final states, one cleanup entry point, `SSL_ERROR_WANT_READ/WRITE`, and AmiSSL peer/SNI/hostname checks. The DNS task opens its own bsdsocket library and returns only IPv4 bytes through a message port.

- [ ] **Step 4: Run mock and cleanup tests**

Run: `python AmiRuntime/tests/test_runtime.py http`
Expected: `http tests passed`, including cancellation in every state.

- [ ] **Step 5: Commit**

```bash
git add --sparse AmiRuntime
git commit -m "feat: add asynchronous Amiga HTTP transport"
```

### Task 5: Migrate AmiTelnet Without Protocol Regressions

**Files:**
- Modify: `AmiTelnet/main.c:1-243`
- Create: `AmiTelnet/tests/test_network_integration.py`
- Reuse: `AmiTelnet/telnet.c`, `AmiTelnet/telnet.h`

**Interfaces:**
- Consumes: `an_open`, `an_connect_start`, `an_poll`, `an_read`, `an_write`, `an_close`.
- Preserves: `tn_receive`, `tn_encode_input`, CLI options, and Telnet negotiation.

- [ ] **Step 1: Add a failing ownership test**

```python
source = Path("AmiTelnet/main.c").read_text()
assert "an_open(&client.network)" in source
assert "OpenLibrary((CONST_STRPTR)\"bsdsocket.library\"" not in source
assert "Delay(1)" not in source
```

- [ ] **Step 2: Run test to verify failure**

Run: `python AmiTelnet/tests/test_network_integration.py`
Expected: FAIL on private bsdsocket ownership and delay polling.

- [ ] **Step 3: Replace the private loop**

```c
if (!an_open(&client.network)) goto cleanup;
if (!an_connect_start(&client.network, hostname, port)) goto cleanup;
while ((state = an_poll(&client.network)) == AMI_PENDING) {
    if (interrupted()) goto cleanup;
}
if (state != AMI_READY) goto cleanup;
while ((count = an_read(&client.network, network, sizeof(network))) > 0) {
    if (tn_receive(&telnet, network, (size_t)count, display_sink, reply_sink, &client))
        goto cleanup;
}
```

Retain nonblocking console input through the runtime wait mask and use queued writes for Telnet replies.

- [ ] **Step 4: Run all AmiTelnet tests and build**

Run: `python AmiTelnet/tests/test_build.py` and `python AmiTelnet/tests/test_network_integration.py`
Expected: protocol and CLI suites pass; `AmiTelnet.exe` is Amiga HUNK.

- [ ] **Step 5: Commit and push the executable**

```bash
git add AmiTelnet AmiRuntime
git commit -m "refactor: migrate AmiTelnet to shared networking"
git push origin main
```

### Task 6: Incremental AmiWork Checkout and Extraction

**Files:**
- Modify: `AmiWork/source/http.c`, `AmiWork/source/archive.c`, `AmiWork/source/ui.c`
- Create: `AmiWork/source/checkout.h`, `AmiWork/source/checkout.c`
- Modify: `AmiWork/source/tests/test_http.c`, `AmiWork/source/tests/test_archive.c`, `AmiWork/source/tests/test_build.py`, `AmiWork/source/tests/test_cli.py`

**Interfaces:**
- Produces: `checkout_start`, `checkout_poll`, `checkout_cancel`, `checkout_free` with `CHECKOUT_DOWNLOAD`, `CHECKOUT_EXTRACT`, `CHECKOUT_DONE`, and `CHECKOUT_ERROR`.
- Consumes: `ah_request`, `ah_poll`, existing archive validation.

- [ ] **Step 1: Write failing incremental extraction tests**

```c
assert(checkout_start(&job, "owner/repo", "TEST:out"));
while (checkout_poll(&job) == CHECKOUT_EXTRACT) {
    assert(job.entries_done <= job.entries_total);
    assert(job.bytes_this_slice <= 65536U);
}
assert(job.state == CHECKOUT_DONE);
checkout_cancel(&job);
checkout_free(&job);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiWork/source/tests/test_build.py`
Expected: compilation FAIL because `checkout_*` does not exist.

- [ ] **Step 3: Implement yielding checkout states**

```c
CheckoutState checkout_poll(Checkout *job) {
    if (!job || job->cancelled) return CHECKOUT_ERROR;
    if (job->state == CHECKOUT_DOWNLOAD) {
        int status = ah_poll(&job->http);
        if (status == AMI_PENDING) return CHECKOUT_DOWNLOAD;
        if (status != AMI_READY) return fail_checkout(job);
        job->state = CHECKOUT_EXTRACT;
    }
    return archive_extract_slice(&job->archive, 64, 65536U);
}
```

UI polling uses the window signal plus runtime timer mask; Cancel closes the active HTTP operation and preserves editor text. Port both Python test drivers to `build_support.amiga` so they run from this repository with `AMIGA_WORKSPACE` pointing to the external toolchain workspace.

- [ ] **Step 4: Run regressions and executable inspection**

Run: `python AmiWork/source/tests/test_build.py`
Expected: all editor, HTTP, archive, build, CLI, HUNK, and FPU checks pass.

- [ ] **Step 5: Commit and push**

```bash
git add AmiWork AmiRuntime
git commit -m "feat: make AmiWork checkout incremental"
git push origin main
```

### Task 7: Foundation Release Verification

**Files:**
- Create: `AmiRuntime/README.md`, `AmiRuntime/VERIFICATION.txt`
- Create: `AmiRuntime/build.py`
- Create: `AmiRuntime/tests/test_release.py`

**Interfaces:**
- Produces: one command that builds every runtime consumer and verifies executable format and FPU instructions.

- [ ] **Step 1: Add release assertions**

```python
from build_support.amiga import OBJDUMP
import subprocess
for exe in ["AmiTelnet/AmiTelnet.exe", "AmiWork/AmiWork.exe"]:
    result = subprocess.run([str(OBJDUMP), "-f", exe], text=True, capture_output=True, check=True)
    assert "file format amiga" in result.stdout
```

- [ ] **Step 2: Run the complete verification**

Run: `python AmiRuntime/tests/test_release.py`
Expected: all runtime, Telnet, and AmiWork tests pass with no failed executables.

- [ ] **Step 3: Document implemented behavior and target-only checks**

Record exact test output, dependency versions, cancellation semantics, and the need for physical TCP/IP, AmiSSL, AGA, RTG, and 68040/68060 testing.

- [ ] **Step 4: Commit and push all binaries**

```bash
git add --sparse AmiRuntime AmiTelnet AmiWork
git commit -m "release: verify shared Amiga network foundation"
git push origin main
```
