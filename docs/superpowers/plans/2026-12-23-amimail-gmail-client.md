# AmiMail Native Gmail Client Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a standalone AmigaOS 3.1 Gmail client with OAuth PKCE, mailbox/thread/draft/attachment operations, local caching, and AGA/RTG UI.

**Architecture:** Native C protocol modules sit above AmiRuntime HTTP/TLS. A mailbox application state machine owns asynchronous operations and cache data; Intuition rendering remains separate and preserves state across display switches.

**Tech Stack:** C99, GCC m68k, AmiRuntime, AmiSSL 6.x, Gmail API v1, OAuth 2.0 PKCE, Python 3, volamos, Intuition.

## Global Constraints

- Target full 68040/68060 with FPU/MMU and AmigaOS 3.1 V39.
- Build with `-std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul`.
- Use only external-browser desktop OAuth with loopback redirect and PKCE S256; never use OOB or Gmail device flow.
- Request only `https://www.googleapis.com/auth/gmail.modify`; no permanent deletion.
- Never commit credentials, tokens, mailbox content, or test accounts.
- Limit in-memory JSON to 16 MiB, raw RFC 2822 messages to 12 MiB, displayed text to 2 MiB, decoded outgoing attachments to 8 MiB total, and cache to 64 MiB/2,000 records.
- Commit and push every generated executable on every build.

---

## File Map

- `AmiMail/src/codec.[ch]`, `json.[ch]`: URL/Base64URL/UTF-8/RFC 2047 codecs and bounded JSON.
- `AmiMail/src/oauth.[ch]`: PKCE, state, loopback callback, token exchange/refresh/revoke.
- `AmiMail/src/mime.[ch]`: Gmail payload decoding, HTML-to-text, RFC 2822 composer.
- `AmiMail/src/gmail.[ch]`: typed API requests and response decoders.
- `AmiMail/src/cache.[ch]`: bounded local metadata/body cache.
- `AmiMail/src/app.[ch]`: mailbox state, operations, cancellation, and retries.
- `AmiMail/src/ui.[ch]`, `display.[ch]`, `main.c`: AGA/RTG interface and executable.
- `AmiMail/tests/fixtures`: synthetic OAuth/Gmail/MIME inputs with no personal data.
- `AmiMail/build.py`: GCC build and executable inspection.

### Task 1: Codecs and Bounded JSON

**Files:**
- Create: `AmiMail/src/codec.h`, `codec.c`, `json.h`, `json.c`
- Create: `AmiMail/tests/test_codec.c`, `test_json.c`, `test_protocol.py`

**Interfaces:**
- Produces: `am_b64url_encode`, `am_b64url_decode`, `am_form_encode`, `am_utf8_validate`, `am_json_parse`, `am_json_get`, `am_json_free`.

- [ ] **Step 1: Write failing codec and JSON tests**

```c
#include <assert.h>
#include <string.h>
#include "codec.h"
#include "json.h"
int main(void) {
    char out[64];
    const char *json = "{\"id\":\"m1\",\"ok\":true}";
    am_json doc;
    assert(am_b64url_encode((const unsigned char *)"hello", 5, out, sizeof(out)) > 0);
    assert(strcmp(out, "aGVsbG8") == 0);
    assert(am_form_encode("a b+c", out, sizeof(out)) > 0);
    assert(strcmp(out, "a+b%2Bc") == 0);
    assert(am_json_parse(&doc, json, strlen(json), 32));
    assert(strcmp(am_json_get(&doc, "id").string, "m1") == 0);
    am_json_free(&doc);
    return 0;
}
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py codec`
Expected: compilation FAIL because codec and JSON files are absent.

- [ ] **Step 3: Implement overflow-checked primitives**

