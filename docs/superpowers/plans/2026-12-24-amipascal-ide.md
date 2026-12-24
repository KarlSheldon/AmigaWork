# AmiPascal Native IDE and Compiler Frontend Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build an original GCC-cross-compiled AmigaOS 3.1 Pascal editor/IDE and command-line frontend for an installed Free Pascal compiler.

**Architecture:** One executable selects an Intuition AGA/RTG IDE or a shell frontend. Independently tested document, history, lexical, project, compiler, and diagnostic modules share bounded data structures; the UI only coordinates them and never owns their internal allocations.

**Tech Stack:** C99, AmigaOS V39 Intuition/graphics/DOS, m68k-amigaos-gcc, volamos, Python 3 test drivers, installed Amiga Free Pascal for real Pascal compilation.

## Global Constraints

- Target AmigaOS 3.1 V39, 68040/68060, FPU and MMU with AGA and RTG output.
- Compile every target with `-std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul`.
- Write all implementation code from scratch. Documentation is reference only; do not copy third-party or existing-project implementation code.
- Do not import AmiWork, AmiRuntime, MuJS, FPC, Borland, or other implementation code into AmiPascal.
- Actual Pascal compilation requires a user-installed Amiga FPC and matching RTL; GCC builds AmiPascal, not FPC.
- Use FPC `-Mtp` for BP7 compatibility and `-Mobjfpc` for Object Pascal. Never accept Borland `.TPU` files as FPC units.
- Bound documents to 1 MiB, paths to 1023 bytes, projects to 16 unit paths, 16 include paths, 32 defines, diagnostics to 512 entries, and logs to 1 MiB.
- Reject control characters and shell-special `"><|;&`*?#[]` in paths. Quote validated arguments when constructing commands.
- Keep network operations, credentials, visual form design, and source-level debugging out of this release.
- Commit and push every generated executable with its tested source on every build.
- Do not claim physical hardware, AGA/RTG, or real FPC verification unless it was actually executed.

---

## File Map

- `AmiPascal/source/document.h/.c`: bounded text, cursor, files, search/replace.
- `AmiPascal/source/history.h/.c`: undo/redo transactions and clipboard.
- `AmiPascal/source/highlight.h/.c`: incremental Pascal lexical states.
- `AmiPascal/source/project.h/.c`: project defaults, validation, key/value persistence.
- `AmiPascal/source/diagnostics.h/.c`: FPC diagnostic parsing and bounded list ownership.
- `AmiPascal/source/compiler.h/.c`: command generation and AmigaDOS process execution.
- `AmiPascal/source/ui.h/.c`: AGA/RTG IDE coordination.
- `AmiPascal/source/main.c`: CLI, GUI selection, version/help, FPU check.
- `AmiPascal/source/Makefile`: native cross-build source list and flags.
- `AmiPascal/tests/test_*.c`: target-side unit fixtures.
- `AmiPascal/tests/test_build.py`: compile/run all target tests and CLI.
- `AmiPascal/README.md`, `VERIFICATION.txt`: usage, evidence, limits.

### Task 1: Document Model and Target Test Driver

**Files:**
- Create: `AmiPascal/source/document.h`, `document.c`
- Create: `AmiPascal/tests/test_document.c`, `test_build.py`

**Interfaces:**
- Produces: `ap_doc_init`, `ap_doc_free`, `ap_doc_set`, `ap_doc_insert`, `ap_doc_delete`, `ap_doc_position`, `ap_doc_offset`, `ap_doc_load`, `ap_doc_save`, `ap_doc_find`, `ap_doc_replace`.
- `ap_doc_find` returns a byte offset or `AP_DOC_NPOS`; `ap_doc_replace` takes `ignore_case` and `replace_all` flags.
- `ApDocument` exposes read-only-by-convention `char *text`, `size_t length`, `capacity`, `cursor`, `scroll`, and `int modified`.

- [ ] **Step 1: Write failing document tests**

