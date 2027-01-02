# CLAUDE.md: working on Blite
This file is for Claude (and other coding agents) working in this repository. It records how the project is built and tested, the
conventions the code follows, and the decisions already made, so that a new session doesn't have to rediscover them. Read it fully
before changing anything.

## The project and its owner
Blite is a small console text editor for Linux and Windows that uses the keymap and behavior of **BRIEF 3.1**, the DOS
programmer's editor. It has multiple buffers, tiled windows, BRIEF's virtual cursor, UTF-8, nano-compatible syntax coloring,
256-color themes, Go to routine (Ctrl+G) and per-project sessions. It has no macro language, on purpose.

The owner is **Mikael Egevig**, a Danish developer who used BRIEF for years. He knows C well (6-8 years professionally) and C#
well, and wants:

- **The name:** the project is **Blite**; `blite` (lowercase, in code formatting) is only the program file's base name — the
  command, `blite.exe` — and appears in file names and paths (`blite.cfg`, `.blite.cfg`, `~/.config/blite`). Write "Blite
  reads the file", but "start `blite` without file names".
- **US English** in everything: code, comments, messages, docs ("color", "gray", "recognize", "canceled", "neighbor").
- Faithfulness to BRIEF. When BRIEF did something a particular way, that is the default answer. Mikael is the authority on how
  Blite should ultimately behave: ask Mikael.
- Thorough testing before something is called done, and honest reports: say what was tested, what wasn't, and what can't be tested
  here.
- He tests on real machines (CachyOS and Ubuntu Server on x64, Windows on x64) and reports back.

The project history: Blite was written first in Go, then in C# (.NET), and is now C99. The C version started as a line-by-line port
of C# 1.5.2 and behaved identically, cell for cell. The C version is the only one now - the other two have been abandoned.

## Directions to the agent
Please always adhere to these wishes by Mikael:

* Aim for two weeks between releases. Release sooner only for serious bugs, such as data loss.
* Push back when you disagree with a request, and say why before you start. Be direct; don't just hint. Remind us of our rules,
  such as the release interval, when we're about to break them.
* Always code as a senior software developer making production-ready code.
* Always ask if you are in doubt about something or disagree with it: It is better to solve conflicts and errors up front than
  later on.
* Always code in OOP with one class in each `.c`/`.h` pair of files.
* Use meaningful type names instead of simple scalar types like `int` in future code; don't change existing code until asked to.

## Build, test, check
    make -j$(nproc)      # ./blite (gcc or clang; about 800 KB, 730 KB stripped); plain -j has no limit, so don't use it
    make test            # regression tests (needs Python 3 + pyte, see below)
    make style           # layout (astyle, .astylerc), braces and line width (tests/extra/cstyle.py; also Markdown's width)
    make format          # let astyle fix the layout; braces are yours to fix
    make expected        # record new expected test output (only for intended changes)
    tests/regex/run.sh . # regex engine against .NET's results (172,833 lines)
    make release         # static Linux x64/ARM64 + Windows x64/ARM64 in dist/ (zig)
    make windows-tests   # Windows test programs in dist/tests/ (zig; CI runs them on Windows)
    make generate        # after changing a .nanorc file, manual/ or the number of tests (CI checks it)
    ./blite --check-syntax   # every syntax pattern must be usable: "0 unusable"
    ./blite --check-manual   # links, Markdown the help can't show, and keys no section names: "0 problems"

**Before calling any change done**, run at least `make` (zero warnings), `make test` and `make style`. For changes to the regex
engine, syntax loading or `posix_regex.c`, also run `tests/regex/run.sh .` and `./blite --check-syntax`. CI
(`.github/workflows/ci.yml`) builds with gcc and clang with `-Werror`, runs everything above, runs the tests under AddressSanitizer
and UBSan, cross-compiles, and runs the static ARM64 build and both Windows .exe files on real runners.

**Only before a push**, run the tests with the sanitizers too (they take a while, so not for every change or commit). The build, as
CI does it:

    make clean && make -j$(nproc) CC="gcc -g -fsanitize=address,undefined -fno-omit-frame-pointer"
    ASAN_OPTIONS=log_path=/tmp/asan:detect_leaks=1 UBSAN_OPTIONS=log_path=/tmp/asan \
        make test CC="gcc -g -fsanitize=address,undefined -fno-omit-frame-pointer"
    ls /tmp/asan.*       # nothing = no reports

The harness ends Blite with SIGUSR1, which in a build with AddressSanitizer runs LeakSanitizer's check before Blite exits
(`platform/leak_check.h`), so that leaks are reported although no Blite exits normally; SIGKILL follows after 3 seconds.

Also run them with the static musl build that the releases use (`make linux-x64`, zig): C libraries differ in edge cases
(`strtol`'s overflow did once), and CI tests a release build only on ARM64, so a difference shows up there first:

    make linux-x64 && tests/run_suites.sh $PWD/dist/blite-linux-x64

Then with the static ARM64 build, the one CI tests, which runs here through qemu's user mode (`qemu-user-static` and
`qemu-user-static-binfmt`; if the kernel has forgotten the format, `sudo systemctl restart systemd-binfmt`):

    make linux-arm64 && tests/run_suites.sh $PWD/dist/blite-linux-arm64

