# Contributing to Blite
This is for those who want to build Blite, change it, or know how it is made. Using Blite is described in the
[manual](manual/README.md), which is also its help (Alt+H). Problems and ideas are welcome on
<https://github.com/archfrog/Blite/issues>.

## Building
Any C99 compiler and `make`. On Arch-based systems such as CachyOS: `sudo pacman -S base-devel git`.

    git clone https://github.com/archfrog/Blite blite
    cd blite
    make -j$(nproc)          # builds ./blite, one job per processor core
    sudo make install        # /usr/local/bin/blite, and the documentation in /usr/local/share/doc/blite
    make install PREFIX=~/.local     # or just for you

The syntax files are part of the executable, so there is nothing else to install.

**Cross-compiling** uses `zig cc` (`pip install ziglang`, or a zig from your package manager: `make ZIG="zig cc" ...`):

    make linux-x64           # static, runs on any x64 Linux distribution
    make linux-arm64         # static, e.g. Raspberry Pi 4/5 with a 64-bit OS
    make windows             # dist/blite-win-x64.exe and dist/blite-win-arm64.exe
    make release             # all four

On Windows itself it also builds with MinGW-w64 or clang (`cc -std=c99 -O2 -Isrc -o blite.exe <all .c files under src> -lshell32`).

`blite --check-syntax` reports any pattern in the syntax files it can't use, which is handy when you write your own `.nanorc`
files.

## Development
    make test        # regression tests: drive ./blite in a pseudo-terminal (Python 3 + pyte)
    make expected    # record the tests' new expected output after an intended change
    make style       # the layout (astyle, with .astylerc), the braces and the line width; needs astyle
    make format      # astyle fixes the layout
    make generate    # after changing a .nanorc file or manual/ (embeds them), or the number of tests (README.md gives it)

`tests/README.md` describes the tests, including a check of the regex engine against 161,000 results from .NET's regex engine.
GitHub Actions builds all four targets and runs the tests on every push; pushing a tag such as `v1.6.1` builds the release
archives and puts them in a draft release on GitHub, to be tried and then published by hand.

The rules for the code are in [CLAUDE.md](CLAUDE.md), which the AI that writes Blite follows too: C99, one "class" per `.c`/`.h`
pair, `self` for the instance, braces only around bodies of more than one line, `/* */` comments, lines of at most 131 characters,
and US English. Before a change is done, `make` must give no warnings, and `make test` and `make style` must pass. Some files are
generated: `make generate` after changing a `.nanorc` file, `manual/` or the number of tests, and `make unicode` for the Unicode
tables.

The screenshots in `images/` show the real Blite on its own source code, drawn cell by cell from the screen: they are taken with
`tools/screenshots.py` of the website's repository (<https://github.com/archfrog/brief-editor.org>), as the website's are.

## Source map
The code follows the C# version's structure: one "class" per `.c`/`.h` pair, in folders by area. A class is a struct plus functions
prefixed with its name (`document_insert_text(document, ...)`); structs whose state is private are opaque (declared in the `.h`,
defined in the `.c`). Interfaces are structs of function pointers (`Terminal`, `DocumentHost`, `PopupColoring`), and commands are
`void command(void *context)` functions bound in the `Keymap`.