```c
#include <assert.h>
#include <string.h>
#include "../source/document.h"
int main(void) {
    ApDocument doc;
    size_t line, column;
    assert(ap_doc_init(&doc));
    assert(ap_doc_set(&doc, "begin\n  WriteLn('Hello');\nend.\n",
                      strlen("begin\n  WriteLn('Hello');\nend.\n")));
    assert(ap_doc_insert(&doc, 0, "program Hello;\n", 15));
    assert(ap_doc_find(&doc, "writeln", 0, 1) == 23);
    ap_doc_position(&doc, doc.cursor, &line, &column);
    assert(ap_doc_offset(&doc, line, column) == doc.cursor);
    assert(ap_doc_delete(&doc, 0, 15));
    assert(ap_doc_save(&doc, "TEST:hello.pas"));
    assert(ap_doc_set(&doc, "", 0));
    assert(ap_doc_load(&doc, "TEST:hello.pas"));
    assert(strstr(doc.text, "WriteLn('Hello');") != NULL);
    assert(ap_doc_replace(&doc, "Hello", "Amiga", 1, 0));
    assert(strstr(doc.text, "WriteLn('Amiga');") != NULL);
    ap_doc_free(&doc);
    return 0;
}
```

Add boundary assertions for allocation failure-safe empty input, 1 MiB rejection, embedded NUL rejection, invalid offsets, CRLF input, and case-insensitive replace-all without replacement-text rescanning.

- [ ] **Step 2: Run the test and confirm missing-module failure**

Run: `python AmiPascal/tests/test_build.py document`
Expected: compilation fails because `document.h/.c` is absent.

- [ ] **Step 3: Implement bounded document operations**

```c
int ap_doc_insert(ApDocument *doc, size_t at, const char *text, size_t size) {
    char *resized;
    if (!doc || (!text && size) || at > doc->length || size > AP_DOC_LIMIT - doc->length)
        return 0;
    if (size && memchr(text, 0, size)) return 0;
    if (doc->length + size + 1 > doc->capacity) {
        size_t capacity = doc->capacity ? doc->capacity : 256;
        while (capacity < doc->length + size + 1) capacity *= 2;
        resized = (char *)realloc(doc->text, capacity);
        if (!resized) return 0;
        doc->text = resized; doc->capacity = capacity;
    }
    memmove(doc->text + at + size, doc->text + at, doc->length - at + 1);
    if (size) memcpy(doc->text + at, text, size);
    doc->length += size; doc->cursor = at + size; doc->modified = 1;
    return 1;
}
```

Use byte-preserving file I/O, normalize CRLF/CR to LF on load, write LF on save, and make save use `T:amipascal-save.tmp` plus `Rename` after closing the file. Find compares ASCII case-insensitively without allocating. Replace-all computes the resulting size before mutation and advances after each replacement.

The Python driver imports `build_support.amiga`, compiles with the global flags, maps `TEST:` to `AmiPascal/build/tests/volume`, and fails on any nonzero guest status.

- [ ] **Step 4: Run document tests**

Run: `python AmiPascal/tests/test_build.py document`
Expected: `document tests passed` and exit 0.

- [ ] **Step 5: Commit and push source and test executable**

```bash
git add --sparse AmiPascal
git commit -m "feat: add bounded AmiPascal document model"
git push
```

### Task 2: Undo/Redo, Clipboard, and Editing Transactions

**Files:**
- Create: `AmiPascal/source/history.h`, `history.c`
- Create: `AmiPascal/tests/test_history.c`
- Modify: `AmiPascal/tests/test_build.py`

**Interfaces:**
- Consumes: all document mutation functions from Task 1.
- Produces: `ap_history_init`, `ap_history_free`, `ap_history_begin`, `ap_history_record`, `ap_history_end`, `ap_undo`, `ap_redo`, `ap_clipboard_set`, `ap_clipboard_get`.

- [ ] **Step 1: Write failing history tests**

```c
ApDocument doc;
ApHistory history;
assert(ap_doc_init(&doc) && ap_history_init(&history));
ap_history_begin(&history, &doc);
assert(ap_doc_insert(&doc, 0, "begin\nend.\n", 11));
ap_history_record(&history, &doc);
ap_history_end(&history);
assert(ap_undo(&history, &doc) && doc.length == 0);
assert(ap_redo(&history, &doc) && doc.length == 11);
assert(ap_clipboard_set(&history, "WriteLn;", 8));
assert(ap_clipboard_get(&history) && strcmp(ap_clipboard_get(&history), "WriteLn;") == 0);
```

Test replace transactions, new edits clearing redo, cursor restoration, 256-action eviction, 4 MiB history limit, and empty transactions.

- [ ] **Step 2: Run and confirm failure**

Run: `python AmiPascal/tests/test_build.py history`
Expected: compilation fails because history symbols are absent.

- [ ] **Step 3: Implement before/after transaction snapshots**

```c
typedef struct {
    char *before, *after;
    size_t before_length, after_length, before_cursor, after_cursor;
} ApHistoryEntry;
```