```c
int am_b64url_encode(const unsigned char *src, size_t size, char *out, size_t capacity) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    size_t i = 0, used = 0;
    if ((!src && size) || !out) return -1;
    while (i < size) {
        size_t remain = size - i;
        unsigned value = (unsigned)src[i++] << 16;
        if (remain > 1) value |= (unsigned)src[i++] << 8;
        if (remain > 2) value |= src[i++];
        if (used + 5U > capacity) return -1;
        out[used++] = alphabet[(value >> 18) & 63U];
        out[used++] = alphabet[(value >> 12) & 63U];
        if (remain > 1) out[used++] = alphabet[(value >> 6) & 63U];
        if (remain > 2) out[used++] = alphabet[value & 63U];
    }
    if (used + 1U > capacity) return -1;
    out[used] = 0;
    return (int)used;
}
```

Add strict decoding, UTF-8 replacement, form escaping, JSON escape/surrogate handling, and depth/size checks before allocation.

- [ ] **Step 4: Run valid and malformed-input tests**

Run: `python AmiMail/tests/test_protocol.py codec`
Expected: RFC vectors, embedded NUL, bad padding, bad UTF-8, deep JSON, and oversized JSON cases pass.

- [ ] **Step 5: Commit**

```bash
git add --sparse AmiMail
git commit -m "feat: add AmiMail codecs and JSON parser"
```

### Task 2: OAuth PKCE and Loopback Authorization

**Files:**
- Create: `AmiMail/src/oauth.h`, `oauth.c`
- Create: `AmiMail/tests/test_oauth.c`, `fixtures/oauth_success.json`

**Interfaces:**
- Produces: `am_oauth_begin`, `am_oauth_url`, `am_oauth_callback`, `am_oauth_exchange`, `am_oauth_refresh`, `am_oauth_revoke`, `am_token_load`, `am_token_save`.

- [ ] **Step 1: Write failing PKCE/state tests**

```c
am_oauth_session session;
am_oauth_config config = { "test-client", "", "https://www.googleapis.com/auth/gmail.modify" };
assert(am_oauth_begin(&session, &config, fixed_random));
assert(strcmp(session.challenge, "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM") == 0);
assert(!am_oauth_callback(&session, "/?code=abc&state=wrong"));
assert(am_oauth_callback(&session, session.valid_callback));
assert(am_oauth_exchange(&session));
assert(session.tokens.access_token[0] && session.tokens.refresh_token[0]);
```

Use the RFC 7636 verifier `dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk` as the fixed test vector.

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py oauth`
Expected: OAuth symbols are absent.

- [ ] **Step 3: Implement PKCE and exact state validation**

```c
int am_oauth_challenge(const char *verifier, char *out, size_t capacity) {
    unsigned char digest[32];
    if (!verifier || strlen(verifier) < 43 || strlen(verifier) > 128) return 0;
    SHA256((const unsigned char *)verifier, strlen(verifier), digest);
    return am_b64url_encode(digest, sizeof(digest), out, capacity) > 0;
}

int am_oauth_callback(am_oauth_session *session, const char *path) {
    char state[AM_STATE_SIZE], code[AM_CODE_SIZE];
    if (!parse_callback(path, state, sizeof(state), code, sizeof(code))) return 0;
    if (strcmp(state, session->state) != 0) return 0;
    strcpy(session->code, code);
    return 1;
}
```

Bind only `127.0.0.1`, reject non-loopback peers, never log callback URLs, use HTTPS token exchange, and write tokens through a protected temporary file.

- [ ] **Step 4: Run loopback, refresh, revoke, and redaction tests**

Run: `python AmiMail/tests/test_protocol.py oauth`
Expected: wrong state, denied consent, expired token, invalid grant, revoke, and token-file redaction tests pass.

- [ ] **Step 5: Commit**

```bash
git add AmiMail
git commit -m "feat: add native Gmail OAuth PKCE flow"
```

### Task 3: MIME Reading and RFC 2822 Composition

**Files:**
- Create: `AmiMail/src/mime.h`, `mime.c`
- Create: `AmiMail/tests/test_mime.c`, `fixtures/message_full.json`, `fixtures/message_html.json`

**Interfaces:**
- Produces: `am_message_decode`, `am_message_text`, `am_message_free`, `am_compose`, `am_reply_headers`, `am_compose_free`.

- [ ] **Step 1: Write failing decode/compose tests**

```c
    static const char fixture_json[] = "{\"id\":\"m1\",\"payload\":{\"mimeType\":\"text/plain\",\"body\":{\"data\":\"SGVsbG8gQW1pZ2EK\"}}}";
    am_message message;