`compile_flags.txt` gives clangd (the editor plugin) the Makefile's `CFLAGS`; keep the two in step.

**Gotcha:** `make CFLAGS=...` on the command line replaces the Makefile's `CFLAGS += -std=c99 -Isrc ...` entirely and the build
breaks. Pass extra flags through `CC` instead: `make CC="gcc -Werror"`.

**Cross-compiling** uses `zig cc`. The Makefile's default is the pip package (`python3 -m ziglang cc`, CI pins `ziglang==0.17.1`);
with a system zig use `make release ZIG="zig cc"`. Release builds are stripped (`-s`).

### The tests
`tests/` drives the real editor in a pseudo-terminal and reads the screen with pyte. Mikael uses uv, with the venv in the
repository's `.venv` (never a global folder, never plain pip):

    uv venv && uv pip install pyte
    source .venv/bin/activate

- `tests/run_suites.sh [blite]` runs the `t_*` suites listed at its top, all at the same time, and diffs their output
  against `tests/expected/`. Everything a run writes is in a folder of its own, `/tmp/blite-XXXXXX` (`mktemp`), removed when all
  is well; when not, its name is printed, and the diffs are there (`<suite>.diff`). Each suite has a time limit
  (`BL_SUITE_TIMEOUT`, 300 seconds), and the suites refuse to run as root.
- When a change is intended to alter what Blite shows (a message, the status line, a list's layout), check the diff is exactly
  that, then run `make expected`. Never run `make expected` to make a failure go away.
- `tests/t_compare.py` compares every screen cell (text and colors) of two builds over 10 scenarios:
  `OLD_BIN=... NEW_BIN=... python3 tests/t_compare.py`. Use it to prove a refactoring changes nothing.
- `tests/harness.py` has the `Ed` class for ad-hoc checks: start Blite with arguments, `send()` keys (`ctrl('g')`, `alt('b')`, raw
  escape sequences), `pump()`, then read `screen.display`. Writing a short script with it is the best way to look at what a change
  does on screen.
- After a key, the harness waits until Blite's output has been quiet for 30 ms (`settle`; `BL_QUIET`), not a fixed time, so the
  whole run takes about 30 s; use `pump(t)` only for what takes time on purpose (autosave, file watching), `wait_status` for
  a message that can come late, and `wait_screen(condition, what)` for anything else that must have happened before the next
  read, such as a popup closing. A lone Esc acts only after Blite's escape delay: the harness fixes it at 60 ms (removing
  `SSH_CONNECTION`, `SSH_TTY` and `BLITE_ESCDELAY`, which make it longer) and waits that much longer after Esc. A rare spurious
  diff on a busy machine can be a screen read before drawing finished: rerun before suspecting a bug, then make the test wait
  for what it reads.
- The tests can't run on Windows (they need `pty`). Windows behavior (console input, AltGr, keypad, Windows paths) can only be
  checked by Mikael on a real Windows machine: say so when a change touches `src/terminals/windows/`, `src/platform/` or anything
  `#ifdef _WIN32`. What needs no console can be a small C program in `tests/windows/` (`make windows-tests`), which CI runs on
  its Windows runners; `tests/windows/save_test.c` checks saving. They also run under Wine, with a prefix of their own (not
  `~/.wine`) and without `DISPLAY` and `WAYLAND_DISPLAY`. Blite itself doesn't draw properly under Wine in the test pty.

## Code conventions (C99)
These are Mikael's rules; follow them exactly.

- **Write production code, as a senior developer would.** Clear and maintainable over clever: no tricks or shortcuts, inputs
  validated, errors and edge cases (bad, empty, huge or overflowing values; platform differences) handled on purpose, and new
  behavior covered by tests.  If something is knowingly left "good enough for now", say so.
- **One "class" per `.c`/`.h` pair**, named after the type in snake_case (`StatusBar` lives in `status_bar.c`/`status_bar.h`), in
  folders by area (see the source map in CONTRIBUTING.md). Functions are prefixed with the class name:
  `status_bar_draw(StatusBar *self, ...)`.
- **The instance pointer of a class's functions is named `self`**: the first parameter (`status_bar_draw(StatusBar *self, ...)`),
  the object a constructor creates, and the local that a callback or command casts `context` or `base` to. (Not `this`, which is a
  C++ keyword.) Parameters of other classes keep descriptive names.
- **Opaque structs** when state is private: `typedef struct Document Document;` in the header, the struct defined in the `.c`, with
  `x_new`/`x_free`. Small value types or structs other code reads directly (EditorWindow, StringBuilder, InputEvent) are public
  with `x_init`/`x_free`.
- **Interfaces** are structs of function pointers: `Terminal` + `TerminalOperations`, `DocumentHost`, `PopupColoring`. Callbacks
  take a `void *context`.
