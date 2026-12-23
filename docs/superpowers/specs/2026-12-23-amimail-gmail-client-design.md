# AmiMail Native Gmail Client Design

Date: 2026-12-23
Status: Approved architecture

## Purpose

AmiMail is a standalone native Gmail client for AmigaOS 3.1, full Motorola 68040 or 68060 processors with an FPU and MMU, and AGA or RTG displays. It uses Google's Gmail REST API directly, without a companion proxy or ixemul. It is cross-compiled with GCC and delivered with source in the Google Drive `AmigaWork` folder. Every generated executable is committed and pushed to GitHub `KarlSheldon/AmigaWork` on every build.

## Functional scope

The first release provides:

- Inbox, labels, unread, sent, drafts, and trash views.
- Paginated message lists and Gmail search queries.
- Thread display with decoded headers and plain-text bodies.
- Safe text extraction from HTML-only mail without scripts or remote images.
- Read/unread, star, archive, trash, and label operations.
- New messages, replies, forwards, draft editing, and sending.
- Attachment listing, downloading, and outgoing attachments.
- Bounded local caching of metadata and explicitly opened messages.
- Cancellation, timeout, retry, and visible status for network operations.

Permanent deletion is excluded. Trash is the only destructive mailbox operation. HTML mail is converted to readable text; AmiMail does not execute mail scripts, load remote images, or reproduce browser CSS layout.

## Target and dependencies

- AmigaOS 3.1 V39 or later.
- Full 68040 or 68060 with FPU, MMU, and normal vendor CPU support libraries.
- AGA custom-screen output or Picasso96/CyberGraphX-compatible RTG public-screen output.
- `bsdsocket.library` v4 or later and a running TCP/IP stack.
- AmiSSL 6.x, current CA certificates, TLS 1.2 or newer, SNI, and hostname verification.
- A small bounded JSON tokenizer distributed with source and license notice.
- GCC options `-m68040 -m68881 -noixemul`.

AmiSSL supplies SHA-256 and cryptographically secure random generation for OAuth PKCE. No OpenSSL private key, Google credential, access token, refresh token, mailbox content, or test account is committed to source control.

## Architecture and source boundaries

The new `AmiMail` project is divided into the following units:

- `http_client`: reusable asynchronous HTTP methods, bounded headers, request bodies, response streaming, redirects, timeouts, and cancellation.
- `oauth`: desktop-app authorization, loopback listener, PKCE, token exchange, refresh, revocation, and protected token storage.
- `json`: tokenizer, Unicode string decoding, bounded nesting, and Gmail response decoders.
- `codec`: Base64, Base64URL, URL form encoding, RFC 2047 encoded words, UTF-8 validation, and Amiga character-set fallback.
- `mime`: Gmail payload traversal, plain-text selection, HTML-to-text fallback, RFC 2822 generation, multipart attachments, and reply headers.
- `gmail_api`: messages, threads, labels, drafts, search, modification, sending, and attachments.
- `cache`: bounded local metadata/body storage and explicit cache clearing.
- `app`: mailbox state, asynchronous operations, request priorities, retry rules, and cancellation.
- `ui`: Intuition screens, mailbox list, message view, composer, settings, and status display.
- `main`: CLI validation, initialization, shutdown, and fatal-error reporting.

Parsing and protocol state machines are host-testable and do not call Intuition. Amiga socket, TLS, filesystem, timer, and display calls are isolated behind adapters.

## OAuth authorization

AmiMail implements Google's installed desktop application flow:

1. Generate a high-entropy code verifier and random state value.
2. Derive the PKCE `S256` challenge using SHA-256 and unpadded Base64URL.
3. Start a loopback IPv4 listener on an available local port.
4. Open the authorization URL in the external Amiga browser.
5. Validate the returned state and authorization code on the loopback listener.
6. Exchange the code at Google's token endpoint using the original verifier and redirect URI.
7. Store the access and refresh tokens separately from mailbox cache data.
8. Refresh expired access tokens and require new consent when refresh fails with invalid or revoked authorization.

The manual out-of-band flow is not used. The device flow is not used because Google does not permit Gmail scopes for that flow. AmiMail never embeds Google's consent page in its own window and never asks for the user's Google password.

The user configures a Google Cloud Desktop app OAuth client ID and optional client secret in a local configuration file. The distribution contains only a redacted example. Google OAuth consent, test-user, and verification requirements remain the user's responsibility.

AmiMail requests `https://www.googleapis.com/auth/gmail.modify`, which covers the required read, compose, send, and modification operations without permanent deletion. The granted scope string is checked before enabling operations. Sign-out offers token revocation and removes local token material.

Token files are created without group or other read/write permission where supported by the target filesystem. Documentation warns that AmigaOS is not a secure multi-user secret store. Tokens never appear in logs, URLs, source archives, screenshots, status text, or error messages.

## HTTP and Gmail API behavior

The HTTP engine supports GET, POST, PATCH, and DELETE, caller-provided headers, JSON and form bodies, status/header parsing, content-length and chunked bodies, bounded in-memory JSON responses, and streaming attachment data. Authorization is carried only in the HTTP `Authorization` header, never in query parameters.

API requests use `gmail.googleapis.com` or Google's documented alternative API host, with strict allowlisted hosts and HTTPS-only redirects. Redirects never forward Authorization to a different host. Retries are limited to idempotent operations and use bounded exponential backoff for rate limiting and transient server failures. Sending mail is never silently retried after an ambiguous connection failure.

Gmail operations include:

- `users.threads.list` and `users.threads.get` for mailbox and conversation views.
- `users.messages.get`, `users.messages.modify`, `users.messages.trash`, and `users.messages.untrash`.
- `users.labels.list` and label-based filtering.
- `users.drafts.create`, `users.drafts.get`, `users.drafts.update`, `users.drafts.send`, and `users.drafts.delete`.
- `users.messages.send` for new messages and replies.
- `users.messages.attachments.get` with streaming Base64URL decoding.

Reply generation preserves the Gmail thread ID and constructs `In-Reply-To` and `References` from the last message's `Message-ID`. Subject handling follows Gmail's documented thread requirements. Forwarding creates a new message rather than modifying the original thread.

## Message decoding and composition

Message decoding prefers `text/plain`. If only `text/html` is available, a bounded reader removes markup, decodes standard and numeric entities, preserves useful line breaks, and never fetches linked resources. Malformed multipart structures produce visible diagnostics and preserve available text rather than crashing.

Header decoding supports RFC 2047 encoded words, UTF-8, ISO-8859-1, and replacement characters for glyphs unavailable in the selected Amiga font. Original identifiers and routing values remain ASCII and are not rewritten by display conversion.

Composition emits RFC 2822 messages with `To`, `Cc`, `Bcc`, `Subject`, `From` when supplied by the account configuration, `Date`, `Message-ID`, `MIME-Version`, and `Content-Type`. Plain UTF-8 text uses documented transfer encoding. Attachments use `multipart/mixed` and Base64 with bounded filenames and media types. Gmail send requests encode the complete RFC 2822 message as Base64URL.

Sending and draft actions display recipients, subject, CC/BCC, body, and attachments for user confirmation in the application. AmiMail does not autonomously send mail.

## Resource limits and failure behavior

Initial limits are:

- 16 MiB for an in-memory HTTP JSON response and 12 MiB for a composed raw RFC 2822 message.
- 32 KiB for HTTP response headers and 8 KiB for an individual HTTP line.
- 4 KiB for a URL and 128 JSON nesting levels.
- 2 MiB of decoded plain text per displayed message.
- 8 MiB decoded size per outgoing attachment and 8 MiB total decoded attachments; the encoded RFC 2822 message must remain below the 12 MiB raw-message limit so its Base64URL JSON envelope remains below 16 MiB.
- 64 MiB total attachment download size per operation, streamed to a user-selected destination.
- 64 MiB local cache and 2,000 cached message records.

Every allocation is checked before use. Oversized input fails explicitly without truncation being presented as success. Files are written to temporary names and renamed only after complete decoding. Partial downloads remain identifiable and are never reported as complete attachments.

The UI remains responsive during network operations. Filesystem and MIME work are divided into bounded chunks. Closing the application cancels operations, releases sockets and TLS sessions, preserves unsent drafts locally, and closes libraries in ownership order.

## AGA and RTG user interface

AmiMail opens on the active RTG/Workbench public screen when available, with an option to use the AGA custom screen. Both modes provide mailbox navigation, list scrolling, message scrolling, composer editing, label selection, settings, and progress/error display.

Keyboard and mouse actions have equivalent command paths. Screen switching recreates graphics resources while retaining mailbox state, open messages, draft text, attachments, and pending operations. Long subjects and addresses are clipped visually without modifying their stored values.

## Local cache and privacy

The cache stores message IDs, thread IDs, labels, metadata, and explicitly opened plain-text bodies. It is not a complete mailbox replica. Cache entries are evicted least-recently-used within the configured limit, and a Clear Cache command removes mailbox content without revoking OAuth tokens.

Remote images, HTML links, and scripts are never fetched automatically. Diagnostic logs contain operation names, status codes, sizes, and bounded non-content error text, but not message bodies, recipients, subjects, authorization headers, or tokens.

## Verification strategy

Host tests cover URL/form codecs, Base64URL, JSON, encoded words, MIME traversal, HTML-to-text conversion, reply headers, message generation, cache limits, OAuth state validation, PKCE vectors, redirect credential policy, pagination, and retry behavior.

Mock HTTP/TLS fixtures cover Gmail list/get/modify/draft/send/attachment responses, expired tokens, rate limits, malformed responses, cancellation, and ambiguous send failures. No test contacts a real mailbox by default.

Cross-build verification checks warning-free C99 compilation, Amiga HUNK format, 68040/FPU instructions, and no ixemul dependency. Emulator tests exercise CLI, state machines, local loopback OAuth fixtures, and display-independent application behavior. Physical AGA/RTG operation, browser consent, live Gmail access, CA setup, and real TCP/IP/AmiSSL behavior require target-side testing and are not claimed from emulator results.

## Delivery stages and acceptance criteria

1. Generic HTTP/TLS, JSON, codecs, OAuth, and mocked protocol tests.
2. Gmail API, MIME, cache, and application-state implementation.
3. AGA/RTG mailbox, message, composer, attachment, and settings UI.
4. Full regression testing, documentation, packaging, Drive delivery, and GitHub synchronization.

A stage is accepted only when its tests pass, its source builds, and every generated executable is committed and pushed. The final Drive package contains `AmiMail.exe`, complete source, a tested source ZIP, a redacted configuration example, OAuth/dependency documentation, checksums, and verification results.

The release is accepted when a mocked end-to-end session can authorize, list and read mail, modify labels, save and send a draft, download an attachment, preserve state across display switching, cancel operations, and shut down cleanly; all host and emulator regressions pass; and live-service limitations are documented explicitly.