`ap_history_begin` captures a bounded before-image and cursor. `ap_history_record` captures the after-image; `ap_history_end` appends only when text or cursor changed and clears redo. Undo/redo swap complete bounded snapshots through `ap_doc_set`, restore cursors, and preserve the modified flag correctly. Clipboard storage is independent and capped at 1 MiB.

- [ ] **Step 4: Run history and document regressions**

Run: `python AmiPascal/tests/test_build.py history && python AmiPascal/tests/test_build.py document`
Expected: both success markers and exit 0.

- [ ] **Step 5: Commit and push**

```bash
git add --sparse AmiPascal && git commit -m "feat: add AmiPascal editing history" && git push
```

### Task 3: Pascal Syntax Highlighter

**Files:**
- Create: `AmiPascal/source/highlight.h`, `highlight.c`
- Create: `AmiPascal/tests/test_highlight.c`
- Modify: `AmiPascal/tests/test_build.py`

**Interfaces:**
- Produces: `ApLexState`, `AP_COLOR_TEXT`, `AP_COLOR_KEYWORD`, `AP_COLOR_COMMENT`, `AP_COLOR_STRING`, `AP_COLOR_NUMBER`, `AP_COLOR_DIRECTIVE`, `ap_lex_line`.
- `ap_lex_line(const char *line, size_t length, ApLexState *state, ApHighlightSpan *spans, size_t capacity)` returns a span count and updates carried state.

- [ ] **Step 1: Write failing lexical tests**

```c
ApLexState state = AP_LEX_TEXT;
ApHighlightSpan spans[32];
assert(ap_lex_line("BeGiN Writeln($ff, 'it''s'); // note",
                   strlen("BeGiN Writeln($ff, 'it''s'); // note"), &state, spans, 32) > 3);
assert(spans[0].color == AP_COLOR_KEYWORD);
state = AP_LEX_TEXT;
ap_lex_line("{ $mode objfpc", strlen("{ $mode objfpc"), &state, spans, 32);
assert(state == AP_LEX_BRACE_COMMENT);
ap_lex_line(" continued } end.", strlen(" continued } end."), &state, spans, 32);
assert(state == AP_LEX_TEXT);
```

Test `(* *)`, doubled apostrophes, unterminated strings, comments containing keywords, nested-looking comment delimiters as plain comment text, directives, identifiers adjacent to keywords, and span capacity/byte-exact boundaries.

- [ ] **Step 2: Run and confirm failure**

Run: `python AmiPascal/tests/test_build.py highlight`
Expected: missing `highlight.h` compilation failure.

- [ ] **Step 3: Implement deterministic byte-state scanning**

```c
static int ap_word(const char *text, size_t size) {
    static const char *const words[] = {
        "and","array","asm","begin","case","class","const","constructor",
        "destructor","div","do","downto","else","end","except","exports",
        "file","finalization","finally","for","function","goto","if",
        "implementation","in","inherited","initialization","interface","is",
        "label","library","mod","nil","not","object","of","or","packed",
        "procedure","program","property","raise","record","repeat","set",
        "shl","shr","string","then","to","try","type","unit","until","uses",
        "var","while","with","xor"
    };
    /* Compare each word case-insensitively against exactly size bytes. */
    return ap_word_in_table(text, size, words, sizeof(words) / sizeof(words[0]));
}
```

Scan byte-by-byte, emitting maximal nonoverlapping spans. Only a `{` immediately followed by `$`, or `(*` immediately followed by `$`, starts `AP_COLOR_DIRECTIVE`; the directive ends with its matching delimiter. Strings never span lines. Carried states cover brace and parenthesis comments only.

- [ ] **Step 4: Run highlighter and prior tests**

Run: `python AmiPascal/tests/test_build.py highlight`
Expected: all three compiled suites pass.

- [ ] **Step 5: Commit and push**

```bash
git add --sparse AmiPascal && git commit -m "feat: add Pascal syntax highlighting" && git push
```

### Task 4: Project Settings and Safe Persistence

**Files:**
- Create: `AmiPascal/source/project.h`, `project.c`
- Create: `AmiPascal/tests/test_project.c`
- Modify: `AmiPascal/tests/test_build.py`

**Interfaces:**
- Produces: `ApProject`, `ApMode`, `ApProfile`, `ap_project_init`, `ap_project_set_source`, `ap_project_set_compiler`, `ap_project_add_path`, `ap_project_add_define`, `ap_project_load`, `ap_project_save`, `ap_path_valid`.