- **Braces only where a body needs them** (Mikael's choice): an `if`, `else`, `for` or `while` body that is a single
  statement on one line has none, on its own line below the header; every other body has them, a single statement over several
  lines too. In an `if`/`else` chain, when one branch needs braces, every branch has them. `do` and `switch` always have braces.
  Allman braces (`{` on its own line) for functions and statements. The layout follows astyle with `.astylerc`; `make style`
  checks both (astyle can't check the braces, so `tests/extra/cstyle.py` does), and `make format` fixes the layout.
- **No tuples in spirit**: don't return several values through ad-hoc out-parameters when a small named struct says what they are.
- **Maximum line width is 131 characters**, in code, comments and docs (not 78, 79 or 80): don't wrap earlier than that.
  `make style` checks it, in the C source and the Markdown files (apart from tables and code blocks).
- **Markdown: no empty line after a heading** (Mikael's choice): its text starts on the next line, also below a `<!-- keys: -->`
  comment. GitHub and Blite's help read it alike. `make style` checks it in the repository's Markdown files.
- Comments are `/* ... */` only, never `//`. Headers say what a function does and who owns what it returns; don't narrate the
  obvious.
- Header guards: `BLITE_<FILE>_H`. Includes: the file's own header first, then `<system>` headers, then project headers
  (`"folder/file.h"`, relative to `src/`), each group sorted.
- **No global mutable state.** Everything hangs off the `Editor`. The exceptions are what signal and console handlers need: the
  signal self-pipe in `unix_terminal.c` (SIGWINCH, SIGHUP, SIGTERM), `stop_event` in `windows_console.c`, and the failed system
  calls in `platform/system_errors.c`, which are kept for the process as `errno` is (Mikael's choice).
- **Memory:** `mem_alloc`, `mem_zalloc`, `mem_realloc` and `mem_strdup` (`foundation/memory.h`) never return NULL; use them, not
  raw `malloc`. Document ownership in comments: "malloc'd" for returned strings the caller frees, "owned" on struct fields. Every
  `x_new` has an `x_free`.
- **`bool`** (`<stdbool.h>`, with `true` and `false`) for every symbol that means yes or no: functions, fields, parameters and
  locals. Never for a value that only happens to be 0 or 1 (a count, a width, an exit status) or for a function that returns 0 or
  -1. A header that uses `bool` includes `<stdbool.h>`; a `.c` file does only if its own header doesn't. Windows' `BOOL` is only
  for the Windows API's own values.
- **`rune`** (`foundation/rune.h`, `int32_t`; Mikael's choice, as in Go) for every symbol that holds one character, a Unicode
  code point: `rune c`, `const rune *text`, and `RuneList` (`foundation/rune_list.h`) for lists of them, such as lines. Signed, as
  -1 means "no character" in places. A number that is only sometimes a character (a regex instruction's operand, a key code)
  stays `int`, and so do positions, counts and widths, also when they count characters. `IntList` is for lists of numbers.
- **Text:** strings are UTF-8 `char *`. Lines are `RuneList`s of Unicode code points. Screen widths come from
  `characters/display_width.h` (double-width CJK and emoji, zero-width combining marks); never use byte or code-point counts for
  alignment on screen.
- `document_line()` returns a pointer that is valid only until the document changes. `sb_text()` likewise until the builder
  changes.
- Zero warnings with `-std=c99 -Wall -Wextra -pedantic` on gcc and clang, and through zig for Windows. POSIX code goes behind
  `#ifndef _WIN32` and Windows code behind `#ifdef _WIN32`; the Windows-only files compile to an empty unit elsewhere.

### Generated files: don't edit by hand
- `src/characters/unicode_tables.c`, from `tools/gen_unicode.py` (`make unicode`; the result depends on the Python's Unicode
  version).
- `src/highlighting/builtin_syntaxes.c` and `LICENSE-SYNTAXES.md`, from `builtin_syntaxes.nanorc`, `nano-syntax/`, `more-syntax/`
  and `tools/syntaxes_intro.md` (`make generate`). Edit the `.nanorc`, then regenerate.
- `src/help/manual_files.c`, from `manual/*.md` (`make generate`, `tools/gen_manual.py`).

`make generate` is deliberately not an automatic dependency: git doesn't keep file times, so a fresh clone must build without
Python.

Adding or changing a command or key: see `.claude/rules/commands.md` (loads when you work in `src/commands/`). Always update the
manual (`manual/`, which is the Alt+H help) with it, and README.md's feature lists when it is a new feature.

## Decisions already made (don't undo without asking)
- **Status line:** messages on the left, fields on the right, every field followed by two spaces and none padded to a fixed width,
  in this order: `Alt+H=Help` (always first, so that it never moves: new users find the help, and it marks where the fields
  begin; Mikael's choice, 2027-01-02; left out first when the screen is too narrow for the fields, or for them and a message, and
  not shown in popups and at prompts, whose hints take the whole line), `Ovr`, then `Rec`/`Paused` (only while on), the syntax
  (`Markdown`; names in `syntax_title.c`; nothing for nano's `default` syntax or with coloring off, and left out next, likewise;
  a message too long for the fields left takes the whole line), the encoding (`UTF-8`, `UTF-8 BOM` or `Latin-1`), the line
  endings (`LF`/`CRLF`/`CR`, or `MIXED`), `RO`/`RW`, `Size:` (only while a block is marked: `lines x chars` for Alt+C, the total
  number of characters for the others, Alt+L included), `Line:` and `Char:`. No asterisk for a modified buffer: that is in the
  window title. There is **no clock**: it was removed in 1.6.0 together with the `-c` option, and Blite now sleeps until input
  instead of waking every minute. Don't bring either back.
- **Window title:** the file's full path, with `~` for the home folder (`file_names_for_display`; Mikael's choice: a file outside
  it stands out; also in the buffer list and Alt+F), then `*` if modified: `~/TEST.md*`. Not the syntax: it was there briefly, but
  can confuse users, so it is on the status line. When the path is too wide, `file_names_shorten` puts `…` for middle folders. No
  path for a buffer without a file; one can have a label instead (`document_set_label`: F10 `run`'s "(run: make)").
- **Window borders** on all sides by default, as in BRIEF: neighbors share the border between them, and the current window has a
  double line all around (`window_borders.c`), and its title, the path, is yellow (`COLOR_CURRENT_TITLE_NAME`; Mikael's choice,
  2027-01-02, after the double line alone was hard to see in urxvt; BRIEF had a "selected title color"). Alt+F1, `--no-borders` and
  `borders = no` leave only the title rows and a line between side-by-side windows, so the titles are always there. The test
  harness starts Blite with `--no-borders`, except in `t_borders`.
- **Trailing spaces and tabs** always get a green background from the highlighter itself (not from rules in the syntax files): in
  every syntax, without one, and with syntax coloring off. **Saving can strip them** (undoable): off by default,
  `--strip-trailing`, `strip_trailing = yes|no` in `[settings]`; never in Markdown and diff/patch files (by syntax name or
  extension), where they mean something.
- **Word stops** (`src/editing/word_stops.h`; Ctrl+Left/Right, Ctrl+Backspace, Alt+Backspace): words of letters, digits and `_`,
  and every run of punctuation (`->`, `]++;`) being one stop; Ctrl+Right stays on the last word of the file. It is BRIEF's rule
  for C files (`.c_next_word` in SEARCH.CB), checked against BRIEF 3.1 itself, and agrees with the example in its manual (page
  39). BRIEF used white space alone in other files; Blite has one rule for all files, as Mikael chose.
- **Backspace at the start of a line joins it to the line above** in insert mode (in overstrike it goes to the end of that
  line), except in the window's top line. BRIEF 3.1 did nothing there in either mode (tried in it): Mikael found that one of its
  only annoyances, so never repeat it. Elsewhere Backspace is BRIEF's: a tab goes as a whole, past the end of a line it goes to
  the line's end, and in overstrike a character becomes a space, the line's last one is deleted, and a tab only moves left.
- **Tab and Shift+Tab on a marked block** (`blocks_indent_block`) write each line's whole indentation anew, with tabs or (with
  `--no-use-tabs`) spaces only, so a line never mixes the two, and they also move lines without indentation; empty lines stay
  empty. BRIEF added a tab after the indentation there and moved only indented lines (HELP.TXT, `slide_in`). Mikael chose Blite's
  way: "Blite does it better than BRIEF and BRIEF should never be the limit." Tested in `t_tabs`; the manual says so.
- **Visible tabs** (`--show-tabs`, `show_tabs`, F10 `show_tabs`): `→` and then `·` up to the tab stop, in the theme's `COLOR_TAB`.
  Off by default. Spaces are never shown, so a dot always means a tab.
- **The current line's highlight** (`--highlight-line`, `highlight_line`, F10 `highlight_line`): on by default,
  only in the current window, and only in 256 colors with a theme that has its own background, as 16 colors have no subtle one.
  Blocks, matches, backgrounds from the syntax and the ruler are drawn over it.
- **The scrap and the system's clipboard are one** (`src/core/shared_clipboard.h`; on by default, `--no-clipboard`, `clipboard`):
  copying and cutting write it, and Ins looks first whether another program has changed it. Windows API; `wl-copy`/`wl-paste` or
  `xclip`, with a time limit; else OSC 52, only for copying. **Never let a test or a trial run reach the user's real clipboard:**
  `tests/harness.py` removes `WAYLAND_DISPLAY` and `DISPLAY`; do the same for Wine.
- **The help is the manual** (`manual/`, GitHub Markdown, embedded by `make generate`; read by `src/help/`, shown by
  `dialogs/help_browser.c` and `help_viewer.c`). Alt+H works as BRIEF's help did, in popups (Mikael's choice over a read-only
  buffer, to stay true to BRIEF): a Help Menu of the pages that `manual/README.md` lists, with "Key-specific help" third; a menu of
  the chosen page's `##` sections; then the section, with links (Tab, Enter, Backspace) and Keypad minus back to the menu. Esc goes
  back one step (to the menu, or to key-specific help's question, as BRIEF did there; BRIEF left the help from a menu's page,
  Mikael's choice over it). The bottom of its frame lists the keys its `<!-- keys: -->` comments name (Alt+0 to Alt+9 as
  "Alt+digit"), so that they can't go out of date; a section whose keys need more than `MANUAL_KEYS_MAX_WIDTH` (68) columns must be
  split. Alt+H there shows the keys, as in every popup (below; before, Alt+H did nothing in the help, Mikael's earlier choice). A
  page without `##` sections opens at once. Only the Markdown that `markdown_page.h` lists is shown as such; `--check-manual`
  reports the rest, links that lead nowhere, keys that no `<!-- keys: -->` comment names, and keys lines too wide.
- **The manual's sections** start with a synopsis table of their keys, one row per function, and then have one feature to a
  paragraph (Mikael's choice, 2027-01-02; the rules are in CONTRIBUTING.md, "Writing the manual").
- **Completion** (Tab at the prompts): completes as far as all names agree; only when that adds nothing does it open a list, also
  when the answer is already the only name (which is then selected among the others; Mikael's choice, 2027-01-02). The F10
  commands, their descriptions and what can follow them are in one table, `commands` in `extended_commands.c`: a new command only
  goes there (and in the manual, `manual/commands.md`).
- **Empty lines at the end of the file** are removed when saving (`--strip-empty-lines`, `strip_empty_lines`): on by default, never
  in diff/patch files, but also in Markdown. `strip_trailing` stays off by default, as trailing whitespace can mean something and
  removing it changes lines the user never touched; and nothing in between, such as only changed lines (Mikael's choice).
- **Undo** (`undo_history.c`; as BRIEF 3.1, tried in it): moves of the cursor and changes of the mark are undo steps too, recorded
  at the end of every command by `editor_dispatch`, so a command does nothing for it itself. Ten single moves in a row join the
  oldest five. Such a step has no operations, doesn't make the buffer modified, and is dropped first when there are too many.
  Mikael chose two things that BRIEF does otherwise: redo still works after moving the cursor (only a change to the text ends it),
  and typing is undone by words between spaces, not in smaller pieces.
- **Lines below the end of the file** (as in BRIEF): Down and PgDn go on below the end. They are empty lines
  that only the cursor uses: `document_line` gives an empty line there, and inserting there (`document_insert`) first adds the
  lines up to it, in the same undo step, without an empty line after pasted lines. Enter only moves down there; the keys that
  delete do nothing. Search and character blocks treat a place below the end as the end of the last line
  (`editor_window_cursor_in_text`, `marked_block_of`). Line and column blocks keep their lines below the end (`lines_below_end`,
  `is_below_end` in `marked_block.h`), as BRIEF 3.1 does (tried in it): they are copied, cut, written and drawn as empty lines,
  and a command that changes text leaves a block entirely below the end alone. The cursor goes at most the window's
  text rows less one below the last line (`editor_window_last_cursor_line`; BRIEF used the screen's), and no scrolling puts the
  top row below the last line (`editor_window_scroll_to_cursor`, PgDn), so the file's end stays in sight: Mikael's choice over
  BRIEF, whose PgDn could scroll the file out of the window. Pasting columns adds no line for the cursor anymore.
- **The cursor in virtual space** (past the end of a line, inside a tab, below the end of the file) keeps its insert or
  overstrike shape and stops blinking, the same on every platform (Mikael's choice over BRIEF's separate shapes); the Linux
  console, whose cursor always blinks, adds its steady software cursor, a light gray cell (`unix_set_cursor_shape`).
- **F10 `reform`** (`paragraph_reader.h`; BRIEF's name): the margin is the column before the ruler, a number, or 70. Comments are
  found by their signs, not by the syntax, so it works with coloring off. A word that would mean something else at the start of a
  line (`-`, `12.`, `#`, `*/`) is never put there. In Markdown the rendered page must stay the same.
- **The cursor's color** (`theme_cursor_colors`) is the theme's on the text, but black or white, like the text there, on a marked
  block, a search match and the status line's prompts, as in DOS. `screen_flush` sends it when it changes.
- **Saving** (`fs_save_file`) writes a new file in the same folder, flushes it, and renames it over the old one (`ReplaceFileW`
  on Windows), keeping permissions, owner and extended attributes; links are followed so that they stay links. A file with
  several names, or in a folder that takes no new files, or whose owner or attributes can't be kept, is written in place.
- **Backups** (`.bak`) are off by default since 2.1.0 (Mikael's choice over BRIEF's default): `--backups`, `backups = yes`,
  Ctrl+W, F10 `backups`. The backup keeps the full name (`foo.c.bak`), so that `foo.c` and `foo.h` don't share one.
- **Ctrl+Break never stops Blite** on Windows (Mikael's choice): the console's control handler ignores it, and a Ctrl+C that
  another program sends. While the Alt+Z shell or F10 `run` has the console, both stop only the program Blite started.
- **Recovery files** (`sessions/recovery_store.h`): when Blite is stopped from outside (SIGHUP, SIGTERM, a terminal that is
  gone, the Windows console closed, logging off), the terminal gives `INPUT_STOP`; `InputQueue` calls the editor, which writes
  recovery files for modified buffers, saves the session and exits, without asking anything. They are in a private folder
  (`user_folder_state_path()/recovery`), one per buffer and process, offered (`[ynd]`) when their file is opened by a later Blite
  if the one that wrote them no longer runs. Saving, deleting the buffer and an exit the user chose delete them. Autosave
  (`--autosave N`, `autosave`) writes them after N idle seconds; 30 by default (Mikael's choice). Never the file itself.
- **Line endings are kept line by line** (`Document`'s `endings`, one per line): a file with mixed LF, CRLF and CR is saved as it
  was read. CR LF, LF and CR all end a line, wherever they are (Mikael's choice: what users expect; before 2.3.0 a lone CR was a
  character in a file with LFs). A new line gets the ending of the line it is made from, joined lines the lower one's (but removing
  the last lines leaves the line above with its own), and every undo record carries the endings of the lines it covers, so undo and
  redo restore them exactly (`EDIT_LINE_ENDINGS` records a change of endings alone: F10 `line_ending`, a reload). The status line
  shows `MIXED` for more than one kind (Mikael's choice), and opening such a file says "Mixed line endings in a.txt: 120 CRLF, 3
  LF; saving keeps them." New files, and files without any line ending, get `--line-ending` (`line_ending`): LF by default, CRLF on
  Windows (Mikael's choice). The clipboard gets plain text.
- Files that aren't valid UTF-8 are read and written as Latin-1, byte for byte. The UI calls this "Latin-1" (not "8-bit").
- **Themes:** `brief` (default, BRIEF blue), `dark` (nano's look), `light`, `mono`. `--colors 16|256`; 256 colors by default on
  Windows.
- **Files changed by other programs** (`file_reloader.c`): an unmodified buffer is reloaded, for a modified one
  the user is asked. The terminals wait for `FileWatcher` (inotify, Windows change notifications) along with the input, so nothing
  polls; the files are also checked when the terminal reports the focus, after Alt+Z and before saving, as a watch can miss
  changes. Only those three may ask: a watched change can come while the user types, so it only shows a message for a modified
  buffer. A reload is one undo step. On by default; `--no-auto-reload` and `auto_reload = no` turn off all of it.
- **Other editors:** open-source projects (brief.el, GNU nano) may be credited; ask before naming a commercial editor in anything
  checked in. Notes about where an idea came from belong in IDEAS.md, which is not checked in.
- **Task lists** (TODO.md, checked in so that others can follow the work): every task is a heading of its own, such as
  `### BLOCK-INDENT: Tab on a block keeps the whitespace`, with a short name in capitals, never a table row or a `- [ ]` item, so
  that Ctrl+G (Go to routine, which lists a Markdown file's headings) finds them all. A finished task's heading is removed, in the
  commit that finishes it.
- **Popups fit their contents** (Mikael's choice): every list (`popup_list_show`: the buffer list, Go to routine, the Tab lists and
  the file navigator, the help's menus) is as wide as its items and title need, at least 20 columns (`MIN_WIDTH`) and at most the
  screen's width. A help page (`help_viewer.c`) is up to 80 columns wide, as its text is wrapped to it, and no taller than its
  text (at least 3 rows); only a table or code that needs more widens it, up to the screen less two columns on each side, and
  then all its text is wrapped to that width (Mikael's choice, 2027-01-02). A new popup must do the same, never take a fixed
  size.
- **The routine list** (Ctrl+G; `navigation/routine_signature.h`, `routine_filter.h`): the line number first (a mental map of the
  file), then the name, a little brighter (`COLOR_ROUTINE_NAME`), the parameters, and `→` (not `->`, which is code in C++, Rust and
  Python) with the type returned, `void` too; then the modifiers (`static`, `public`, `async`, ...) in brackets in their order,
  quieter (`COLOR_TITLE`), with `proto` for a prototype: `editor_free(Editor *self) → void [static, proto]`; keywords that only say
  it is a routine (`function`, `def`, `fn`) are left out. In C and C++ also typedefs, and prototypes in module scope (at the start
  of a line); never an enum's constants; `#define`s and globals wait. A line that can't be split cleanly is shown as it is, never
  guessed at. Typing filters the list: the names holding the text anywhere, ignoring case (for now), never the parameters; the text
  is in the bottom of the frame and marked as a search match; a text nothing holds empties the list, and Backspace brings the
  routines back. All Mikael's choices; BRIEF listed only the names.
- **The buffer list** (Alt+B): number and name columns as wide as their widest entry (names capped at 40 columns). Deleting a
  buffer that is shown (Alt+D, Del or keypad minus, also held down) shows the next one in the list; deleting the last one leaves an
  empty buffer. Typing filters the list as the routine list's (the shared `dialogs/list_filter.h`): the names, or the paths once a
  `/` (or the system's separator) is typed; the buffers keep their numbers. So the commands are on Alt+E, Alt+D and Alt+W, not
  BRIEF's plain E, D and W, and `-` is typed into the filter, as names hold it (Mikael's choices; BRIEF ignored typing there).
- **Alt+H in a popup** (`dialogs/keys_popup.h`; Mikael's choice: in every popup, the help's own too) shows a small popup,
  "Keys", listing the popup's hint one key a line, as two columns, built from the same `key=action` text (`Enter=edit`, two
  spaces apart) the popup shows on the status line or its frame, so the two can't disagree. A new popup must take Alt+H too.
  (A message on the status line would hide the very hints it points to.)
- **Error popups** (`dialogs/error_popup.h`; Mikael's choice over BRIEF, which had none): only errors where text is at risk, or a
  file asked for can't be opened, get one: a failed save (then Enter asks for another name, as BRIEF's Alt+O did after a failed
  write, and saves again, under the same name if it is kept; Esc leaves the buffer modified), a marked block that can't be written,
  a file that can't be opened (its folder doesn't exist, or it can't be read; at Alt+E and for the files named at the start, as no
  buffer would show it; Mikael's choice, BRIEF said "Invalid path specification." or didn't start), and an autosave that can't
  write a recovery file (once, until one is written again; shown by the main loop, never from inside the wait for input). Only
  Enter and Esc close it, so that typing can't by accident. The question whether to restore a recovery file is asked in the same
  popup (`error_popup_ask`, titled "Recovery", keys as `y=restore`): only y, n, d and Esc answer it, Esc meaning n, so that nothing
  is lost. Every other error stays on the status line, white on red, except failed system calls that nothing else reports.
- **Every system call's result is checked** (Mikael's rule: never ignore a failure). A failure the caller can't report (closing a
  file after reading it, flushing a folder after saving) goes to `platform/system_errors.h` with `SYSTEM_ERROR` or
  `SYSTEM_ERROR_WINDOWS`, which keep the call and `__FILE__`/`__LINE__`; the main loop shows each in the error popup with a request
  to report it, and `main` writes what is left on stderr once the terminal is restored. Reasons come from
  `platform/error_reason.h`, the same on Linux and Windows (Mikael's choice): Blite's own list, with glibc's words ("Permission
  denied" for `EACCES` and `ERROR_ACCESS_DENIED`), so that musl builds read alike too; an error not in it gets `strerror` in the C
  locale, or `FormatMessageA` in US English with the number, else the number alone. Never show a bare error number or call
  `strerror` directly. Cleanup in a function with several calls uses `goto` to one label, never `setjmp`.
- **An empty answer ends the command, as Esc does** (Mikael's choice; BRIEF does so too, except that it says "No pattern
  specified." for an emptied F5 or F6): at every question but F6's replacement, where empty deletes the matches. Alt+O with the
  name left as it is ends the same way. A new question must do the same.
- **Search and translate with a marked block** stay inside it; without a mark they use the whole buffer. They lock the block
  (`marked_block_lock`): both ends stay when the cursor moves, until Esc or the mark key removes it. Mikael chose this over
  BRIEF's way, knowing that a search can't extend a block anymore, so that mistakes don't cost the user the block.
- **Read-only buffers:** every command that changes text or saves starts with `command_can_change` (or checks
  `document_is_read_only`); a new one must too. Alt+O is the exception (Mikael's choice): it gives a read-only buffer a file of its
  own, and the buffer becomes `RW`. The session's `read-only` is `true` (asked for) or `disk` (the file's permissions, checked
  again at every start), and absent otherwise.
- **The project file** `.blite.cfg` makes a folder a project; the user creates it, or asks Blite to with `--new-session` (`-s`);
  Blite never creates it otherwise. Blite uses the first one found going up from the folder it starts in
  (`src/configuration/project_file.h`); without one there are no project settings, no session, and nothing is written. One deleted
  while Blite runs is not created again, and one Blite cannot read is never written.
- **Settings** come from `BLITE_FLAGS` (renamed from BRIEF's `BFLAGS` to avoid clashes with other BRIEF clones; `BFLAGS` is not
  read), then the global `~/.config/blite/blite.cfg` (on Windows under `%USERPROFILE%`; `$XDG_CONFIG_HOME/blite` on Linux if
  set; `src/configuration/user_folder.h`), then the project file's `[settings]`, then the command line, each overriding the one
  before. `BLITE_FLAGS` comes first because the global file is meant to replace it. Both files use named keys read by
  `editor_settings_read_section`. Blite never writes or creates the global file, and it holds no session. No per-file-type
  settings yet. Blite writes configuration files with LF only.
- **Options** are GNU style: long names, with a short form only for what is typed routinely (`-r` readonly, `-w` writable,
  `-s` new session, `-n` no restore, `-t` tab width, `-h`, `-v`). On/off options have a `--no-` form and never toggle; values
  follow a space or `=`. The settings have the same names with `_` for `-` (`restore_session` for `--restore-session`, which has
  `--restore` and `-n` for short), and so do the F10 commands that change them (`use_tabs`, `auto_indent`; the older F10 names,
  BRIEF's `use_tab_char` among them, still work without being listed), so that they can be names in a macro language someday. The
  names with `-` (Blite 2.0) are still read, but only mentioned in the changelog and the manual's Settings section
  (`manual/settings.md`); `on`/`off` mean `yes`/`no`. `--new-session` is refused in `BLITE_FLAGS`.
- **`--syntax-folder DIR`** (`syntax_folder`) reads a tree of nano syntax files, so that users can update the syntaxes should
  Blite no longer be maintained. The setting is only read from the global file: a project from somebody else must not point Blite
  at other files.
- **`[startup]`** in the global file lists files (`open = "~/..."`) opened at every start, always: also when a session is
  restored and files are named on the command line. Few will use it (Mikael: a global TODO.md). Only in the global file.
- **Paths in configuration files** always use `/` (on Windows too) and `~` for the home folder (`file_names_to_portable`,
  `file_names_from_portable`); session paths are relative to the project folder.
- **Tests** never see the user's own configuration: `tests/harness.py` points `XDG_CONFIG_HOME` at an empty folder and clears
  `BLITE_FLAGS`, and points `XDG_STATE_HOME` (recovery files) at a folder of each suite's own in the run's folder, emptied
  when the suite starts (a Blite whose terminal a test closes gets SIGHUP and leaves recovery files).
- **Sessions:** kept in the project file. Saving reads the file again and rewrites only the session's sections, keeping every other
  section (and the comments before the first one) as the file holds them then. The session is key = value, format version 2,
  described in `src/sessions/session.h` and `key_value_file.h`. It is always restored; files named on the command line are added to
  its buffers, the first one shown in the current window. Only open buffers are recorded (nothing about closed or deleted ones),
  and only files inside the project folder tree: paths leading outside it are neither written nor read. A later change must keep
  reading version 2, or raise the version. Blite 1.6's `.blite-session` files are not read.
- **No network code at all** (Mikael's principle, 2027-01-02: "People should be safe and confident about using Blite."): Blite
  never goes on the network itself, and nothing that needs it gets in, however useful. Files on network shares are only files to
  Blite: the system reaches them. So there is **no check for new versions** (considered by Mikael and Claude, 2027-01-02, and not
  done): telling on the status line at the start that a newer Blite is out would be nice, but it would need network code, and it is
  a lot of work too (HTTP over TLS from C99 on Linux and Windows). Package managers (the AUR's `blite-bin`) already tell users
  about new versions, and GitHub's Releases page can be watched. Don't suggest either again unless Mikael asks.
- **Wildcards** (`*`, `?`, `[a-c]`, `**`) are expanded by Blite itself, on the command line and in Alt+E, identically on Linux and
  Windows.

## Syntax files and the regex engine
Details are in `.claude/rules/syntax-and-nano.md` and `.claude/rules/regex-engine.md`, which load when you work on the matching
files. In short: `nano-syntax/` is an unmodified copy of GNU nano 9.4's syntax files (GPL-3) and must stay that way, with no local
additions; `more-syntax/` is an unmodified selection from another collection (GPL-3), read last; both are embedded in the
executable, never read at run time; the built-in syntaxes are Blite's own; and `src/regex/` is Blite's own engine, whose results
must stay identical to .NET's (`tests/regex/run.sh .`).

## Releases
1. Add a section at the top of `CHANGELOG.md` with a heading such as `## Blite 1.6.1 (2026.12.12) C99`: "Blite", the version, the
   date and the language. `tools/release_notes.sh` finds the section by the version alone.
2. Set `EDITOR_VERSION` in `src/core/editor.h` (`tools/version.sh` prints it).
3. Commit, then tag `vx.y.z` and push the tag. `.github/workflows/release.yml` checks that the tag matches `EDITOR_VERSION`,
   tests, builds, packages (`tools/package.sh`; `tools/linux_packages.sh` for .deb and .rpm) and creates a **draft** release on
   GitHub with the CHANGELOG section as its text (`tools/release_notes.sh`, which joins the wrapped lines).
4. Mikael tries the archives of the draft, above all on Windows, and publishes it on GitHub's Releases page.
5. After publishing: `tools/aur_update.sh x.y.z` sets the AUR package `blite-bin` (`tools/packaging/aur/PKGBUILD`, the static
   release builds unchanged) to the release and writes its `.SRCINFO`; commit both. Then the AUR repository gets the two files
   (how is in CLAUDE.local.md).

Don't push, tag or publish without Mikael asking for it.

## Licensing
Blite is under the GPL, version 3 or later (`LICENSE`, copyright Mikael Egevig; BSD 3-Clause before 2.0), so that it can embed the
syntax files of `nano-syntax/` (GNU nano's) and `more-syntax/` (Galen Guyer's collection), which are under the same license.
Anything new that is embedded or linked must be compatible with it. The authors' notices must come with every copy: the embedded
files have no comments, so `LICENSE-SYNTAXES.md` is in every release archive. README.md credits both projects; keep those sections
accurate when the folders change.

## Where things are
README.md is short on purpose (Mikael's choice): what Blite is, its feature lists, installing, where the manual is, the license and
the credits. Everything about using Blite is in `manual/`; building, the tests, the source map and the project's story are in
CONTRIBUTING.md. CHANGELOG.md has the history. `tests/README.md` describes every test.
