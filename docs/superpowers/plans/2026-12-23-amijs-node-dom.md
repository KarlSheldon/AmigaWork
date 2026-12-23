# AmiJS Node-Style Runtime and DOM Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Extend AmiJS with CommonJS, Node-style modules, asynchronous networking, a native DOM/HTML engine, and AGA/RTG rendering integrated with AmiWork.

**Architecture:** A new native AmiJS shell embeds unmodified MuJS and owns one cooperative runtime. CommonJS and Node-style modules call the shared AmiRuntime event/network interfaces; a separately owned DOM uses non-owning JavaScript wrappers and a display-independent layout engine.

**Tech Stack:** C99, MuJS 1.3.12, AmiRuntime, AmigaOS V39, GCC m68k, Python 3, volamos, Intuition AGA/RTG.

## Global Constraints

- Target full 68040/68060 with FPU and MMU on AmigaOS 3.1 V39.
- Use `-m68040 -m68881 -noixemul`; preserve the legacy soft-float engine only as a compatibility binary.
- JavaScript is single-threaded and cooperative; no V8, npm, worker threads, or full browser claim.
- Bound Buffers/responses to 16 MiB, DOMs to 10,000 nodes/256 depth/4 MiB text, and URLs to 4 KiB.
- Network-loaded scripts and event attributes never execute automatically.
- A document owns all its nodes; wrappers retain the document and never directly free nodes.
- Commit and push every generated executable on every build.

---

## File Map

- `AmiJS/amijs.c`: new native shell; upstream `mujs/main.c` remains available for differential tests.
- `AmiJS/runtime/js_runtime.[ch]`: MuJS state, event queue, uncaught errors, and shutdown.
- `AmiJS/runtime/module.[ch]`: CommonJS resolution/evaluation/cache.
- `AmiJS/runtime/buffer.c`, `events.c`, `timers.c`, `fs.c`, `path.c`, `process.c`: core modules.
- `AmiJS/runtime/net.c`, `http_js.c`: asynchronous network modules using AmiRuntime.
- `AmiRuntime/include/ami_dom.h`: native DOM interface.
- `AmiRuntime/src/dom.c`, `html.c`, `dom_js.c`, `layout.c`, `render_aga.c`: DOM, parser, bindings, layout, and display.
- `AmiDOM/main.c`: standalone preview/test executable.
- `AmiWork/source/ui.c`: JavaScript run and DOM preview commands.

### Task 1: Runtime Shell and CommonJS Loader

**Files:**
- Create: `AmiJS/amijs.c`, `AmiJS/runtime/js_runtime.h`, `AmiJS/runtime/js_runtime.c`
- Create: `AmiJS/runtime/module.h`, `AmiJS/runtime/module.c`
- Create: `AmiJS/tests/fixtures/modules/{main.js,answer.js,index.js,package.json}`
- Modify: `AmiJS/build.sh`

**Interfaces:**
- Produces: `ajr_create`, `ajr_run_file`, `ajr_step`, `ajr_close`, `ajm_resolve`, `ajm_require`.
- Module wrappers receive `module`, `exports`, `require`, `__filename`, and `__dirname`.

- [ ] **Step 1: Write failing JavaScript and driver tests**

```javascript
var answer = require('./fixtures/modules/answer.js');
var pkg = require('./fixtures/modules');
if (answer.value !== 42 || pkg.name !== 'ami-runtime') throw new Error('CommonJS failed');
if (require('./fixtures/modules/answer.js') !== answer) throw new Error('cache failed');
print('COMMONJS_TESTS_PASSED');
```

```python
result = run_guest("AmiJS/build/AmiJS.fpu.exe", ["AMIGASRC:tests/commonjs.js"], volumes=["AMIGASRC:AmiJS"])
assert result.returncode == 0
assert "COMMONJS_TESTS_PASSED" in result.stdout
```

- [ ] **Step 2: Run test to verify failure**

Run: `python AmiJS/tests/test_commonjs.py`
Expected: FAIL because relative paths, cache, and package entry resolution are missing.

- [ ] **Step 3: Implement resolution and evaluation**

```c
int ajm_require(js_State *J, const char *parent, const char *request) {
    char path[AJ_PATH_MAX];
    aj_module *module;
    if (!ajm_resolve(parent, request, path, sizeof(path))) {
        js_error(J, "Cannot resolve %s", request);
        return 0;
    }
    if (ajm_cache_get(J, path)) return 1;
    module = ajm_alloc(path);
    if (!module) {
        js_error(J, "Out of memory");
        return 0;
    }
    ajm_cache_put(J, module);
    if (!ajm_evaluate(J, module)) {
        ajm_cache_remove(J, path);
        ajm_free(module);
        return 0;
    }
    ajm_free(module);
    return 1;
}
```