- [ ] **Step 1: Write failing project tests**

```c
ApProject project, loaded;
ap_project_init(&project);
assert(strcmp(project.compiler, "FPC:fpc") == 0 && project.mode == AP_MODE_TP);
assert(ap_project_set_source(&project, "PROGDIR:hello.pas"));
assert(ap_project_add_path(&project, AP_PATH_UNIT, "PROGDIR:units"));
assert(ap_project_add_define(&project, "AMIGA"));
assert(!ap_project_add_path(&project, AP_PATH_UNIT, "RAM:bad;dir"));
assert(ap_project_save(&project, "TEST:hello.apj"));
assert(ap_project_load(&loaded, "TEST:hello.apj"));
assert(loaded.mode == AP_MODE_TP && loaded.unit_count == 1 && loaded.define_count == 1);
```

Test every dialect/profile, duplicate entries, maximum counts, malformed keys/values, oversized input, unknown dialects, and safe handling of absolute Amiga volume paths.

- [ ] **Step 2: Run and confirm failure**

Run: `python AmiPascal/tests/test_build.py project`
Expected: missing project module failure.

- [ ] **Step 3: Implement strict bounded key/value persistence**

```text
version=1
source=PROGDIR:hello.pas
compiler=FPC:fpc
mode=tp
profile=debug
output=PROGDIR:hello.exe
unit=PROGDIR:units
include=PROGDIR:include
define=AMIGA
```

Reject duplicate singleton keys, unknown keys, missing `version=1`, invalid UTF/control bytes, and truncation. Defines allow only ASCII letters, digits, and underscore and cannot begin with a digit. Loading initializes defaults and frees only project-owned arrays on failure.

- [ ] **Step 4: Run project and regression tests**

Run: `python AmiPascal/tests/test_build.py project`
Expected: all four suites pass.

- [ ] **Step 5: Commit and push**

```bash
git add --sparse AmiPascal && git commit -m "feat: add AmiPascal project settings" && git push
```

### Task 5: Diagnostics Parsing and Navigation Data

**Files:**
- Create: `AmiPascal/source/diagnostics.h`, `diagnostics.c`
- Create: `AmiPascal/tests/test_diagnostics.c`
- Modify: `AmiPascal/tests/test_build.py`

**Interfaces:**
- Produces: `ap_diagnostics_init`, `ap_diagnostics_free`, `ap_diagnostics_parse`, `ap_diagnostic_at`.
- `ApDiagnostic` stores `path[1024]`, `line`, `column`, `severity`, and bounded message text.

- [ ] **Step 1: Write failing diagnostics tests**

```c
ApDiagnostics list;
ap_diagnostics_init(&list);
assert(ap_diagnostics_parse(&list,
    "PROGDIR:hello.pas(12,7) Error: Identifier not found \"x\"\n"
    "unit.pas(3,1) Warning: unreachable code\n"
    "Free Pascal Compiler version 3.2.2\n"));
assert(list.count == 3);
assert(list.items[0].line == 12 && list.items[0].column == 7);
assert(list.items[0].severity == AP_SEVERITY_ERROR);
assert(list.items[2].severity == AP_SEVERITY_INFO && list.items[2].line == 0);
```

Test GCC-compatible `file:line:column: error:` forms, Windows-like volume colons, zero/overflowing locations, malformed lines, 512-entry truncation, and message text containing shell characters treated only as text.

- [ ] **Step 2: Run and confirm failure**

Run: `python AmiPascal/tests/test_build.py diagnostics`
Expected: missing diagnostics module failure.

- [ ] **Step 3: Implement nonexecuting bounded parser**

Parse each LF-terminated line with pointer arithmetic. Prefer the last `(` before `) Error|Warning|Note|Hint:` for FPC forms; validate decimal line/column before storing. Use exact severity tokens and preserve the entire original line when no location matches. Never call a shell or follow paths while parsing.

- [ ] **Step 4: Run diagnostics and regression tests**

Run: `python AmiPascal/tests/test_build.py diagnostics`
Expected: all five suites pass.

- [ ] **Step 5: Commit and push**

```bash
git add --sparse AmiPascal && git commit -m "feat: parse Free Pascal diagnostics" && git push
```

### Task 6: FPC Command Builder, Process Runner, and CLI Executable

**Files:**
- Create: `AmiPascal/source/compiler.h`, `compiler.c`, `main.c`, `Makefile`
- Create: `AmiPascal/tests/test_compiler.c`, `test_cli.py`
- Modify: `AmiPascal/tests/test_build.py`

