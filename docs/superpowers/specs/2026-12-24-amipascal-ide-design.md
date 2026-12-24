# AmiPascal Native IDE and Compiler Frontend Design

**Date:** 2026-12-24  
**Status:** Approved architecture, pending written-spec review

## Purpose

AmiPascal is an original native AmigaOS 3.1 development environment for Borland Pascal 7-compatible and Free Pascal source. It provides a practical graphical IDE and a command-line compiler frontend. The IDE and frontend are written from scratch in C99 and cross-compiled with GCC for 68040/68060 systems with FPU and MMU.

AmiPascal does not implement or redistribute Borland Pascal, and it does not claim to be a new Free Pascal compiler. Actual Pascal compilation uses a separately installed Amiga Free Pascal compiler and matching RTL. Free Pascal is self-hosting; GCC builds AmiPascal, not FPC.

## References and clean-room rule

Implementation behavior is based on documentation, not third-party implementation code:

- Free Pascal quick start: https://www.freepascal.org/docs/quick-start/
- Free Pascal command-line options: https://www.freepascal.org/docs-html/3.2.0/user/userap1.html
- Free Pascal compiler and dialect overview: https://www.freepascal.org/docs-html/current/user/userse2.html
- Free Pascal Amiga download/target information: https://www.freepascal.org/docs/download/binary/m68k/amiga/

No editor, compiler, parser, UI, or support implementation is copied from another project. Shared code from this repository is not imported into AmiPascal. The implementation uses newly written modules with explicit tests.

## Deliverables and target

- `AmiPascal/AmiPascal.exe`: native GUI and command-line executable.
- `AmiPascal/source/`: all newly written C sources and headers.
- `AmiPascal/tests/`: Python build driver and m68k C test fixtures.
- `AmiPascal/README.md`: installation, FPC configuration, IDE commands, CLI, and limits.
- `AmiPascal/VERIFICATION.txt`: exact executed checks and remaining hardware/FPC checks.

Target compilation flags are:

```text
-std=c99 -Wall -Wextra -Werror -O2 -m68040 -m68881 -noixemul
```

AmiPascal requires AmigaOS V39, a 68040 or 68060, an FPU, and an MMU as requested. These flags apply to AmiPascal itself. CPU/FPU options for Pascal output remain under the installed FPC compiler's control and are not represented as GCC options.

Every generated AmiPascal executable, including test executables, is committed and pushed with the corresponding tested source. Final delivery also places source archives, release executables, and SHA-256 checksums in Google Drive `AmigaWork`.

## Architecture

The single executable selects GUI or CLI behavior from its arguments. Small independent modules share one editor model and one build-configuration representation:

- `document`: bounded text storage, cursor movement, line/column mapping, file I/O, and modification state.
- `history`: bounded undo/redo transactions and clipboard ownership.
- `highlight`: incremental Pascal lexical states for visible lines.
- `project`: bounded project settings and a simple key/value project-file format.
- `compiler`: safe FPC command construction, execution, log capture, and process status.
- `diagnostics`: Free Pascal message parsing and source-location navigation.
- `ui`: Intuition AGA/RTG display, editing, menus, search, project settings, and diagnostic navigation.
- `main`: CLI parsing, GUI selection, version/help, and exit statuses.

No module owns another module's memory unless its interface explicitly says so. Build execution never modifies document text. Display switches retain the document, history, project, search state, and diagnostics.

## Editing and highlighting

The document supports new, open, save, save-as, insert/delete, cursor movement, scrolling, and a 1 MiB source-size limit. Files are loaded and saved as bytes with Pascal-compatible line endings and explicit error reporting.

The practical IDE feature set includes:

- Bounded undo/redo transactions, with coalescing for consecutive typed characters.
- Cut, copy, and paste through an IDE-owned clipboard.
- Case-insensitive find, replace, replace-all, and go-to-line.
- Main-source selection and project save/load.
- Compile, rebuild, run, diagnostic list, next diagnostic, and jump-to-source.

The highlighter is case-insensitive and recognizes:

- Borland/Free Pascal reserved words and standard procedural/object keywords.
- `{ ... }`, `(* ... *)`, and `//` comments, including multiline states.
- Apostrophe strings with doubled-apostrophe escapes.
- Decimal and hexadecimal numbers.
- Compiler directives beginning inside `{` or `(*` comment syntax.

Highlighting processes only visible lines plus necessary carried lexical state; it does not tokenize the entire document on each redraw.

## Project and compiler configuration

A project stores:

- Main Pascal source path.
- FPC executable path, defaulting to `FPC:fpc` and user-overridable.
- Dialect: `tp`, `fpc`, `objfpc`, or `delphi`.
- Optional executable output path.
- Bounded unit and include directory lists.
- Bounded symbol defines.
- Debug or release profile.

The `tp` dialect maps to FPC `-Mtp`; Object Pascal uses `-Mobjfpc`. Debug builds enable line information and range, overflow, and assertion checks where supported by the installed FPC. Release builds select optimization. Rebuild adds FPC's build-all option. Unit and include paths use the documented `-Fu` and `-Fi` options. Output uses `-o` and defines use `-d`.

Compiled Borland `.TPU` files are not accepted as FPC units. Source-compatible Pascal units must be rebuilt with the matching installed FPC target and RTL.

## Command-line interface

```text
AmiPascal
AmiPascal --compile SOURCE [options]
AmiPascal --rebuild SOURCE [options]
AmiPascal --run EXECUTABLE
AmiPascal --help
AmiPascal --version

Options:
  --compiler PATH
  --mode tp|fpc|objfpc|delphi
  --output FILE
  --unit DIR
  --include DIR
  --define NAME
  --debug
  --release
```

No arguments opens the IDE. Compile and rebuild write the compiler log to `T:amipascal-build.log`, emit captured diagnostics to the shell, and return zero only when the compiler succeeds. Invalid arguments return a usage error; compiler or execution failures return a distinct failure status. Run executes a validated Amiga executable path and propagates failure.

## Execution safety and diagnostics

Source, compiler, output, unit, include, and run paths reject control characters, shell separators, redirection, command substitution, wildcard expansion, and excessive lengths. Required quoting is generated by AmiPascal; user input is never concatenated into an unvalidated shell command.

Compiler execution uses AmigaDOS process facilities with a bounded stack and captured output. It is synchronous in the initial CLI. The IDE build state permits cancellation and keeps editing/display state intact; cancellation terminates only the child build request and preserves all source files.

The diagnostics parser recognizes documented FPC/GCC-compatible file, line, and column forms, preserves unparsed lines as informational messages, and never executes message text. Selecting a diagnostic resolves only a bounded local source path and moves the editor cursor to the reported line and column.

## AGA and RTG user interface

The GUI uses Intuition and graphics.library V39 directly:

- AGA mode opens a 640x256 high-resolution PAL screen with a fixed palette suitable for editor and syntax colors.
- RTG mode opens a borderless window on the default public screen and uses available screen pens.
- A display action switches between AGA and RTG, falling back to the previous working display if the requested mode cannot open.
- Menus/buttons and keyboard commands expose file, edit, search, project, build, run, diagnostics, display, and quit actions.
- Closing the last usable display or quitting performs orderly document, build, font, window, screen, and library cleanup.

No MUI, Reaction, ixemul, or third-party GUI library is required by AmiPascal.

## Error handling and limits

All allocations, documents, undo transactions, paths, project entries, diagnostics, and compiler logs have explicit limits. Allocation failure, malformed projects, missing compilers, unavailable displays, write failures, and cancelled builds produce visible errors rather than partial success.

Saving uses a bounded temporary file and rename strategy where AmigaDOS semantics permit it. A failed build never marks the document saved and never rewrites source. AmiPascal does not download a compiler, access credentials, or perform network operations.

## Verification

Python drivers use the existing external m68k GCC and volamos toolchain without requiring a host C compiler. Tests observe failure before each implementation stage and cover:

1. Document insertion, deletion, movement, file I/O, undo/redo, and clipboard.
2. Highlighting across arbitrary visible-line and multiline-comment boundaries.
3. Project round trips and malformed-input rejection.
4. Exact FPC commands for dialects, profiles, paths, defines, output, and rebuild.
5. Diagnostic parsing and safe source navigation.
6. CLI help/version/error paths, build execution mocks, HUNK format, and FPU instructions.
7. Source scans for prohibited network imports and third-party implementation directories.

A real Pascal program will be compiled and run only when a compatible Amiga FPC and RTL are available in the test environment. Otherwise, command generation and process behavior are mock-tested and the absence of a real FPC test is reported explicitly. Physical 68040/68060 hardware, hardware FPU/MMU behavior, AGA, RTG, and native FPC execution remain unverified until exercised on those systems.

## Release boundary

The initial release is a complete practical editor/build environment, not a visual form designer or source-level debugger. It does not claim full compatibility independent of the installed FPC. All completed emulator checks, generated executable hashes, commit identifiers, and untested native dependencies are recorded before Google Drive delivery.