Resolve built-ins first, then explicit Amiga paths, relative `.js`, `index.js`, and bounded `package.json` main values. Insert the cache entry before evaluation and keep MuJS calls inside protected calls.

- [ ] **Step 4: Run CommonJS and original engine tests**

Run: `python AmiJS/tests/test_commonjs.py` and the existing engine test command.
Expected: CommonJS, arithmetic, JSON, RegExp, closures, and launcher tests pass.

- [ ] **Step 5: Commit**

```bash
git add AmiJS
git commit -m "feat: add native AmiJS CommonJS runtime"
```

### Task 2: EventEmitter, Buffer, and Timers

**Files:**
- Create: `AmiJS/runtime/events.c`, `buffer.c`, `timers.c`
- Create: `AmiJS/tests/node_core.js`, `AmiJS/tests/test_node_core.py`

**Interfaces:**
- Produces: `ajn_install_events`, `ajn_install_buffer`, `ajn_install_timers`.
- Timer IDs use `ae_id`; listener and Buffer userdata are tagged for MuJS type checks.

- [ ] **Step 1: Write failing API tests**

```javascript
var EventEmitter = require('events').EventEmitter;
var emitter = new EventEmitter();
var value = 0;
emitter.on('data', function (n) { value += n; });
emitter.emit('data', 40);
emitter.emit('data', 2);
var b = Buffer.alloc(4);
b.writeUInt8(42, 0);
if (value !== 42 || b[0] !== 42 || Buffer.concat([b, b]).length !== 8) throw new Error('core API');
setTimeout(function () { print('NODE_CORE_TESTS_PASSED'); }, 5);
```

- [ ] **Step 2: Run test to verify failure**

Run: `python AmiJS/tests/test_node_core.py`
Expected: FAIL because `events`, `Buffer`, and timers are unavailable.

- [ ] **Step 3: Implement bounded native objects**

```c
void aj_emitter_emit(js_State *J) {
    aj_emitter *emitter = aj_check_emitter(J, 0);
    const char *name = js_tostring(J, 1);
    aj_listener *listener = emitter->first;
    while (listener) {
        aj_listener *next = listener->next;
        js_getregistry(J, listener->ref);
        js_pushundefined(J);
        js_copy(J, 1);
        js_copy(J, 2);
        if (js_pcall(J, 1)) aj_callback_error(J);
        js_pop(J, 1);
        if (listener->once) aj_listener_remove(emitter, listener);
        listener = next;
    }
    js_pushboolean(J, emitter->first != NULL);
}
```

Implement listener removal, one-shot listeners, binary-safe Buffer indexing/slicing/concatenation, overflow checks, and deterministic timer cancellation.

- [ ] **Step 4: Run core and leak/cancellation tests**

Run: `python AmiJS/tests/test_node_core.py`
Expected: `NODE_CORE_TESTS_PASSED` and clean shutdown after pending timers.

- [ ] **Step 5: Commit**

```bash
git add AmiJS
git commit -m "feat: add Node events Buffer and timers"
```

### Task 3: Process, Path, OS, and File Modules

**Files:**
- Create: `AmiJS/runtime/process.c`, `path.c`, `fs.c`
- Create: `AmiJS/tests/node_fs.js`, `AmiJS/tests/test_node_fs.py`

**Interfaces:**
- Produces: `process`, `path`, `os`, and `fs` built-ins; `fs.readFileSync`, `writeFileSync`, `readFile`, and `writeFile`.

- [ ] **Step 1: Write failing file/path tests**

```javascript
var fs = require('fs');
var path = require('path');
var file = 'TEST:ami-node/data.txt';
fs.writeFileSync(file, 'abc');
if (fs.readFileSync(file, 'utf8') !== 'abc') throw new Error('sync fs');
if (path.dirname(file) !== 'TEST:ami-node') throw new Error(path.dirname(file));
fs.readFile(file, 'utf8', function (err, data) {
    if (err || data !== 'abc') throw err || new Error('async fs');
    print('NODE_FS_TESTS_PASSED');
});
```

- [ ] **Step 2: Run test to verify failure**

Run: `python AmiJS/tests/test_node_fs.py`
Expected: FAIL on missing built-ins.

- [ ] **Step 3: Implement Amiga path and bounded I/O**

