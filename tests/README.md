# Blite tests
These tests drive the real editor in a pseudo-terminal, send it keys, and read the screen with
[pyte](https://github.com/selectel/pyte), a terminal emulator written in Python. They run on Linux and other Unix systems, not on
Windows (they need `pty`).

## Setup
Python 3 and pyte, in a virtual environment in the repository's `.venv`, made with [uv](https://docs.astral.sh/uv/):

    uv venv
    uv pip install pyte
    source .venv/bin/activate      # then python3 finds pyte

Then, from the top of the repository:

    make test          # build ./blite and run the regression suites
    make style         # check the C source's layout (astyle) and braces

Every test chooses the editor through the `BL_BIN` environment variable (default: `blite` from PATH). Test files are written under
`/tmp`.

## What's here
| File | What it does |
|:--|:--|
| `run_suites.sh [blite]` | Runs the regression suites, all at the same time, and compares their output with `expected/`. Prints `ok`, or where the diff is. With `--record` first, records the output instead (`make expected`), except for a suite that failed to finish. A suite that can't run with some executables prints the text of its `expected/<suite>.skipped.out` then, and is reported as `skipped`. A new suite goes in the list at its top, and needs a folder of its own in `/tmp`; then `make generate` updates the number of suites in README.md |
| `t_edit.py` | Virtual space, line paste, undo, indentation, scrap, kitty keyboard protocol keys; Backspace and Enter in insert and overstrike, against BRIEF |
| `t_saving.py` | Trailing whitespace shown and removed on save, CR line endings, files of a single line ending, empty files; Alt+W writes only a changed buffer ("File has not been modified -- not written.", also after undo; the buffer list's "Buffer not modified."), and writes back a file deleted on disk |
| `t_empty_lines.py` | Empty lines at the end of the file removed on save |
| `t_status.py` | Block size and the other status line fields, the window title |
| `t_buffers.py` | Deleting buffers, read-only buffers, `-r` and `-w` file by file, files in folders that don't exist (an error popup, no buffer), and wildcards (`?`, `[a-c]`, `[!a-c]`, `**`, hidden names) on the command line and at Alt+E; long paths shortened in the buffer list (the typed text marked where shown) and in the messages that show one; a modified buffer's `*` right before its name; the folder alone after the name (`/` for the root), marks split between them |
| `t_borders.py` | Borders on all sides: layouts and junctions, the current window, zoom, Alt+F1, small terminals, text and cursor inside them |
| `t_reload.py` | Files changed by other programs: reloading, the question for a modified buffer, undo, cursors, deleted files, files made read-only or writable, saving, the setting |
| `t_watch.py` | Files changed while Blite waits for input: every way to write a file, chmod, slow and constant writing, links, deleted folders, typing meanwhile |
| `t_more.py` | Joining, repeat, bracketed paste, Ctrl+K, encodings (UTF-8 / Latin-1 / CRLF), file name completion, Alt+Z, F10 `run` (also with bash reading a `.bashrc` of the test's own: its alias and variable; Ctrl+Z and Ctrl+C), exit, Alt+Minus, Alt+V, the commands Blite doesn't have, bookmarks 1 to 10, F10 `exit`, and `--check-syntax` finding an unusable pattern; messages for wrong answers at F10 and Alt+R |
| `t_search.py` | Search, regex, translate with y/n/global, search again, translate again (also backward), case, regular expressions off, `\xHH`, and very long answers |
| `t_blocks.py` | Search and translate in marked blocks: they stay inside the block and lock it |
| `t_marks.py` | Esc removes the mark; undoing a cut or deleted block brings it back; the messages of cutting a line and a block |
| `t_columns.py` | Space in a column block, and the cursor after pasting columns |
| `t_words.py` | Moving and deleting by words: where Ctrl+Left, Ctrl+Right, Ctrl+Backspace and Alt+Backspace stop, also against BRIEF 3.1's own stops on a C file; Alt+Left and Alt+Right to brackets |
| `t_help.py` | The help (Alt+H): the menus, sections and pages, scrolling, links, Backspace and Keypad minus, key-specific help and its Keys box, Alt+H in every popup, tables that widen it on a wide screen, narrow and too small screens, and `--check-manual` |
| `packages/install_test.sh` | Installs, runs and removes the `.deb` and `.rpm` packages in containers (needs Docker; CI runs it) |
| `t_recovery.py` | Recovery files: written on SIGTERM, SIGHUP and a closed terminal, and by autosave; offered (y, n, d) at the next start and on Alt+E, only to their own file (not another of the same name); deleted by saving, deleting the buffer and exiting |
| `t_safe_save.py` | Saving by replacing: permissions, extended attributes, links, hard links, locked folders, a full disk, and the file watcher |
| `t_undo.py` | Undo and redo of moves, marks and text as in BRIEF 3.1, redo after moving, read-only buffers, and many moves |
| `t_cursor.py` | The cursor's shape: insert and overstrike, blinking over the text and steady in virtual space; its color in every theme, and matches in blocks; Ctrl+T, Ctrl+B, Ctrl+D, Ctrl+E, the top, bottom and sides of the window |
| `t_below_end.py` | Lines below the end of the file: moving, typing, pasting, deleting, blocks and search there |
| `t_setting_names.py` | The settings' old names with `-`, and `on`/`off` |
| `t_clipboard.py` | The shared clipboard, with stand-ins for wl-copy, wl-paste and xclip; the real one is never touched |
| `t_complete.py` | Tab at the prompts: completing file names and F10 commands, and the list to choose from; Up and Down through earlier answers; pasting and Alt+Q there; names starting from the buffer's folder |
| `t_line.py` | The highlight of the current line: where it is drawn, and what is drawn over it; the colors after F10 `theme` and `colors` |
| `t_tabs.py` | Visible tabs: how they are drawn, their colors in every theme, and that the text is the same; F10 `tabs` and `tab_width`, uneven stops as in BRIEF (Tab, Shift+Tab, the prompt, the session); Tab and Shift+Tab on a block |
| `t_system_errors.py` | Failed system calls, made to fail by `extra/fail_calls.c` (loaded with `LD_PRELOAD`): the popup after a folder flush or an `fclose` that fails, at most 8 kept and the rest counted, raw mode that can't be set at the start, a terminal that can't be restored at the end, and output to a full disk (`/dev/full`); saves whose `write`, `close`, `rename` or `fchmod` fails (the old file stays whole), a backup that can't be made (an earlier one stays whole), a marked block on a full disk, a recovery file that can't be deleted, and `pipe` and `fork` for F10 `run`. Skipped for a static executable, which ignores `LD_PRELOAD`: `run_suites.sh` then compares with `expected/t_system_errors.skipped.out` |
| `t_keys.py` | Key decoding: what terminals send beyond the other suites' keys (SS3 and keypad application mode, rxvt's `^`, `$` and `@`, its Shift+arrows and Ctrl+arrows, the shifted F keys as each `TERM` counts them, the Linux console's F1-F5, the kitty keypad, xterm's modifyOtherKeys, Ctrl+J, Ctrl+Space and the other control characters, Esc Esc, and urxvt's Alt with a function key or an arrow as Esc before the key's sequence), sequences cut short or whose tail comes late, 4-byte UTF-8, bytes that aren't UTF-8, bracketed paste with CR and Latin-1; checked by what each key does, or by the name key-specific help gives it; Alt+Q with each control key and a paste |
| `t_reform.py` | F10 `reform`: margins, lists, comments, Markdown, every kind of block, the cursor, undo, random text; F10 `wrap` while typing; `md` and `text` fences reformed as Markdown and plain text, other fences kept |
| `t_sort.py` | F10 `sort`: the buffer and every kind of block, `nocase`, `reverse`, undo, bookmarks |
| `t_win.py` | Splitting, resizing, deleting and moving between windows, Shift+Left and Shift+Right too; the current window's yellow title in every theme |
| `t_session.py` | The session in the project file `.blite.cfg`: what it records, what is restored (buffers, windows, zoom, bookmarks), files named on the command line added to it, deleted buffers forgotten, read-only buffers, F10 `wrap`, odd file names, old, damaged and hand-edited files, a folder it cannot write to, finding the file in a folder above, keeping other sections, `--new-session` and `--no-restore`, and writing nothing without the file or when it cannot be read |
| `t_settings.py` | Settings: the global `blite.cfg`, `BLITE_FLAGS` (the old `BFLAGS` ignored), a project's `[settings]` found from a subfolder, the command line winning over both, several `[settings]` sections, backups, bad settings reported in one message, `[settings]` edited while Blite runs kept by the session save, `--syntax-folder` and its setting, and the global `[startup]` files (with `~`, wildcards, missing files, and never recorded in a project's session) |
| `t_compare.py` | Runs 10 scenarios in two builds and compares every screen cell, characters **and colors** |
| `windows/save_test.c` | Not a suite: a Windows program (`make windows-tests`) that CI runs on Windows. It checks saving there: attributes, hard links, read-only, new and empty files, no files left; the reasons given for errors, the same as on Linux (`error_reason.h`); and a file over 300 characters deep saved, listed and deleted without a long-path manifest (`windows_path.h`) |
| `windows/paste_test.c` | Not a suite: a program (`make windows-tests`) that CI runs on Windows, and that runs anywhere. It checks `paste_batch_text`, which tells pasted text from typed keys in the Windows console: pastes that start with Enter or Tab, and keys held down. |
| `windows/console_dump.c` | Not a test but a tool for testing in the Windows VM (`make windows-tests`; CONTRIBUTING.md, "Testing on Windows in a virtual machine"): writes what Blite's console window shows, its text and colors, to a UTF-8 file. |
| `windows/key_sender.c` | Not a test but a tool for testing in the Windows VM (`make windows-tests`; CONTRIBUTING.md, "Testing on Windows in a virtual machine"): presses keys in Blite's console window with `SendInput`, by their scan codes, so that Windows' layout makes characters of them, as of a keyboard's, from inside the VM |
| `windows/vm_console.py` | Not a test: the Python module that drives Blite in a console window in the Windows VM from the Linux side (copies files in, starts and stops Blite, presses keys with key-sender, reads the screen with console-dump, all inside the VM) |
| `windows/vm_recovery.py` | Not a suite: run by hand against the Windows VM, in its console window (CONTRIBUTING.md). Ctrl+Break ignored, Ctrl+C and Ctrl+Break during F10 `run` and in the Alt+Z shell stopping only the command, and closing the window writing a recovery file that the next Blite offers back (y restores, d deletes) |
| `windows/vm_clipboard.py` | Not a suite: run by hand against the Windows VM, in its console window (CONTRIBUTING.md). The scrap and the Windows clipboard are one: Ins pastes what PowerShell's Set-Clipboard put there (æøå, €, an emoji), a line copied or cut is what Get-Clipboard reads, and `--no-clipboard` leaves the clipboard alone both ways; the console's own Paste types the text whole, an emoji too |
| `windows/vm_share.py` | Not a suite: run by hand against the Windows VM, in its console window, with its share (CONTRIBUTING.md). A file opened and saved through `\\win11\BliteShare`, Alt+E's list in the share and at its top, F10 `cd` there and `run` refused, and a share that doesn't exist |
| `windows/vm_terminal.py` | Not a test: the Python module that runs Blite in the Windows VM over SSH (Windows' pseudo-console) and gives `harness.py`'s `Ed` for it |
| `windows/vm_paths.py` | Not a suite: run by hand against the Windows VM, over SSH. Windows' paths: `\` and `/`, names in any case naming one buffer, completion and `..`, wildcards, drives, a folder named with æøå, and the read-only attribute; short names (`LONG_F~1`): the long ones in the title, one buffer by either name |
| `windows/vm_reload.py` | Not a suite: run by hand against the Windows VM, over SSH. Files changed by another program while Blite has them open, as Windows' change notifications report them: an unmodified buffer reloaded (undo, redo), a modified one only told, and asked before saving (n saves it, y reloads it), the read-only attribute set and cleared, a file deleted |
| `windows/vm_settings.py` | Not a suite: run by hand against the Windows VM, over SSH. The configuration files on Windows: the global `blite.cfg` under `%USERPROFILE%\.config\blite` (a setting, a `[startup]` file with `~` and `/`), the project file found from a subfolder, its session written with `/`, relative to the project and with LF, and restored; CRLF for a new file |
| `windows/vm_long_paths.py` | Not a suite: run by hand against the Windows VM, over SSH. A file 314 characters deep (longer than MAX_PATH) opened, saved, reloaded, given as `\\?\C:\...`, and Tab in its folder; the Alt+Z shell and F10 `run` refusing its folder, F10 `cd` into it. Twice: with blite.exe and with a build without its long-path manifest (`dist/tests/blite-short-paths-win-x64.exe`), as on a Windows without LongPathsEnabled |
| `windows/vm_unicode.py` | Not a suite: run by hand against the Windows VM, over SSH. Characters beyond U+FFFF typed (ConPTY delivers each as two Alt+keypad entries of a surrogate half) arrive whole and are saved in UTF-8; file names in Japanese, Greek and with an emoji, typed at Alt+E, in the title and on disk |
| `windows/vm_devices.py` | Not a suite: run by hand against the Windows VM, over SSH. Windows' device names (`con`, `nul`, `aux.txt`, `Com1`, `lpt9.log`, `prn .c`, `conin$`, `\\.\nul`) refused on the command line and at Alt+E (the error popup), Alt+O, Write as, writing a block and Alt+R, the message naming the device in capitals (`AUX`); names that only look like them (`console.txt`, `com10.txt`) are files |
| `windows/vm_run.py` | Not a suite: run by hand against the Windows VM, over SSH. F10 `run` and `cd` with cmd.exe: the output buffer, exit statuses, æøå in the output, the folder commands run in, and files a command changes read again |
| `windows/vm_saving.py` | Not a suite: run by hand against the Windows VM, over SSH. Saving from Blite: a hidden file stays hidden, a hard link stays a link, and a file another program holds open gives the error popup with the reason, "File in use by another program", then saves on Enter once free |
| `windows/vm_code_page.py` | Not a suite: run by hand against the Windows VM, over SSH. Blite leaves the console's code page as it found it (437, 65001, 850), after `--version` and after editing |
| `windows/vm_tests.py` | Not a test: runs every `windows/vm_*.py` test against the Windows VM, one after another, after checking that the VM answers, each with Windows' code page and with UTF-8, `chcp 65001` (`make vm-tests`, which builds what they need first) |
| `windows/vm_keypad.py` | Not a suite: run by hand against the Windows VM. Keypad +, − and \* in a real console window (copy, cut and undo, with and without a block, and the file saved), which the pseudo-console can't pass on |
| `windows/vm_altgr.py` | Not a suite: run by hand against the Windows VM, with its Danish layout. AltGr characters, the layout's letters, dead keys and the main keyboard's + − \* in a real console window, and the file saved |
| `windows/vm_alt_keys.py` | Not a suite: run by hand against the Windows VM, in its console window, with the Danish layout (CONTRIBUTING.md). Alt+Minus on the key that types `-`, Alt+digits and Alt+J, Alt+Shift+letter, and Alt with æ, ø and å typing nothing |
| `windows/vm_console_input.py` | Not a suite: run by hand against the Windows VM. Windows' console input in a real console window: a paste through the window's menu, which must not be auto-indented again, and the window maximized and restored |
| `manual/check_test.c` | Not a suite: a program that `make test` builds and runs. It gives the checks of `--check-manual` a manual of its own with one of each problem, and checks that each is found, so that a check that stopped working can't go on saying "0 problems" |
| `themes/contrast_test.c` | Not a suite: a program that `make test` builds and runs. Every theme's colors readable: the contrast of each screen part and syntax color with its background at least 3.0 (1.5 for window borders and tab marks), in 256 colors, and in 16 colors under the palettes of the Linux console, xterm, GNOME and Windows, with bold shown bright and not. `--all` lists every pair |
| `harness.py` | The `Ed` class (start, send keys, read screen, resize) and helpers `ctrl()`, `alt()`, `screenshot()`. Blite runs without the user's own configuration (`XDG_CONFIG_HOME` points to an empty folder, `BLITE_FLAGS` is cleared) unless a test sets them, and with recovery files in a folder of the suite's own (`XDG_STATE_HOME`, in the run's folder), emptied when the suite starts. `close()` ends Blite with SIGUSR1, on which a build with AddressSanitizer reports its memory leaks first (`platform/leak_check.h`), and with SIGKILL after 3 seconds |
| `fixtures/` | Files used by `t_compare.py` |
| `regex/run.sh <repo>` | Builds a small driver and checks the regex engine: 1,016 patterns (the syntax files of nano 7.2, 9.2 and 9.4, the built-in ones, and some for backreferences, `\x` and `\u`) on 3,251 sample lines, compared with the results of .NET's regex engine in `expected.out` |
| `regex/extract.py` | Collects the patterns of syntax files into `patterns.txt` |
| `regex/cs/` | The .NET program that produced `expected.out`, with the two files it needs of Blite's last C# version, 1.5.2: `PosixRegex.cs`, which converts nano's patterns for .NET's engine, and `CodePoints.cs` (`dotnet run -- ../patterns.txt ../samples.txt out.txt`) |
| `extra/cellcmp.py` | One screen with a theme and color depth, dumped cell by cell |
| `extra/sesscmp.py` | Wildcard opening, a session save, and restoring it |
| `extra/bench.py` | Start-up time, memory, and an 18 MB / 200,000-line file |
| `extra/cstyle.py [src]` | Checks the braces: none around a single statement on one line, on every other body, and on every branch of an `if`/`else` chain where one branch needs them; and that no line of the C source or the Markdown files (apart from tables and code blocks) is wider than 131 characters, and that no empty line follows a Markdown heading (`make style`, after astyle has checked the layout) |
| `extra/fail_calls.c` | A library for `LD_PRELOAD` that makes one system call fail, chosen by `BLITE_FAIL` (`fsync-folder`, `fclose=TEXT`, `tcsetattr=N`); built by `t_system_errors.py` |

## Examples
    tests/run_suites.sh /usr/local/bin/blite

    # the installed blite against a new build, before installing it
    OLD_BIN=/usr/local/bin/blite NEW_BIN=$PWD/blite python3 tests/t_compare.py

    tests/regex/run.sh .
    python3 tests/extra/bench.py ./blite

## When a change is intended
If you change what Blite shows (a message, the status line), the suites report the difference. Check that the diff in
`<suite>.diff`, in the folder that `run_suites.sh` names when a suite fails, is what you meant, then record the new output with
`make expected`.

## Notes
After each key, and after starting Blite, the harness waits until Blite's output has been quiet for 30 ms (`BL_QUIET`, in seconds),
at most 0.12 s for a key (`BL_WAIT`); a fixed wait (`pump`) is only for what takes time on purpose, such as autosave. On a slow or
busy machine a rare spurious difference can come from reading the screen before Blite finished drawing; run it again before
suspecting a bug, and on a very slow one use `BL_QUIET=0.1 BL_WAIT=0.6`, as CI does. The expected outputs come from a 100×30
terminal with `TERM=xterm-256color`, which the harness sets itself.