| Folder | What lives there |
|:--|:--|
| `src/main.c` | Entry point: parses the command line, opens the terminal, runs the editor |
| `application/` | `command_line` (options and BLITE_FLAGS), `editor_settings` (the options, and reading `[settings]`) |
| `configuration/` | `config_file` (reading `blite.cfg` and finding `.blite.cfg`), `user_folder` (`~/.config/blite`), `key_value_file` + `key_value_section` (reading the key = value format) and `key_value_writer` |
| `core/` | `editor` (owns everything, main loop, key dispatch), `document_list`, `wildcards`, `file_names` |
| `commands/` | The BRIEF commands in groups that bind their own keys: `cursor_commands`, `editing_commands`, `block_commands`, `search_commands` (+ `translate_session`), `file_commands` (+ `file_reloader`), `window_commands`, `macro_commands`, `bookmark_commands`, `general_commands`, `extended_commands` (F10), `paragraph_commands` (F10 `reform`), `navigation_commands` (Ctrl+G) |
| `documents/` | `document` (text as lines of code points, editing, load/save), `undo_history`, `document_kind`, `file_codec`, `line_ending`, positions and marks |
| `tiling/` | `editor_window`, `tile_node` (the split tree), `window_manager` |
| `rendering/` | `screen` (double-buffered cells), `editor_renderer`, `window_painter`, `window_borders`, `status_bar`; colors: `themes`, `theme`, `ui_color`, `xterm256_palette`, `rgb_color`, `color_depth` |
| `editing/` | `marked_block`, `line_sorter`, `paragraph_reader` + `paragraph` + `line_start` (reformatting), `word_stops`, `scrap`, `bookmark_table`, `keymap` |
| `searching/` | `brief_pattern_translator`, `compiled_pattern`, `document_searcher`, `replacement_builder` |
| `regex/` | The regular-expression engine: `regex_parser` (pattern to tree), `regex_program` (tree to instructions), `regex` (backtracking matcher with a step limit), `char_set` |
| `highlighting/` | `syntax_library` (reads nanorc files), `posix_regex` (nano's regex dialect), `syntax_highlighter`, `syntax_title`, `builtin_syntaxes`, `syntax_color_mapper`, `nano_color_names` |
| `dialogs/` | `prompter` (with `prompt_history_walk`: Up and Down), `popup_list`, `list_filter` (typing in the routine and buffer lists), `error_popup`, `completion_list`, `completion_popup`, `file_name_completer`, `help_browser` (Alt+H), `help_viewer` |
| `help/` | The manual as the help shows it: `manual` (the pages of `manual/`, embedded in `manual_files.c` by `tools/gen_manual.py`), `markdown_page` and `markdown_inline` (GitHub Markdown), `styled_text`, `help_layout` (lines at a width) |
| `navigation/` | `routine_finder`, `routine`, `routine_signature` (a declaration laid out name first), `routine_list_coloring` |
| `sessions/` | `session` (the session in the project file `.blite.cfg`), `session_entry`, `session_layout_node` (the remembered window tree), `session_bookmark`, `recovery_store` (recovery files) and `recovered_text` |
| `input/` | `input_queue`, `keystroke_recorder` |
| `terminals/` | `terminal` (the interface), key events and `paste_batch` (pasted text from key presses); `unix/` (termios, poll, escape-sequence parser) and `windows/` (console API, key decoding) |
| `characters/` | Unicode categories, case mapping and display widths (`unicode_tables.c` is generated by `tools/gen_unicode.py`) |
| `foundation/` | `string_builder`, `rune`, `rune_list`, `int_list`, `pointer_list`, `string_list`, `string_map`, `line_list`, `utf8`, `memory` |
| `platform/` | `file_system`, `process`, `helper_program`, `clipboard`, `file_watcher`, `clock`, `arguments` (POSIX and Windows), `system_errors`, `wide_text` (Windows), `leak_check` (sanitizer builds: the tests' leak check) |

Conventions: C99, `-Wall -Wextra -pedantic` with no warnings, no global state outside the editor, and braces only around a body of
more than one line (and on every branch of an `if`/`else` chain where one needs them). `tools/gen_builtin.py` turns the `.nanorc`
files into C.

## History
I, Mikael Egevig, designed Blite, and Claude Opus 5.5, an AI model made by Anthropic, wrote it. Claude Opus 5.6, a newer model from
Anthropic, reviews the project now and then as a second opinion. I decide how Blite behaves, set the rules for the code, and test
it on real machines. I sometimes edit the documentation, but I haven't written a single line of the code: I wanted to see what
today's AI can and cannot do. I scorned AI for a long time, because I had only tried weaker models. If you feel the same way, try a
capable one before you decide.

Blite has been written in three languages:

* **Go**, because I forgot to say which language Claude should use. I don't use Go myself.
* **C#**, because I know it well, and I wanted to see whether a .NET console program is almost as fast as one in C. It is.
* **C99**, because it gives a small, static executable and code that is easy to port. In time, Blite will hopefully also run on
  macOS and the BSDs.

If you wonder why the C99 code is OOP-ish and why every "class" (structure) is in its own pair of `.c`/`.h` files, it is because
I asked Claude to translate the C# version into C99 using Poor Man's OOP (PMOOP) in C.  I have used PMOOP since 1991, shortly after
I learned to program in C++, and vehemently believe that "(Un)Structured Programming" (used for most C code) is about the worst
form of code that exists.  I spent some four years maintaining a complex, commercial product written as "Structured Code" in C and
I still get angry at the memory even three decades after it happened.

In time, when the dust settles a bit, we will perhaps spend quality time working on the code quality of Blite, but as Claude once
said, more or less, when porting the Go version to C#: "*The tests make it easy to port [and improve] the code.*" Claude is also
very good at writing lots of tests, much more thorough than any I would ever write.  So the task of "improving" the code quality,
for an OOP C99 project with 32 test suites, 172,833 regex tests, sanitizer runs, and GitHub CI on Linux and Windows (x64 and
ARM64), is not a high priority.  I want to see exactly how useful Claude is when Claude is the software developer and I am the
supervisor and the tester (of things that Claude cannot test).  I have never accomplished as much in less than ten days (not even
working every day) as I have with Claude's help.  The current code base works very well and I see no need for a big overhaul.

Vibe coding is, I now believe, much more than just asking AI to make something that can only be used by the vibe coder, or a mockup
that is meant to be thrown away.  Entire tools and libraries can easily be vibe coded if you know what you want and set clear rules
while providing ample friendly guidance to the agent.  Also, ask the agent to work as a senior developer who writes
production-quality code instead of leaving something so important to chance.

## C compared with C#
Blite was first written in Go, then in C# for .NET, then ported to C. The C version behaves the same: the same keys, screens,
colors, syntax files and session format (Blite 1.6's `.blite-session`; 2.0 changed both).

Measured on the same Linux machine (x64), C# as Native AOT:

| | C# 1.5.2 (AOT) | C 1.6.1 |
|:--|:--|:--|
| Linux x64 executable | 3.5 MB | 0.33 MB (static) |
| Windows x64 executable | 12 MB (single file) | 0.33 MB |
| Memory, small file open | 9.3 MB | 1.6 MB |
| Start-up to first screen | 12 ms | 8 ms |
| 18 MB, 200,000-line file: open | 0.23 s | 0.20 s |
| ... jump to the end (Ctrl+PgDn) | 1.70 s | 1.18 s |
| ... regex search to the last line | 0.20 s | 0.07 s |
| ... peak memory | 490 MB | 270 MB |
| Source lines | 13,200 in 124 files | 20,800 in 228 files* |

\* Each "class" is a `.c`/`.h` pair, and the C version includes things .NET provides: its own regular-expression engine (1,800
lines), lists, maps and string builders (1,100), Unicode tables and widths, and the terminal code. Generated files (Unicode tables,
built-in syntaxes, help text) are not counted.