```c
int aj_read_file(const char *name, void **data, size_t *size, char *error, size_t error_size) {
    BPTR file = Open((CONST_STRPTR)name, MODE_OLDFILE);
    LONG count;
    if (!file) return aj_error(error, error_size, "Cannot open input");
    if (Seek(file, 0, OFFSET_END) < 0 || (*size = (size_t)Seek(file, 0, OFFSET_BEGINNING)) > AJ_BUFFER_LIMIT) {
        Close(file);
        return aj_error(error, error_size, "Invalid or oversized input");
    }
    *data = malloc(*size + 1U);
    if (!*data) { Close(file); return aj_error(error, error_size, "Out of memory"); }
    count = Read(file, *data, (LONG)*size);
    Close(file);
    if (count != (LONG)*size) { free(*data); return aj_error(error, error_size, "Short read"); }
    ((char *)*data)[*size] = 0;
    return 1;
}
```

Async callbacks are queued through the event runtime; no MuJS call occurs from a DOS callback or another task.

- [ ] **Step 4: Run file tests and verify binary data**

Run: `python AmiJS/tests/test_node_fs.py`
Expected: sync/async tests, embedded NUL Buffer tests, invalid-path tests, and cleanup pass.

- [ ] **Step 5: Commit**

```bash
git add AmiJS
git commit -m "feat: add Amiga Node process path and fs modules"
```

### Task 4: DNS, TCP, HTTP, and HTTPS JavaScript Modules

**Files:**
- Create: `AmiJS/runtime/net.c`, `http_js.c`
- Create: `AmiJS/tests/node_network.js`, `AmiJS/tests/test_node_network.py`

**Interfaces:**
- Consumes: `an_resolve_start`, `an_connect_start`, `ah_request`, `ah_poll`, `ah_cancel`.
- Produces: `dns.lookup`, `net.connect`, `net.createServer`, `http.request/get`, and HTTPS equivalents.

- [ ] **Step 1: Write failing local-fixture tests**

```javascript
var http = require('http');
http.get('http://127.0.0.1:18080/value', function (response) {
    var text = '';
    response.on('data', function (chunk) { text += chunk.toString(); });
    response.on('end', function () {
        if (response.statusCode !== 200 || text !== 'amiga') throw new Error('HTTP');
        print('NODE_NETWORK_TESTS_PASSED');
    });
}).on('error', function (err) { throw err; });
```

- [ ] **Step 2: Run test to verify failure**

Run: `python AmiJS/tests/test_node_network.py`
Expected: FAIL because network built-ins are absent.

- [ ] **Step 3: Implement protected event delivery**

```c
void aj_http_poll(js_State *J, aj_http_request *request) {
    int status = ah_poll(&request->operation);
    if (status == AMI_PENDING) return;
    js_getregistry(J, request->callback_ref);
    js_pushundefined(J);
    if (status != AMI_READY) {
        aj_push_error(J, request->operation.error);
        if (js_pcall(J, 1)) aj_callback_error(J);
    } else {
        aj_push_response(J, request);
        if (js_pcall(J, 0)) aj_callback_error(J);
    }
    js_pop(J, 1);
    aj_http_request_free(request);
}
```

Keep JavaScript object references alive until `end`, `close`, or `error`; route all callbacks through the main event queue and enforce the shared credential/TLS policy.

- [ ] **Step 4: Run TCP/HTTP/TLS failure and cancellation tests**

Run: `python AmiJS/tests/test_node_network.py`
Expected: data/end, malformed response, refused connection, TLS verification, abort, and clean shutdown tests pass.

- [ ] **Step 5: Commit and push runtime binaries**

```bash
git add AmiJS AmiRuntime
git commit -m "feat: add AmiJS network modules"
git push origin main
```

### Task 5: Native DOM Tree and Events

**Files:**
- Create: `AmiRuntime/include/ami_dom.h`, `AmiRuntime/src/dom.c`
- Create: `AmiRuntime/tests/test_dom.c`

**Interfaces:**
- Produces: `ad_document_create`, `ad_create_element`, `ad_create_text`, `ad_append`, `ad_remove`, `ad_set_attr`, `ad_get_element_by_id`, `ad_dispatch`, `ad_document_free`.
- JavaScript wrappers retain a document registry reference; only document disposal frees nodes.

- [ ] **Step 1: Write failing DOM tests**

```c
ad_document *doc = ad_document_create(100, 32);
ad_node *root = ad_create_element(doc, "main");
ad_node *text = ad_create_text(doc, "hello");
assert(ad_append(doc, root, text) == AD_OK);
assert(ad_set_attr(doc, root, "id", "start") == AD_OK);
assert(ad_get_element_by_id(doc, "start") == root);
assert(ad_dispatch(doc, root, "click") == AD_OK);
ad_remove(doc, text);
assert(text->parent == NULL);
ad_document_free(doc);
```