**Interfaces:**
- Produces: `ApBuild`, `ap_compiler_command`, `ap_compiler_execute`, `ap_compiler_start`, `ap_compiler_poll`, `ap_compiler_cancel`, `ap_compiler_finish`, `ap_run_executable`.
- CLI: `--compile`, `--rebuild`, `--run`, `--compiler`, `--mode`, `--output`, `--unit`, `--include`, `--define`, `--debug`, `--release`, `--help`, `--version`.

- [ ] **Step 1: Write failing command and execution tests**

```c
ApProject project;
char command[8192];
ap_project_init(&project);
assert(ap_project_set_source(&project, "PROGDIR:hello.pas"));
assert(ap_project_add_path(&project, AP_PATH_UNIT, "PROGDIR:units"));
assert(ap_project_add_define(&project, "AMIGA"));
assert(ap_compiler_command(&project, 1, command, sizeof(command)));
assert(strstr(command, "\"FPC:fpc\" -Mtp -B -gl -Cr -Co -Sa") != NULL);
assert(strstr(command, "-Fu\"PROGDIR:units\" -dAMIGA") != NULL);
assert(strstr(command, "\"PROGDIR:hello.pas\"") != NULL);
```

Test all mode/profile combinations, explicit output, argument order, unsafe path rejection, oversized commands, missing compiler status, and run failures. CLI tests additionally assert `--version` contains `68040`, `FPU`, and `MMU`; invalid modes/paths fail; help lists every option; objdump reports `file format amiga` and FPU instructions.

- [ ] **Step 2: Run and confirm failure**

Run: `python AmiPascal/tests/test_build.py compiler`
Expected: missing compiler/main module failure.

- [ ] **Step 3: Implement command construction and process ownership**

```c
static int ap_append(char *command, size_t capacity, const char *text) {
    size_t used = strlen(command), length = strlen(text);
    if (length >= capacity - used) return 0;
    memcpy(command + used, text, length + 1);
    return 1;
}
```

Build into a zero-initialized 8192-byte buffer. The base command is quoted compiler, `-M<mode>`, optional `-B`, profile flags (`-gl -Cr -Co -Sa` or `-O2`), each `-Fu`/`-Fi` path, each `-d` define, optional `-o` output, then quoted source. `ap_compiler_execute` opens `T:amipascal-build.log`, uses `SystemTags` synchronously for CLI, closes the log on every path, and returns status separately from log text.

The IDE-facing `ApBuild` runner starts one child with `ap_compiler_start` and `SYS_Asynch,TRUE`, records its process identity and output handle, and returns running/success/failure through `ap_compiler_poll` without changing document state. `ap_compiler_cancel` sends only a break to that child, and `ap_compiler_finish` closes the log and releases the recorded identity on every path. No global process kill is permitted.

`main.c` includes a noinline/noclone floating-point multiplication for executable FPU inspection and returns 0 for success, 10 for usage/configuration errors, and 20 for compiler/run failures.

- [ ] **Step 4: Run compiler, CLI, and all prior tests**

Run: `python AmiPascal/tests/test_build.py compiler && python AmiPascal/tests/test_cli.py`
Expected: `compiler tests passed`, CLI/HUNK/FPU success, and all generated executables present.

- [ ] **Step 5: Commit and push every executable**

```bash
git add --sparse AmiPascal && git commit -m "feat: add AmiPascal FPC frontend and CLI" && git push
```

### Task 7: Native AGA/RTG Editor UI

**Files:**
- Create: `AmiPascal/source/ui.h`, `ui.c`
- Create: `AmiPascal/tests/test_ui_integration.py`
- Modify: `AmiPascal/source/main.c`, `Makefile`, `tests/test_build.py`

**Interfaces:**
- Consumes: document, history, highlight, project, diagnostics, compiler interfaces.
- Produces: `int ap_ui_run(char *error, size_t error_size)`.

- [ ] **Step 1: Write failing UI ownership/integration assertions**

```python
source = Path("AmiPascal/source/ui.c").read_text()
assert "LockPubScreen" in source and "PAL_MONITOR_ID | HIRES_KEY" in source
assert "ap_lex_line" in source and "ap_undo" in source and "ap_redo" in source
assert "ap_doc_save" in source and "ap_doc_load" in source
assert "ap_compiler_start" in source and "ap_compiler_poll" in source
assert "CloseLibrary" in source and "CloseFont" in source
```