am_composer composer;
assert(am_message_decode(&message, fixture_json, strlen(fixture_json)));
assert(strcmp(am_message_text(&message), "Hello Amiga\n") == 0);
assert(am_compose(&composer, "to@example.com", "Subject", "Body\n", NULL, 0));
assert(strstr(composer.raw, "To: to@example.com\r\n") != NULL);
assert(strstr(composer.raw, "Content-Type: text/plain; charset=UTF-8\r\n") != NULL);
am_compose_free(&composer);
am_message_free(&message);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py mime`
Expected: MIME functions are absent.

- [ ] **Step 3: Implement bounded payload traversal and composer**

```c
int am_compose_text(am_composer *out, const am_headers *headers, const void *body, size_t size) {
    am_buffer raw = {0};
    if (!headers || size > AM_TEXT_LIMIT) return 0;
    if (!am_buffer_append(&raw, "MIME-Version: 1.0\r\n", 19)) goto fail;
    if (!append_headers(&raw, headers) || !append_encoded_text(&raw, body, size)) goto fail;
    if (raw.size > AM_RAW_LIMIT) goto fail;
    out->raw = raw.data;
    out->size = raw.size;
    return 1;
fail:
    am_buffer_free(&raw);
    return 0;
}
```

Prefer text/plain, safely convert HTML-only parts, decode RFC 2047, build `In-Reply-To`/`References`, and stream attachment encoding within the 12 MiB raw limit.

- [ ] **Step 4: Run multipart, Unicode, malformed, and size tests**

Run: `python AmiMail/tests/test_protocol.py mime`
Expected: multipart/alternative/mixed, encoded headers, HTML entities, attachments, and oversized input tests pass.

- [ ] **Step 5: Commit**

```bash
git add AmiMail
git commit -m "feat: add Gmail MIME decoding and composition"
```

### Task 4: Typed Gmail API Operations

**Files:**
- Create: `AmiMail/src/gmail.h`, `gmail.c`
- Create: `AmiMail/tests/test_gmail.c`, `fixtures/threads_list.json`, `fixtures/labels.json`

**Interfaces:**
- Produces: `ag_threads_list`, `ag_thread_get`, `ag_message_modify`, `ag_message_trash`, `ag_labels_list`, `ag_draft_save`, `ag_draft_send`, `ag_attachment_get`, `ag_cancel`.

- [ ] **Step 1: Write failing request and response tests**

```c
ag_client client;
ag_operation operation;
assert(ag_client_init(&client, &http, &tokens));
assert(ag_threads_list(&client, &operation, "INBOX", NULL, 25));
assert(strcmp(operation.request.method, "GET") == 0);
assert(strcmp(operation.request.host, "gmail.googleapis.com") == 0);
assert(strstr(operation.request.path, "maxResults=25") != NULL);
mock_response_json(&operation, threads_list_fixture);
assert(ag_poll(&operation) == AG_DONE);
assert(operation.result.threads.count == 2);
ag_cancel(&operation);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py gmail`
Expected: Gmail API functions are absent.

- [ ] **Step 3: Implement endpoint construction and credential policy**

```c
int ag_send_request(ag_operation *op, const char *method, const char *path,
                    const void *body, size_t size) {
    if (!valid_gmail_path(path) || size > AM_JSON_LIMIT) return 0;
    snprintf(op->request.url, sizeof(op->request.url), "https://gmail.googleapis.com%s", path);
    snprintf(op->request.authorization, sizeof(op->request.authorization), "Bearer %s", op->client->tokens.access_token);
    return ah_request(&op->http, &op->client->transport, op->request.url, method, body, size);
}
```

Refresh once on HTTP 401, honor bounded Retry-After/backoff for idempotent requests, never resend after ambiguous send failure, and decode only expected schema fields.

- [ ] **Step 4: Run list/get/modify/draft/send/attachment tests**

Run: `python AmiMail/tests/test_protocol.py gmail`
Expected: pagination, expired token, rate limit, malformed response, attachment streaming, cancellation, and no-auto-resend tests pass.

- [ ] **Step 5: Commit**

```bash
git add AmiMail
git commit -m "feat: add typed Gmail API client"
```

### Task 5: Bounded Local Cache

**Files:**
- Create: `AmiMail/src/cache.h`, `cache.c`
- Create: `AmiMail/tests/test_cache.c`

**Interfaces:**
- Produces: `am_cache_open`, `am_cache_put_meta`, `am_cache_put_body`, `am_cache_get`, `am_cache_clear`, `am_cache_close`.

- [ ] **Step 1: Write failing eviction and safety tests**

```c
am_cache cache;
assert(am_cache_open(&cache, "TEST:mail-cache", 1024, 2));
assert(am_cache_put_meta(&cache, &first));
assert(am_cache_put_meta(&cache, &second));
assert(am_cache_put_meta(&cache, &third));
assert(am_cache_get(&cache, first.id).status == AM_CACHE_MISS);
assert(am_cache_get(&cache, third.id).status == AM_CACHE_HIT);
assert(am_cache_clear(&cache));
am_cache_close(&cache);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py cache`
Expected: cache interface is absent.

- [ ] **Step 3: Implement atomic records and LRU eviction**

```c
int am_cache_put_body(am_cache *cache, const char *id, const void *body, size_t size) {
    char temporary[AM_PATH_MAX], final[AM_PATH_MAX];
    if (!valid_id(id) || size > AM_TEXT_LIMIT || cache->bytes + size > cache->limit) return 0;
    make_cache_paths(cache, id, temporary, final);
    if (!write_atomic(temporary, final, body, size)) return 0;
    cache->bytes += size;
    touch_record(cache, id);
    return evict_lru(cache);
}
```

Validate IDs and paths, reject traversal, make eviction deterministic, and separate OAuth token storage from cache clearing.

- [ ] **Step 4: Run interruption, quota, and clear tests**

Run: `python AmiMail/tests/test_protocol.py cache`
Expected: short writes, corrupt records, eviction, clear, and reopen tests pass.

- [ ] **Step 5: Commit**

```bash
git add AmiMail
git commit -m "feat: add bounded private AmiMail cache"
```

### Task 6: Mailbox Application State Machine

**Files:**
- Create: `AmiMail/src/app.h`, `app.c`, `main.c`
- Create: `AmiMail/tests/test_app.c`, `test_cli.py`

**Interfaces:**
- Produces: `am_app_init`, `am_app_open_mailbox`, `am_app_open_thread`, `am_app_modify`, `am_app_save_draft`, `am_app_send`, `am_app_cancel`, `am_app_poll`, `am_app_close`.

- [ ] **Step 1: Write failing end-to-end mock tests**

```c
am_app app;
assert(am_app_init(&app, &fixture_transport, &fixture_cache));
assert(am_app_open_mailbox(&app, "INBOX"));
while (am_app_poll(&app) == AM_APP_BUSY) fixture_advance();
assert(app.mailbox.count == 2);
assert(am_app_open_thread(&app, app.mailbox.items[0].thread_id));
while (am_app_poll(&app) == AM_APP_BUSY) fixture_advance();
assert(app.thread.message_count == 1);
am_app_cancel(&app);
am_app_close(&app);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py app` and `python AmiMail/tests/test_cli.py`
Expected: application and CLI entry points are absent.

- [ ] **Step 3: Implement one active operation with explicit states**

```c
AmAppStatus am_app_poll(am_app *app) {
    AgStatus status;
    if (!app || !app->operation.active) return AM_APP_ERROR;
    status = ag_poll(&app->operation);
    if (status == AG_PENDING) return AM_APP_BUSY;
    if (status == AG_UNAUTHORIZED) return begin_refresh(app);
    if (status != AG_DONE) return finish_error(app, status);
    switch (app->state) {
    case AM_STATE_MAILBOX: return finish_mailbox(app);
    case AM_STATE_THREAD: return finish_thread(app);
    case AM_STATE_SEND: return finish_send_once(app);
    default: return finish_error(app, AG_BAD_STATE);
    }
}
```

Cancellation closes network resources but leaves the composer intact; display code reads immutable snapshots.

- [ ] **Step 4: Run end-to-end and CLI tests**

Run: `python AmiMail/tests/test_protocol.py app` and `python AmiMail/tests/test_cli.py`
Expected: authorize/list/read/modify/draft/send/download/cancel/shutdown flows pass; `--help` and `--version` run under volamos.

- [ ] **Step 5: Commit and push the first executable**

```bash
git add AmiMail
git commit -m "feat: add AmiMail application and CLI"
git push origin main
```

### Task 7: AGA/RTG Mailbox and Composer UI

**Files:**
- Create: `AmiMail/src/ui.h`, `ui.c`, `display.h`, `display.c`
- Create: `AmiMail/tests/test_ui_state.c`

**Interfaces:**
- Produces: `am_ui_open`, `am_ui_handle`, `am_ui_draw`, `am_ui_switch`, `am_ui_close`.

- [ ] **Step 1: Write failing display-state tests**

```c
am_ui ui;
assert(am_ui_open(&ui, &app, AM_DISPLAY_RTG));
ui.composer.cursor = 12;
ui.mailbox_scroll = 4;
assert(am_ui_switch(&ui, AM_DISPLAY_AGA));
assert(ui.composer.cursor == 12 && ui.mailbox_scroll == 4);
assert(ui.app == &app);
am_ui_close(&ui);
```

- [ ] **Step 2: Run tests to verify failure**

Run: `python AmiMail/tests/test_protocol.py ui`
Expected: UI interface is absent.

- [ ] **Step 3: Implement native display ownership**

```c
int am_ui_switch(am_ui *ui, AmDisplayMode mode) {
    struct Screen *screen = NULL;
    struct Window *window = NULL;
    if (!open_display(mode, &screen, &window)) return 0;
    close_display(ui);
    ui->screen = screen;
    ui->window = window;
    ui->mode = mode;
    ui->redraw_all = 1;
    return 1;
}
```

Implement mailbox list, message view, composer fields, labels, attachments, settings, keyboard/mouse commands, status, and confirmation screens using only Intuition/graphics v39 APIs.

- [ ] **Step 4: Run UI-state and complete application tests**

Run: `python AmiMail/tests/test_protocol.py ui` and `python AmiMail/tests/test_cli.py`
Expected: state preservation, clipping, composer retention, and executable tests pass.

- [ ] **Step 5: Commit and push**

```bash
git add AmiMail
git commit -m "feat: add AmiMail AGA and RTG interface"
git push origin main
```

### Task 8: Documentation, Packaging, and Delivery

**Files:**
- Create: `AmiMail/README.md`, `OAUTH-SETUP.md`, `COMPATIBILITY.md`, `VERIFICATION.txt`, `AmiMail.conf.example`, `build.py`
- Create: `AmiMail/tests/test_release.py`

- [ ] **Step 1: Add secret-scan and package tests**

```python
from pathlib import Path
import re
for path in Path("AmiMail").rglob("*"):
    if path.is_file() and "VERIFICATION.txt" not in path.name:
        text = path.read_text(errors="ignore")
        assert "BEGIN PRIVATE KEY" not in text
        assert not re.search(r"ya29\.[A-Za-z0-9_-]+", text)
```

- [ ] **Step 2: Run the complete release verification**

Run: `python AmiMail/tests/test_release.py`
Expected: all codec/OAuth/MIME/Gmail/cache/app/UI tests pass; `AmiMail.exe` is Amiga HUNK with FPU instructions and no ixemul dependency.

- [ ] **Step 3: Build and test the source archive**

Package source, fixtures, redacted configuration, documentation, and license notices; test every ZIP member CRC and generate SHA-256 checksums.

- [ ] **Step 4: Commit, push, and copy Drive artifacts**

```bash
git add AmiMail
git commit -m "release: native Amiga Gmail client"
git push origin main
```

Place only tested final artifacts in the Google Drive `AmigaWork` package and document live Gmail/browser/physical-hardware verification separately.