- [ ] **Step 2: Run test to verify failure**

Run: `python AmiRuntime/tests/test_runtime.py dom`
Expected: compilation FAIL because the DOM interface is absent.

- [ ] **Step 3: Implement ownership and event dispatch**

```c
AdResult ad_append(ad_document *doc, ad_node *parent, ad_node *child) {
    if (!valid_node(doc, parent) || !valid_node(doc, child) || child == doc->root) return AD_INVALID;
    if (is_ancestor(child, parent)) return AD_HIERARCHY;
    unlink_node(child);
    child->parent = parent;
    if (parent->last) parent->last->next = child;
    else parent->first = child;
    parent->last = child;
    return AD_OK;
}
```

Allocate nodes from the document owner, validate depth/count/text limits before allocation, implement target-to-root bubbling, listener cancellation, and wrapper invalidation on document disposal.

- [ ] **Step 4: Run DOM mutation and lifetime tests**

Run: `python AmiRuntime/tests/test_runtime.py dom`
Expected: cycle rejection, detached-node lifetime, event bubbling, attribute lookup, and disposal tests pass.

- [ ] **Step 5: Commit**

```bash
git add --sparse AmiRuntime
git commit -m "feat: add native Amiga DOM tree"
```

### Task 6: Bounded HTML Parser and MuJS Bindings

**Files:**
- Create: `AmiRuntime/src/html.c`, `AmiRuntime/src/dom_js.c`
- Create: `AmiRuntime/tests/test_html.c`, `AmiJS/tests/dom.js`

**Interfaces:**
- Produces: `ad_html_parse`, `ad_js_install`, and JavaScript `Document`, `Node`, `Element`, `Text`, and `Comment` bindings.

- [ ] **Step 1: Write failing parser and script tests**

```c
ad_document *doc = ad_document_create(1000, 256);
assert(ad_html_parse(doc, "<main id=start>Hello &amp; <b>Amiga</b><!--x--></main>") == AD_OK);
assert(ad_get_element_by_id(doc, "start") != NULL);
assert(ad_text_content(doc->root) != NULL);
ad_document_free(doc);
```

```javascript
var document = require('dom').parse('<main id="x">Hello <b>Amiga</b></main>');
document.getElementById('x').setAttribute('class', 'ready');
if (document.querySelector('#x').textContent.indexOf('Amiga') < 0) throw new Error('DOM');
print('DOM_JS_TESTS_PASSED');
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiRuntime/tests/test_runtime.py html` and `python AmiJS/tests/test_dom.py`
Expected: parser/binding symbols are absent.

- [ ] **Step 3: Implement explicit tokenizer states**

```c
AdResult ad_html_parse(ad_document *doc, const char *source) {
    ad_parser parser = { doc, source, 0, 0, AD_HTML_DATA };
    while (source[parser.offset]) {
        AdResult result = parser.state == AD_HTML_DATA ? consume_text(&parser) : consume_tag(&parser);
        if (result != AD_OK) return result;
        if (parser.depth > AD_MAX_DEPTH || doc->node_count >= AD_MAX_NODES) return AD_LIMIT;
    }
    return parser.depth == 0 ? AD_OK : AD_PARSE;
}
```

Support `amp`, `lt`, `gt`, `quot`, `apos`, decimal/hex entities, void elements, comments, and no automatic script execution.

- [ ] **Step 4: Run parser and wrapper-GC tests**

Run: `python AmiRuntime/tests/test_runtime.py html` and `python AmiJS/tests/test_dom.py`
Expected: malformed input, limit, selector, mutation, GC, and disposal tests pass.

- [ ] **Step 5: Commit**

```bash
git add AmiJS AmiRuntime
git commit -m "feat: add HTML parser and JavaScript DOM bindings"
```

### Task 7: Layout and AGA/RTG Renderer

**Files:**
- Create: `AmiRuntime/src/layout.c`, `AmiRuntime/src/render_aga.c`
- Create: `AmiDOM/main.c`, `AmiDOM/build.py`, `AmiDOM/examples/index.html`
- Create: `AmiRuntime/tests/test_layout.c`

**Interfaces:**
- Produces: `ad_layout_build`, `ad_layout_hit`, `ad_render`, `ad_layout_free`, and `AmiDOM.exe`.

- [ ] **Step 1: Write failing layout tests**