Add a target test for display-state-independent editor operations: typing, undo, find, and diagnostic cursor placement retain identical document bytes before and after a simulated display-mode toggle.

- [ ] **Step 2: Run and confirm failure**

Run: `python AmiPascal/tests/test_ui_integration.py`
Expected: FAIL because `ui.c` is absent.

- [ ] **Step 3: Implement the Intuition editor and display adapter**

Use a 640x256, depth-3 PAL high-resolution custom screen for AGA and a borderless public-screen window for RTG. Set explicit AGA pens for text, keyword, comment, string, number, directive, selection, and status. Open Topaz 8 through graphics.library and require Intuition/graphics V39.

Implement `ap_ui_open_display`, `ap_ui_close_display`, and `ap_ui_switch_display`; only these functions touch window/screen pointers. Switching closes the old display, attempts the requested display, reopens the previous mode on failure, and never calls a document/history mutation function.

Render only visible lines. Maintain a bounded per-line `ApLexState` cache invalidated from the first edited line; recompute only missing states and the visible spans, so scrolling never retokenizes the whole document on every redraw. Draw bounded spans with `Text`, then draw cursor/selection. Handle mouse cursor placement, vanilla keys, raw cursor/delete keys, and menu/button actions for new/open/save/save-as, undo/redo, cut/copy/paste, find/replace/go-to, project settings, compile/rebuild/run, diagnostics, AGA/RTG, and quit.

Use bounded line-entry dialogs for paths/search/settings. Save before compile only when modified; a failed save blocks compilation. Diagnostics selection moves to the listed line/column without loading or executing message text. Build cancellation affects only the child process and retains the document.

- [ ] **Step 4: Run all tests and rebuild the GUI executable**

Run: `python AmiPascal/tests/test_build.py && python AmiPascal/tests/test_ui_integration.py && python AmiPascal/tests/test_cli.py`
Expected: all emulator tests and static ownership checks pass; `AmiPascal.exe` is Amiga HUNK with FPU instructions.

- [ ] **Step 5: Commit and push GUI and test executables**

```bash
git add --sparse AmiPascal && git commit -m "feat: add native AmiPascal AGA RTG IDE" && git push
```

### Task 8: Release Documentation and Full Verification

**Files:**
- Create: `AmiPascal/README.md`, `VERIFICATION.txt`
- Modify: `README.md`
- Create: `AmiPascal/tests/test_release.py`

**Interfaces:**
- Produces: one full build/test command and reproducible release evidence.

- [ ] **Step 1: Add failing release checks**

```python
from pathlib import Path
from build_support.amiga import OBJDUMP
import subprocess
exe = Path("AmiPascal/AmiPascal.exe")
assert exe.is_file()
result = subprocess.run([str(OBJDUMP), "-f", str(exe)], text=True,
                        capture_output=True, check=True)
assert "file format amiga" in result.stdout
for name in ["README.md", "VERIFICATION.txt", "Makefile"]:
    assert (Path("AmiPascal") / name).is_file()
```

Also assert all source files are under `AmiPascal`, no `vendor` directory exists, no socket/TLS/network imports exist, and every generated `.exe` is tracked by Git.

- [ ] **Step 2: Run release checks and confirm initial failure**

Run: `python AmiPascal/tests/test_release.py`
Expected: FAIL because release documentation or the root project entry is missing.

- [ ] **Step 3: Document usage and actual limits**

README documents FPC installation/configuration, dialects, all CLI options, IDE commands, project format, paths, build log, cleanup, and the fact that Borland `.TPU` files cannot be used. VERIFICATION records exact test output, toolchain versions, generated SHA-256 hashes, commit ID, and explicit unverified physical 68040/68060, FPU/MMU, AGA, RTG, and real FPC execution checks.

- [ ] **Step 4: Run the complete release verification**

Run: `python AmiPascal/tests/test_build.py && python AmiPascal/tests/test_cli.py && python AmiPascal/tests/test_ui_integration.py && python AmiPascal/tests/test_release.py`
Expected: all tests pass with no untracked AmiPascal executable.

- [ ] **Step 5: Commit and push final sources and binaries**

```bash
git diff --check
git add --sparse AmiPascal README.md
git commit -m "release: verify AmiPascal native IDE"
git push
```

After all other approved projects are also verified, package `AmiPascal.exe`, source, tests, README, VERIFICATION, and SHA-256 checksums into the Google Drive `AmigaWork` delivery using the Google Drive workflow.