```c
ad_layout *layout = ad_layout_build(doc, 640, 256, 8);
assert(layout != NULL);
assert(ad_layout_hit(layout, 0, 0) != NULL);
assert(layout->height >= 256 || layout->scrollable);
ad_layout_free(layout);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiRuntime/tests/test_runtime.py layout`
Expected: layout interface is absent.

- [ ] **Step 3: Implement immutable layout snapshots**

```c
ad_layout *ad_layout_build(ad_document *doc, unsigned width, unsigned height, unsigned line_height) {
    ad_layout *layout;
    if (!doc || width < 16 || height < 16 || line_height < 8) return NULL;
    layout = calloc(1, sizeof(*layout));
    if (!layout) return NULL;
    layout->width = width;
    layout->height = height;
    layout->line_height = line_height;
    if (!layout_block(layout, doc->root, 0, 0)) {
        ad_layout_free(layout);
        return NULL;
    }
    return layout;
}
```

Render paragraphs, headings, lists, focus, links, scrolling, and dirty regions; link activation emits an event but performs no implicit navigation.

- [ ] **Step 4: Build AmiDOM and test display-state preservation**

Run: `python AmiDOM/build.py` and `python AmiRuntime/tests/test_runtime.py layout`
Expected: `AmiDOM.exe` is Amiga HUNK and layout tests pass.

- [ ] **Step 5: Commit and push the new executable**

```bash
git add --sparse AmiDOM AmiRuntime
git commit -m "feat: add Amiga DOM AGA RTG renderer"
git push origin main
```

### Task 8: AmiWork JavaScript and DOM Integration

**Files:**
- Modify: `AmiWork/source/ui.c`, `AmiWork/source/main.c`
- Create: `AmiWork/source/script_host.c`, `AmiWork/source/script_host.h`
- Create: `AmiWork/source/tests/test_script_host.c`

**Interfaces:**
- Produces: `script_host_start`, `script_host_poll`, `script_host_switch_display`, `script_host_close`.

- [ ] **Step 1: Write failing state-preservation tests**

```c
assert(script_host_start(&host, "TEST:script.js"));
assert(script_host_switch_display(&host, DISPLAY_AGA));
assert(host.runtime != NULL);
assert(strcmp(host.editor_text, saved_text) == 0);
script_host_close(&host);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiWork/source/tests/test_build.py`
Expected: compilation FAIL because the script host is absent.

- [ ] **Step 3: Add explicit Run and Preview commands**

```c
int script_host_start(ScriptHost *host, const char *path) {
    memset(host, 0, sizeof(*host));
    host->runtime = ajr_create(path);
    if (!host->runtime) return 0;
    host->active = 1;
    return 1;
}
```

Polling occurs in the existing UI wait loop. Preview parses into a DOM, layout, and renderer without executing network-loaded scripts.

- [ ] **Step 4: Run all AmiJS, AmiRuntime, and AmiWork regressions**

Run: `python AmiRuntime/tests/test_runtime.py all`
Run: `python AmiJS/tests/test_node_network.py`
Run: `python AmiWork/source/tests/test_build.py`
Expected: all tests pass and no original editor/compiler/archive behavior regresses.

- [ ] **Step 5: Commit and push**

```bash
git add AmiJS AmiRuntime AmiDOM AmiWork
git commit -m "feat: integrate JavaScript and DOM preview with AmiWork"
git push origin main
```

### Task 9: Runtime Documentation and Delivery

**Files:**
- Modify: `AmiJS/README.md`, `AmiWork/README.md`
- Create: `AmiRuntime/COMPATIBILITY.md`, `AmiDOM/README.md`, `AmiRuntime/VERIFICATION.txt`
- Create: `AmiRuntime/tests/test_release.py`

- [ ] **Step 1: Verify documented API names against tests**

Parse the documented built-in and DOM names and assert each has at least one successful runtime test; assert excluded Node/browser features are listed explicitly.

- [ ] **Step 2: Run the complete release suite**

Run: `python AmiRuntime/tests/test_release.py`
Expected: all original and new suites pass; every executable is Amiga HUNK with the required CPU/FPU build.

- [ ] **Step 3: Create tested source archives and checksums**

Package authoritative source without caches, tokens, build directories, or mailbox content; test every ZIP member CRC and record SHA-256 values.

- [ ] **Step 4: Commit, push, and prepare Drive artifacts**

```bash
git add --sparse AmiJS AmiRuntime AmiDOM AmiWork
git commit -m "release: AmiJS Node runtime and DOM engines"
git push origin main
```
