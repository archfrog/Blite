# TODO
The tasks for Blite 2.3.0, aimed at a few weeks from now.

## 2.3.0
### WINDOWS-VM: Make the Windows 11 VM test more without Mikael
The VM is there since 2026-12-27 (CONTRIBUTING.md, "Testing on Windows in a virtual machine"; libvirt domain `win11`, Windows 11
26H2, a Danish keyboard layout), and Claude reaches it as `tester`, a standard user, with `ssh win11-vm`. What works: copying
builds and running the programs of `tests/windows/` (both pass); `tests/harness.py` driving Blite over `ssh -tt` in the
pseudo-console (ConPTY), where ordinary keys arrive but the keypad's + - * and xterm's Ctrl+Enter don't; and, in a console window
on the desktop (`conhost.exe C:\BliteTest\...`), keys pressed from inside it (key-sender, since 2027-01-01; `virsh send-key`
before), where the keypad, AltGr and æøå work (checked on the screen and byte by byte in the saved file). Since Autologon logs
`tester` in to the desktop, Claude starts Blite there alone, with a scheduled task of tester's own. Left:
- Tests in the VM (2026-12-27): `tests/windows/vm_console.py` drives Blite in a console window (`vm_keypad.py`, `vm_altgr.py`,
  `vm_alt_keys.py`, `vm_console_input.py`, `vm_share.py`, `vm_recovery.py`, `vm_clipboard.py`), the three keyboard tests also in
  Windows Terminal (`VM_TERMINAL=wt`), `vm_terminal.py` over SSH with the harness's `Ed` (`vm_paths.py`, `vm_run.py`,
  `vm_saving.py`, `vm_code_page.py`, `vm_reload.py`, `vm_settings.py`, `vm_long_paths.py`, `vm_unicode.py`, `vm_devices.py`), and
  `make vm-tests` runs them all, each with Windows' code page and with UTF-8 (`chcp 65001`, which Blite must work with, Mikael).
  The look in the console window's 16 colors was surveyed: several pairs were hard to read, on Linux too;
  tests/themes/contrast_test.c now checks every theme, and the themes were changed.
- Later, perhaps: Blite in Git Bash's terminal (mintty), which many Windows developers use, different from both conhost and Windows
  Terminal. Mikael offered to install Git for Windows in the VM (2026-12-27); not yet, as its Unix tools on the PATH would change
  what F10 `run` and Alt+Z find, and the VM is meant to be as plain as a fresh Windows.
- Later: a faster `make vm-tests`. Timed 2026-12-27: 1106 s for 38 runs, half of it `vm_clipboard.py` (204 s per code page) and
  `vm_recovery.py` (65 s); the SSH tests take 3 to 16 s each, a keyboard test 22 to 32 s. One SSH connection for all calls
  (`ssh_options()` in vm_console.py, `ControlMaster`) is done: a call takes 0.03 s, not 0.2, but the run is hardly faster, as the
  time goes to PowerShell and fixed waits. Left, the first two likely the best value:
  1. Faster screen reads in the console window: a console-dump that stays running and answers requests, instead of ssh,
     PowerShell, `schtasks` and a new console-dump for every read (and `screen()` reads at least twice).
  2. Fewer fixed sleeps (such as 4 seconds before interrupting a command), above all in `vm_clipboard.py`: wait for what the
     screen shows instead.
  3. The SSH tests run alongside the console-window tests, which alone need the desktop; they would need folders of their own
     (now all share `C:\BliteTest` and its `state`, and `stop()` stops every Blite).
  4. The two code pages of an SSH test run at the same time, with the same change of folders.
  5. Blite, console-dump and key-sender copied into the VM once a run, not once a test.
- The t_* suites don't run on Windows as they are: they read and write the files they give Blite on the Linux side (t_saving 43
  times, t_session 48), so they would have to be rewritten. Windows-specific tests over SSH, as `vm_paths.py`, cover what differs
  instead.

Mikael set LongPathsEnabled in the VM (2026-12-27), as he does on his own Windows, so that `vm_long_paths.py` runs.

Rules for Claude in the VM (Claude's suggestion, confirmed by Mikael 2026-12-27): a standard user, no administrator; the SPICE
guest agent is not installed, as it would share the VM's clipboard with Mikael's; keys are only sent while Blite's window is the
only one open on the desktop, never near an administrator's shell. The laptop stays the last check before a release; ARM64 stays
with CI's runners.

### WINDOWS-ERROR-TEXT: Windows errors shown as a number only
Found by the VM's saving test (2026-12-27): saving a file that another program holds open shows "Write failed: cannot write
C:\BliteTest\save\locked.txt (error 32)." instead of the reason, "The process cannot access the file because it is being used by
another process" (on Linux the same kind of message says "Permission denied"). `system_errors_add_windows` (`system_errors.c`)
already asks `FormatMessageA` for the US English text and falls back to the number, but `remember_windows_error` and the other
`(error %lu)` messages in `file_system.c`, `command_output.c` and `process.c` give the number alone. Share one function that
gives a Windows error's reason (text and number, or the number when no US English text is installed), use it everywhere, and
let `tests/windows/vm_saving.py` check the text.

### WINDOWS-LONG-PATHS: Long paths on Windows without the registry setting
Found in the Windows VM (2026-12-27): a file 314 characters deep can't be opened, and the error popup says that its folder "doesn't
exist", though it does. Windows refuses paths of MAX_PATH (260) or more unless the registry's LongPathsEnabled is set and the
program's manifest says it is long-path aware; since 2026-12-27 Blite's does (`src/resources/blite.manifest`), and the manual
recommends the registry setting ("Long paths on Windows" in files.md). Left for those who can't set it (no administrator): one
function that gives the `\\?\` form of a long absolute path (`\\?\UNC\server\share\...` for a share), used wherever `platform/`
hands a path to Windows (about 15 places, most in `file_system.c`; also the file watcher and wildcards). And the error popup should
not say that an existing folder doesn't exist. F10 `run` and the Alt+Z shell can't start in such a folder, as `cmd.exe` can't; they
should say so.

Mikael (2026-12-27, Windows 11 Pro 26H2 laptop, LongPathsEnabled set): PowerShell and cmd.exe say that the current directory is
invalid in a folder of ten long names, their own limit (neither is long-path aware, and Windows allows no current folder of 260
characters or more). Blite with the manifest opens a file there, as Notepad does (Explorer's Open with), as in the VM; the manual
says that the shells can't go into such folders. Tab at Alt+E said "No matches." there: File Explorer hands the file over as
`\\?\C:\...`, in which Windows doesn't resolve `.`; since 2026-12-27 `fs_full_path` drops the prefix (vm_long_paths.py tests it).
Without LongPathsEnabled such a file can then no longer be opened from Explorer, until the `\\?\` form above is done.

### LONG-PATHS-SHOWN: The buffer list and the status line don't shorten long paths
Mikael (2026-12-27, a file in a folder of ten long names on Windows): the window title shortens a path that is too wide
(`file_names_shorten`: `C:\…\folder8\folder9\deep.txt`), but the buffer list (Alt+B) shows only the start of the folder, cut at its
column's 40 characters, and the status line's messages show the whole path. They should use the same shortening, so that the end of
the path, the part that tells files apart, stays in sight.

### MARKDOWN-FENCE-REFORM: Markdown fences can't be reformed
Mikael (2026-12-27): F10 `reform` to 80 or 100 columns leaves the lines between fences alone, so a document with wide lines there
(EXPERIENCE.md has 24 lines over 100 columns, all in ```` ```md ```` fences) still gets a horizontal scroll bar on GitHub. Reform
keeps code between fences as it is on purpose (manual/editing.md), as rewrapping code changes it. Mikael's choice: fences whose
language is `md` or `markdown` are reformed as Markdown, keeping their headings, lists, tables and nested fences; `text` and `txt`
as plain paragraphs. Every other fence, one without a language too (often a shell transcript), stays as it is. The manual's Reform
section must say so.

### BUFFER-LIST-SPACES: Too many spaces between the buffer's number and its name
Mikael (2026-12-27): the buffer list (Alt+B) has three spaces between a buffer's number and its file name (`1)   apple.c`). They
come from `buffer_list_items` in `file_commands.c`, which writes `"%*d) %s %s"`: the middle is the mark of a modified buffer,
`*` or a space, so an unchanged buffer gets three spaces and a changed one `1) * apple.c`. Decide how a modified buffer is shown
with fewer spaces (the window's title marks it with a `*` after the name), and keep the names lined up; the routine list has two
spaces after its line numbers.

### BLITE-CUT-MESSAGE: Cutting says "cut to scrap", not "deleted to scrap"
Mikael (2026-12-27): cutting (Keypad −, Shift+Del) says "Line deleted to scrap." or "Block deleted to scrap."
(`block_commands.c`), and "deleted" rings an alarm bell: it sounds as if the text were gone. Make them "Line cut to scrap." and
"Block cut to scrap.", like "Block copied to scrap.". Check what BRIEF 3.1 said (dosemu) for the record, and update the tests that
read the messages (`tests/windows/vm_keypad.py` too).

### YELLOW-TITLE: Yellow title on the active buffer only.
We just had the issue today that it was next to impossible to see which buffer is the active buffer in `urxvt`.  So, the abandoned
old approach of coloring the window title of the *active* buffer yellow should come back.  I event think Claude implemented it once
original.  This task overrides the "Left out of on purpose" decision on the same topic.

### REFORM-BUG-1: Reform fails to format `TODO.md`.
Several lines in the `TODO.md` are not reformatted at all for reasons unknown to me when doing `F10`, "ruler 80", `F10`, "reform".

Also, when reversing the reformat using `F10`, "ruler 132", `F10`, "reform", the line below is not reformatted properly:

```
what Blite shows (the window title, the buffer list, Alt+F) keeps the system's own separator, `\` on Windows; what is typed may use `/`
```

It should break right after "use" and before "`/`", but it doesn't.

### UNINSTALL-SECTION: A section on uninstalling Blite in README.md
SignPath mandates it (see SIGNING). It must cover all documented host platforms.

### MANUAL-GOTO-WRAPS: The manuals wraps a lot in `Goto a line or a routine`.  This should be made more readable by tolerating a
max. popup width of the maximum width of the terminal minus two minus the width of the horizontal borders (none = 0).

### MANUAL-NEWLINES: The manual should split separate items up in separate blocks.
The help entry for `Ctrl+X` is written in the same passage as the help entry for `Alt+X`.  There should be a blank line in between
so that the human reader intuitively gets that we're talking about two different things.  This probably goes for several help
items.  Mikael can review the source files, if only Claude tells where they are and if Claude accepts that Mikael edits them.

### GCOV-PERCENTAGE: Include the `gcov` coverage percentage high up in the README.md file.
We should report the current `gcov` coverage percentage to our potential users so that most see it :-)

### ALT-F4-CLOSE: Alt+F4 closes the current terminal instead of BRIEF.
I know that Alt+F4 is not a standard BRIEF key but many users (including myself) use it a lot because it works in most programs.
I'd like Alt+F4 to be an alias of Alt+X, if possible.  If there are terminal issues (terminals eating the key and so on), we'll
have to drop this idea.  It is not a must-have, only a please-can-we-have :-)

### VISIBLE-CONTROL-CHARACTERS: Add feature to show all non-printable characters.
Currently, we have a cludge that Mikael requested: `show_tabs [on|off]`.  This should really be `show_all [on|off]`.  It is
very useful to be able to see embedded control characters and most importantly tabs, trailing spaces, and line endings.  Blite
already supports enabling the display of tabs, but this should be generalized to all non-printable characters (ASCII? UTF-32?).

### MULTIPLE-ERRORS: Several errors need one Enter each
Mikael (2026-12-25): each error at the start gets a popup of its own, one after the other (`show_open_errors` in `editor.c`). That
works, but it is annoying when many names point at the same missing share or drive: one Enter per file. Blite should probably show
one popup with a list of the problems, one per line (a popup that fits its contents, scrolled when the list is longer than the
screen), closed with one Enter or Esc. Look also at the other places that can give several errors at once: the start's messages on
the status line (several notes and errors, where only one may fit or be kept), wildcard patterns at Alt+E, and the failed system
calls (`show_system_errors`, also a popup each).

### HELP-HINT: `Alt+H=Help` always on the status line
Mikael (2026-12-27): the status line should always show `Alt+H=Help`, just before the encoding field (`UTF-8`), so that a new
user sees where the help is. It changes a decision in CLAUDE.md (the status line's fields and their order), which must be
updated with it, and the manual's description of the status line. Decide where it goes first when the screen is too narrow
(probably before the syntax name), and whether it is shown while a popup or a prompt has its own hint on the status line.

### OPEN-FILE-WILDCARDS: Tab after a wildcard says "No matches."
Mikael (2026-12-27): at Alt+E, Tab after a wildcard pattern (`*`, `*.c`, `a*`) says "No matches." although Enter opens the files
it matches. Tab should expand the pattern first, for example by listing the files it matches to choose from, before saying
there are none. Also look at Tab when it has nothing more to add: in a folder with only one file, the first Tab completes it
and a second does nothing, so the navigator (and its `..`) can't be reached there; `..` and Tab doesn't add the separator
either. Claude suggested that a Tab with nothing more to add opens the list anyway; to be decided with this task.

### LIST-INCONSISTENCIES: The lists look and work differently
Mikael (2026-12-27): there are quite a few differences between the buffer list (Alt+B) and the routine list (Ctrl+G), and all
lists should steer towards the routine list's look: its colored parts and its title (`Routines — f.c`), not the other way
around. But the background should be the popups' light gray, for the routine list too (Mikael's choice): gray makes a popup
list easier to see and to read, so the routine list's colored parts (line number, name, parameters, type, modifiers) need
colors that read well on gray. The lists are the buffer list, the routine list, Tab's file navigator and completion lists, the
help's menus and the Keys popup; the help's pages and the error popups may differ. Found so far:

- The routine list draws on the text's background with the syntax colors, the others black on the popups' light gray.
- Its selected row is hard to see: with 256 colors and the `brief` theme, `005faf` on the text's `0000af`, blue on blue. The
  buffer list's (white on `005faf` on light gray) stands out. Whatever the lists end up with must stand out like that, in every
  theme and in 16 colors.
- The filter's match is not marked on the selected row, in the routine list and in the buffer list alike, so the marks jump
  around while Down moves through the list. The selected row should mark it too, in a color that shows on the selection.
- The titles differ: the routine list names the file (`Routines — f.c`), its frame is in the current window's title color, and
  the others are in the popup's color.

Compare all of them side by side (each theme, 16 and 256 colors) before choosing, and update CLAUDE.md's decisions on the
routine list's colors and on popups with it.

### ROUTINES-LIST-TOO-HIGH: The routines list window is one line too high when using maximum size.
Seen by Mikael (2026-12-27) with Ctrl+G in `src/documents/document.c`, whose routines don't fit on the screen: the list is as
large as it can be, and leaves one empty, see-through line or column on every side of the screen except the bottom, where it
reaches the status line. It should be one line lower, so that the gap is the same all the way round.

### NO-FILE-BUFFER: The [No file] buffer stays when another file is opened
Mikael (2026-12-27): Blite started without file names shows an empty buffer, `[No file]`, and it stays in the buffer list after
Alt+E opens a file (or a new one is created). Not serious, but surprising. It should go away by itself when another buffer
replaces it, if and only if it was never changed (nothing typed or read into it, so nothing can be lost). Check what BRIEF did.

### DOCUMENT-BUILD-DEPENDENCIES: We need to document ALL dependencies that must be installed on the development box.
Mikael (2026-12-25): list every tool a development machine needs, with the package names per distribution, in CONTRIBUTING.md.
Today it names some of them in passing (gcc or clang, Python 3 + pyte, astyle, zig through `pip install ziglang`), but not all, and
not how to install them. What the Makefile, the tests and CI use: make and a C compiler (CachyOS has them with base-devel, Ubuntu
with build-essential), Python 3 and uv (the `.venv` with pyte and ziglang), astyle, Wine (`tests/windows/` under Wine), git, gh (CI
runs), zip (packages), dosemu2 only for checking BRIEF (not a dependency of Blite); and, apart from the build, what Blite uses at
run time if it is there: wl-clipboard or xclip for the clipboard (the tests never reach them). Mikael will build on a fresh Ubuntu
Server x64 to find what is missing there; Fedora too when he has such a machine. Check `.github/workflows/ci.yml`, which installs
what the runners lack, against the list.

### FORMAT-MARKDOWN-CODE-BLOCKS: It would be so sexy if Markdown fenced code blocks where formatted also
Basically, Blite should attempt to color code fenced Markdown clode block (only in Markdown files).

### TABBED-INDENTATION: Use tabs of width 4 for indentation in source code.
This project currently uses spaces as indentation.  I strongly prefer tabs because they are flexible and can be modified by humans
with a simple `-t 4` option in programs such as `blite`, `most`, `nano`, etc.  Tabs gives the newcomer a choice of indentation size
that spaces don't give.

### SOURCE-STYLE: The source code sometimes deviates from Mikael's preferences, which aren't written down yet.
Suggestion for new `.astylerc` file.  THIS IS FAR FROM COMPLETE, WE NEED TO WORK THE DETAILS OUT!

```ini
# Blite's C layout, checked by "make style" (astyle --dry-run). Braces are checked by tests/extra/cstyle.py, as astyle can't
# say "braces on every branch of an if/else chain where one branch needs them".
indent=tab=4
indent-switches
indent-continuation=1
min-conditional-indent=0
max-continuation-indent=120
lineend=linux
suffix=none
--max-code-length=132
--max-code-length-mode=total
...
```

### DIFF-CONFLICTS: Make Blite automatically diff conflicts when an edited file is changed elsewhere.
**Read first:** "Left out on purpose" at the end of this file said: "Compare two files (others' Ctrl+F10) and several cursors at
once (others' Ctrl+|, Ctrl+Shift+Alt+Down): not BRIEF's way; column blocks and remembered keystrokes do much of it." Decide whether
DIFF-CONFLICTS changes that for comparing files (moved here from there on 2026-12-26, so that Mikael sees it in time).

Mikael (2026-12-26). Today (`file_reloader.c`) a modified buffer whose file another program changes only gets a message when the
watcher sees it; at the focus, after Alt+Z and before saving the user is asked whether to reload, which loses the buffer's changes,
or to keep the buffer, which overwrites the other program's changes when saving. Neither shows what differs. Blite should show the
differences between the buffer and the file on disk (a diff, in a buffer or a popup, read-only), so that the user can see what each
side changed and decide, perhaps also take the other side's changes line by line. To decide with Mikael: where the diff is shown (a
buffer of its own with the diff syntax, side by side windows, a popup), whether Blite diffs by itself (its own diff, no outside
program, as on Windows there is none) or uses `diff` when there is one, and what the user can do from it. Related: the recovery
files (`recovery_store.h`), which could use the same view.

### SMALLER-THINGS: Three smaller test gaps
From the same measurement as TEST-GAPS, none of them urgent:
1. `\x` escapes in strings in configuration files (`key_value_file.c`, `hex_digit_value`): a setting written with them in
   `t_settings`.
2. `file_names_to_portable`: a project in the home folder in `t_session`, so that the session writes `~` and `/`.
3. HTML entities in the help's Markdown (`markdown_inline.c`, `read_entity`): a test in `t_help` if the manual uses them; if it
   doesn't, ask Mikael whether the code should stay.

### CONSOLE-SHIFT-F: Try the shifted F keys on a real Linux console
RXVT-ARROWS (2026-12-26) reads ESC [ 25 ~ to 34 ~ as Shift+F1 to Shift+F8 when TERM is `linux`, from the default keymap
(`linux-keys-bare.inc`: Shift+F1 is F13, which the kernel sends as ESC [ 25 ~), but nobody has tried a real console. By hand:
switch to a text console (Ctrl+Alt+F3 on most distributions), log in, run `blite -r -n README.md` in the repository, F5 `Blite`
Enter, then Shift+F5 several times (search again); also Shift+F6 in a buffer that can be changed. Ctrl+Alt+F1 or F2 goes back to
the desktop.

### COVERAGE: A script that measures the tests' coverage
TEST-GAPS (2026-12-26) measured it by hand: a copy of the repository in the scratchpad, built with `CC="gcc --coverage -O0"`, in
which `input_queue_next` calls `__gcov_dump()` and `__gcov_reset()` first (the harness ends Blite with SIGKILL, which loses the
counts otherwise), then all suites, `--check-syntax` and `--check-manual`, and `gcov` per file; the regex test and the Windows test
programs measured on their own (`tests/regex/rxtest.c`, `tests/windows/paste_test.c`). The slower Blite made two suites time out.
Make it `tools/coverage.sh`: a summary per file and the functions no test calls, without touching the repository's own build.

The review (below) asks for the same as `make coverage`, to keep its gaps from coming back. It can use LEAK-CHECK's signal (done on
2026-12-26: the harness sends SIGUSR1, and `platform/leak_check.c` acts on it in sanitizer builds), so that a Blite ended by the
harness writes its counters (`__gcov_dump()`) instead of the patch in the copy: else 66% instead of 92%.

### WINDOWS-SLASHES: Forward slashes everywhere on Windows
Mikael (2026-12-26): it must be possible to use Blite on Windows with `/` alone, at Alt+E, Alt+R, Alt+O, Alt+W, on the command line
and in the configuration files, never needing `\`. What the code does: `fs_is_separator` takes both, buffers are kept by
`GetFullPathNameW`'s path (so `a/b.txt` and `a\b.txt` are one buffer), and wildcards split on both. But Tab completion adds
`fs_separator()`, Windows' `\`, after a completed folder (`file_name_completer.c`, `completion_popup.c`: `src/di` Tab gives
`src/dialogs\`, and `~` becomes `~\`): make it add the separator the user typed last (`\` if none was typed). Mikael's choices:
what Blite shows (the window title, the buffer list, Alt+F) keeps the system's own separator, `\` on Windows; what is typed may use
`/` on Windows, and completion keeps it. On Linux and macOS `\` stays an ordinary character in a name. Try everything on
Windows (or with WINDOWS-VM), also `C:/Users/...`, `//server/share/...`, and names differing only in case (one buffer or two?).

### AUR-BLITE-PORTABLE: The blite-bin AUR package needs a new description.
The description is currently:

	A BRIEF-style portable console editor, with the keys and behavior of BRIEF 3.1, the DOS programmer's editor

I'd like the official description of Blite to read:

	An intuitive BRIEF-style superpowered portable console editor.

We're only two weeks into the project.  In half a year, Blite will have spell checking and tons of other features we don't know
yet.  We might as well prepare for that.  Also, I think it is important to emphasize that Blite is intuitive and superpowered.
Most people today don't even know what "BRIEF" is or means, so to attract new users, we must sell the product for what it is.

### WEBSITE-PORTABLE: The website still reads "for Linux and Windows"
Mikael (2026-12-26): Blite is now "a BRIEF-style portable console editor" everywhere (0e82d2b, 6d0c307), and the website
(the website's own repository, Hugo) must say so too, as that is how Blite is presented now. Found on 2026-12-26:
`layouts/home.html` line 8, "Linux and Windows, x64 and ARM64. One program of about 700 KB." (a list of facts, like README's table
of downloads: maybe keep the systems there, but not as what Blite is), and the built pages in `public/` still have "for Linux and
Windows" in the title and the description (`index.html`, `404.html`), as `public/` was not built again after 4d59436 changed the
title. Search the sources again, rebuild, check the pages, and ask Mikael before publishing.

### WEBSITE-PICTURES: The website's pictures show `/home/me/...` where Blite now shows `~/...`
Mikael (2026-12-26): the pictures in the website's `assets/img/` (hero, navigator, columns, routines, help, the four
themes) were taken before d8abf65, so the window titles of all but one read `/home/me/blite/src/...`. They come from the website's
own `tools/screenshots.py`, which runs Blite in a sandbox whose home folder is `/home/me` (so nothing private shows): run it again
with the 2.3.0 Blite and the titles show `~/...` by themselves. Other changes since will show up too, so look at every picture: the
routine list (line numbers first, `→`, modifiers) and the popups' hints (`Enter open` is now `Enter=open`). Best done at the 2.3.0
release, together with WEBSITE-PORTABLE; ask Mikael before publishing.

### ARGUMENT-CHECKING: Use `assert()` to check **all** arguments thoroughly in every single function.
Every single argument should be checked with the `assert()` macro.  If impossible to check, it should use a custom `accept()` macro
that tells the reader that no checks can be made.  There is not a single use of `assert()` in the code!

`assert()` is a free goodie because it does not make its way to the release build so use it liberally everywhere it improves the
quality of either the code, in terms of readability, or the quality of the product (in terms of stability).

### PROTOTYPE-CONSISTENCY: All functions should return an error code
All functions should return an `unsigned int` value, where zero (0) means "no error" (usually named `ERROR_NONE`).  All other
values indicate an error condition as if an exception had been thrown.  This simplifies the task of checking return values so much
that the "few stratetic macros" mentioned above can handle everything.

Please ask Mikael to explain the above and let him document his method.  He has a huge PDF on it, that he once wrote, somewhere.

### BUFFERS-FOR-POPUPS: I think BRIEF used temporary buffers for popups.
I think BRIEF used temporary, read-only buffers for popups as this allows the user to search and navigate just like he or she is
used to.  This is not important now but we should probably fix it in v2.5.0.

### MAC-PORT: Characters and keys to plan for (postponed until somebody asks for macOS)
- `å` can be one character or `a` plus a combining ring (U+030A), notably in file names. Test both.
- Option often types special characters in Mac terminals, which conflicts with BRIEF's Alt keys. Find a solution and document it.
- Watching files (inotify) and the extended attributes when saving are Linux-only now: see BSD-PORT, which macOS shares.

### BSD-PORT: Blite on FreeBSD, OpenBSD and NetBSD (after MAC-PORT)
Mikael hopes that Blite will run on the BSDs someday, which should be easier once the Mac port is done, as macOS is a BSD in many
of the places that matter. What is Linux-only now, behind `#ifdef __linux__`:
- **Watching files** (`platform/file_watcher.c`) uses inotify; the BSDs and macOS have kqueue (`EVFILT_VNODE`), which watches open
  files and folders rather than names. Elsewhere Blite still finds changes at the focus, after Alt+Z and before saving.
- **Extended attributes when saving** (`copy_extended_attributes` in `platform/file_system.c`) use Linux's `listxattr` and
  `getxattr`; FreeBSD and NetBSD have `extattr_*`, macOS `listxattr` with other arguments, and OpenBSD none. Elsewhere the function
  now returns 0 ("all copied") without copying anything, so a save would drop a file's attributes in silence: it must copy them, or
  say it can't, so that such a file is written in place. This matters for MAC-PORT first (macOS keeps Finder tags and quarantine
  flags in them). Also to check: the clipboard (`wl-copy`/`xclip` exist on the BSDs too), the terminals' keys (the BSD consoles),
  `fsync` of a folder (EINVAL is already accepted), the static builds (zig can target FreeBSD, perhaps not the others), and where
  tests and CI can run them: probably a virtual machine, as GitHub has no BSD runners.

## Tests: trustworthy results (after 2.3.0, first)
From Claude Opus 5.6's review of the tests (2026-12-26, at 7bed4a3, on Ubuntu 24.04 x64 with 2 cores; Claude checked its facts
the same day). Its coverage: the 32 suites and `check_test.c` on Linux, without the regex comparison, with the counters written
before each kill: 92% of lines, 78% of branches. Of 45 random one-line bugs injected into lines the suites run, 34 made a suite
fail (at least one of those probably by a random failure) and 11 went unnoticed.

## Tests: what no test runs, and tidying up (after the section above)
From the same review. "I" is Claude Opus 5.6, who tried most of these by hand.

### SMALL-GAPS: other injected bugs that went unnoticed
Each needs only a line or two in an existing suite:

- `escape_sequence_parser.c`, line 283: the kitty keypad's 9 (`ESC [ 57408 u`). Test all ten digits, not only 1.
- `markdown_page.c`, line 293: digits and combining marks in the anchors of the manual's headings.
- `syntax_color.c`, line 9: a color name longer than its buffer, in a syntax folder of the test's own, under the sanitizers.
- `file_watcher.c`, line 224: watches of folders no longer needed must be removed. Open and close buffers in several folders and
  count the watches in `/proc/PID/fdinfo`.
- `screen.c`, line 206: the check that a cell is on the screen. Draw popups in very small terminals, under the sanitizers.
- No need for tests: `memory.c` lines 53 and 62 (the change does no harm), `rune_list.c` line 18 (only a safeguard), and
  `unicode.c` line 80 (a CR as white space hardly occurs, as it ends a line).

### REGEX-DRIFT: most shipped patterns are not compared with .NET
Of the 1,968 different patterns in the syntax files, 1,237 are not in `tests/regex/patterns.txt`: 1,225 of `more-syntax`'s 1,289
and 12 of `builtin_syntaxes.nanorc`'s 173. All of `nano-syntax`'s are there. `--check-syntax` only proves that a pattern compiles.

- Done on 2026-12-26: the two C# files `rx.csproj` needs, `PosixRegex.cs` and `CodePoints.cs`, are in `tests/regex/cs/`, and the
  program built from them alone gave `expected.out` exactly, so the results can be made again from this repository.
- `extract.py` overwrites `patterns.txt`, and would drop the 17 patterns for backreferences, `\x` and `\u`: keep those in a file of
  their own first.
- Then add the missing patterns, with sample lines for their languages, and drop repeated ones (1,016 lines hold 868 different
  patterns).
- A difference is not always a bug in the C engine: the C# class is older, and reads a short `\x` otherwise since Blite reads
  `more-syntax`. Look at each one, and list those left out on purpose, with the reason.
- Let CI fail when a shipped pattern is neither compared nor on that list, so that this can't happen again.
- Correct README's "from the syntax files it embeds" if anything is left out.

### REGEX-SANITIZERS: the regex comparison doesn't run under the sanitizers
`run.sh` always builds with `cc -O2`. Let it use `CC`, without the warnings as errors that its driver may not pass, and add it to
the sanitizer job: it runs far more of the regex engine than the suites do.

### WINDOWS-KEYS: a test program for console_key_decoder.c
CI tests only saving, pasting and the self-checks on Windows. The decoder for AltGr, the keypad and the other keys is just 140
lines, and needs no console if it is given made-up key events, as `paste_test.c` does it. Test AltGr characters on a Danish layout
(`@`, `{`, `\`), Ctrl and Alt combinations, the keypad with and without Num Lock, and characters made of two UTF-16 units.

### TEST-ASSERTS: a failed assert hides the rest of the suite
A suite ends at its first failed `assert`, so one mistake can hide several others. Let the harness have a `check(condition, what)`
that reports, goes on, and makes the suite fail at the end. Use it in new tests, and change the old ones when they are touched
anyway.

### SPLIT-MORE: t_more.py covers too much
Its 373 lines hold syntax colors, routine lists, Alt+Z, F10 `run`, encodings, macros and more. Split it by subject, such as
`t_syntax`, `t_routines` and `t_run`, so that a failure's name says what broke. The new suites go in the list in `run_suites.sh`;
then `make generate`.

## Later: Mikael's wishes
Things that Mikael wants added to Blite, sorted by priority: the topmost are the most important.

### BORDER-COLOR: The current window's border easier to see with poor fonts
Mikael (2026-12-26, testing in urxvt with `xft:Monospace` at 24 and 32 points on a 4K monitor): the double line around the current
window was almost impossible to tell from a single line, at either size; only the title, in bright white, showed which window was
current. It is that font's poor double lines: with sakura's default font they are easy to see. The border is already drawn in the
title's color (`COLOR_CURRENT_TITLE`, `window_borders.c`). If wanted someday: the other windows' borders dimmer (Mikael: "could be
a good choice"), in every theme (also 16 colors and `mono`); check how BRIEF drew it, and `t_borders`.

### SIGNING: Signed programs and packages, so that Windows warns less
Blite has applied to SignPath Foundation (December 2026) and waits for their answer.

Not decided. A signature proves who made a file and that nobody has changed it since. Blite runs without one, but Windows may show
"Windows protected your PC" for a downloaded program. A signature does not necessarily remove that at once, as Windows also looks
at how well known a program is. Looked up on 2026-12-19; check prices and rules again before choosing.

#### SignPath Foundation (Windows, others?)
[SignPath Foundation](https://signpath.org/terms). Free for open source. Claude suggests trying this first. Signs what GitHub
builds, so there is no key to look after. The publisher is shown as "SignPath Foundation". They must accept the project, and they
require two-factor login on GitHub and a line of credit.

For SignPath, Mikael has applied and turned on two-factor login; Claude changes the release workflow once they accept.

SignPath is the one to go with, also if they reject Blite at first: a paid certificate is not an option, and Blite's spirit (free,
open source, portable, and gratis forever) is a great match for SignPath.

#### Certum Open Source (Windows, others?)
[Certum Open Source](https://shop.certum.eu/open-source-code-signing-code.html). About €69 a year, or €359 with a card reader.
In Mikael's own name, after proving identity. Each release may have to be signed by hand.

This sounds highly unattractive.  Not relevant as we need an automatic signing procedure for possible emergency releases and also
in general.  Manual signing means that we sooner or later will mess up with the key signing procedure.

#### Microsoft (Windows, others?)
[Microsoft's Artifact Signing](https://azure.microsoft.com/en-us/pricing/details/artifact-signing/).  About $10 a month. Probably
not possible: individuals seem to be limited to the USA and Canada, but the sources disagree.


#### Linux: our own key for the `.rpm` files
Free.  The key must be kept secret and backed up, and users must first fetch and trust the public key. Until then, openSUSE needs
`--allow-unsigned-rpm`.


### HELP-SEARCH: Search in the built-in help
Priority: medium. Started 2026-12-22: BRIEF's menus and viewer work, and the pages describe every key; searching them is what is
left.

One text for the help and the manual (decided): everything is written once, in the `manual/` folder (GitHub Markdown, one file per
topic, `manual/README.md` the front page; Mikael's choice over one `Manual.md`), and `make generate` embeds it for the built-in
help, as it does with the syntax files. The help shows it in popups, as BRIEF did (Mikael's choice over a read-only buffer).

### PAGER: Blite as a pager, instead of most and less
Mikael's wish (2026-12-22). `git log | blite`, `make 2>&1 | blite` and `PAGER=blite`, `MANPAGER=blite`: what another program writes
goes into a read-only buffer called "(stdin)" (decided: from Blite's side the text comes in on its standard input), labeled like
F10 `run`'s buffers, so that all of Blite works on it (search, regular expressions, marking and copying, windows, routine list).
Only recorded for now; nothing is built yet.

What it takes (Claude's estimate):
- **Keys from the terminal, not from the pipe.** Blite reads its keys from standard input today (`unix_terminal.c`; `isatty`
  refuses a pipe). With a pipe there, the keys must come from `/dev/tty` on Linux and `CONIN$` on Windows, which is the larger part
  of the change, as the terminals assume standard input throughout. Testable here with the pty harness, except on Windows.
- **The buffer:** read until the end of the input, as UTF-8 or Latin-1 like a file; read-only, labeled, never in the session, no
  recovery files, no file watching. F10 `run` already makes such a buffer, so most of it exists.
- **Leaving it:** Alt+X must not ask about saving it. `q` to quit as in less would be a key of its own in that buffer only; maybe
  Esc. Decide. Avoid `q` and use Esc.
- **Later, each on its own:** - Showing the text while it still arrives (`tail -f`, a slow `make`), with the buffer growing: the
  terminals already wait for several things at once (keys, signals, file changes), so a pipe is one more, but the buffer must
  follow its end. - Colors in the text (`git log --color`, `ls --color`; less -R): the escape sequences would be shown as text
  today. Either strip them (easy) or turn them into colors (a new kind of highlighting). - `man`'s bold and underline, written as a
  character, a backspace and the character again: strip them, as `col -b` does. - Very large inputs (gigabytes): Blite keeps all of
  a buffer in memory as runes (4 bytes a character), which less doesn't.

The first version (keys from the terminal, the read-only buffer, leaving it, the manual and tests) is a day or two of work in
sessions like today's, most of it the terminals and testing; Windows needs Mikael's testing. Live text and colors are another day
or two each. Nothing in it fights BRIEF: BRIEF had no such feature, but it changes no key Blite has.

### COMPILE: Compile by running a user-specified command (default: `make`)
Priority: low. Would ease life a bit for many. A setting in the project file: `compile "make"`. BRIEF's keys for it are
COMPILE-KEY, NEXT-ERROR and ERROR-LIST below.

### ERROR-FILES: Browse compiler error files (`.err`)
Priority: low. Browse the errors like the buffer list and jump to a given one. Makes life MUCH easier for most.

### MOUSE: Basic mouse support
"Basic" could be: click to place the cursor and choose a window, the wheel to scroll, drag to mark a block, and click in the popup
lists. Others also have double-click for a word, triple-click for a line, and right-drag for a column block. While Blite uses the
mouse, the terminal's own marking and copying need Shift held down (in most terminals), so it needs a setting to turn it off.
This task overrides the "Left out on purpose" decision on the same topic.

### APPLE: Apple iOS support
Priority: low. Just for completeness albeit I don't own any Mac equipment at all. (TODO.md has MAC-PORT, about the keys and
characters of a Mac.)

### CODE-CHECK: Mikael checks the C99 source code
Priority: low. Status: some. Mikael hasn't really looked at the source code except for tiny fragments here and there, and may ask
for some changes.

### TYPE-NAMES: Meaningful type names everywhere instead of generic types such as `int`
Priority: low ???. Line numbers, columns, counts, widths and so on. Mikael, 2026-12-22: meant for the future, too much work for
now. Since 2026-12-24, CLAUDE.md asks for them in new code; the existing code changes only when Mikael asks.

### TAGS: Source code navigation with tags from open-source tools such as ctags
Priority: very low. Just a nice to have but definitely not important now.

## Later: Claude's suggestions (keep 'em coming, Claude!)
### WINDOWS-KEY-TESTS: Automatic tests with real keys on Windows
GitHub checks that `blite.exe` starts, that its syntax patterns and manual work, saving and telling pastes from keys; Mikael tests
the rest by hand.

### TRY-IT-OUT: Let a few old BRIEF users try Blite before adding many more features
Mikael and Claude know how it is meant to work, so they don't notice what confuses others.

### QUOTED-CR: Alt+Q, Enter puts a lone CR in a line, which reading the file turns into a line break
Alt+Q, Enter inserts a CR as a character, and saving writes it as it is (`a\rb`). But since 2.3.0 a lone CR always ends a line
when a file is read, so after reopening, the line has become two and the status line shows `MIXED`. Mikael (2026-12-26): CR line
endings matter more than a lone CR inside a line, which hardly anyone meets nowadays, so reading stays as it is. If anything is
done, it is at Alt+Q's end: say what a quoted Enter will become, or leave it out.

## Commands BRIEF had
### COMPILE-KEY: Compile the buffer
BRIEF's key: Alt+F10. Needs a setting for the command of each language (see COMPILE); the key now says that it is not supported.

### NEXT-ERROR: Go to the next compiler error
BRIEF's key: Ctrl+N. Needs the compile command.

### ERROR-LIST: Show the list of compiler errors
BRIEF's key: Ctrl+P. Needs the compile command; in brief.el the key goes to the previous error.

### SAVE-KEYSTROKES: Save the remembered keystrokes to a file
BRIEF's key: Alt+F8. A file format of Blite's own.

### LOAD-KEYSTROKES: Load keystrokes from a file
BRIEF's key: Alt+F7. Goes with SAVE-KEYSTROKES; in others the key lists the recorded macros.

### RESTORE-COMMAND: Restore: bring back the last session
BRIEF's key: F10 `restore`. Blite's projects do this already.

### PRINT: Print the buffer or the marked block
BRIEF's key: Alt+P. Could send the text to `lp` on Linux; Windows needs another way.

### TEMPLATES: Language templates
BRIEF's key: Space after a keyword. Expands `if`, `for` and so on.

### UNDO-SCRAP: Undoing a copy or a cut brings back the previous scrap
BRIEF's key: Alt+U, Keypad *. Blite keeps the new scrap.

### NEXT-CHAR: Next and previous character, also across line ends
BRIEF's key: F10 `next_char`, `prev_char`.

### CENTER: Center the line's text between the first column and the right margin
BRIEF's key: F10 `center`. Needs the margin setting (F10 `margin` in BRIEF).

## Pure BRIEF in DOSBox
Claude has installed BRIEF 3.1 in `dosemu2` and uses it actively to perform tests and decide on how
things should work.

### BRIEF-LOOK: Compare the look of BRIEF 3.1 with Blite's `brief` theme
The colors and borders. A screenshot would be very useful.

Practical things:
- **Keys:** DOSBox uses some key combinations itself, such as Ctrl+F9, which closes it at once, and Alt+Enter for full screen. The
  desktop may take some Alt keys too. If a key acts oddly, it may not be BRIEF's fault.
- **Files:** give DOSBox a folder of copies, not the real project folder. BRIEF is from before UTF-8 and long file names, so it
  could damage files with æ, ø and å, and it only sees short names.

## Only in the Emacs version
These are probably not BRIEF's own, but may be useful.

### WORD-SEARCH: Search for the word at the cursor
Key in brief.el: Ctrl+F5, backward Ctrl+Alt+F5. Needs another key: Ctrl+F5 switches case sensitivity in Blite, as in BRIEF.

### WORD-TRANSLATE: Translate the word at the cursor
Key in brief.el: Ctrl+F6, backward Ctrl+Alt+F6. Needs another key: Ctrl+F6 switches regular expressions.

### INCREMENTAL-SEARCH: Search while typing
Key in brief.el: Ctrl+S, backward Alt+S. BRIEF had it as F10 `i_search`, without a key. Also Ctrl+S in others; Alt+S is search.

### SEARCH-DIRECTION: Search again in a given direction
Key in brief.el: Shift+Ctrl+F5, Shift+Alt+F5. Shift+F5 repeats in the last direction.

### READ-ONLY-KEY: Switch the buffer between read-only and writable
Key in brief.el: Alt+F11. Blite has it as F10 `read_only`, without a key.

### SYNTAX-INDENT: Indent the line or block by the syntax
Key in brief.el: Tab, Ctrl+Alt+Tab. Blite's Tab indents a marked block by a tab stop.

### TABS-TO-SPACES: Convert tabs to spaces in the marked block
Key in brief.el: Ctrl+C Tab. Ctrl+C centers the line in Blite, so it would be an F10 command.

### PASTE-REPLACES: Pasting replaces the marked block
Key in brief.el: Ins. Blite pastes at the cursor and leaves the block.

### ALT-D-BLOCK: Alt+D deletes the marked block
Key in brief.el: Alt+D. In Blite, Alt+D always deletes the line, and Del deletes the block.

## Only in others' lists
Some of these may come from BRIEF; Mikael would know. The keys are others', and free in Blite unless the remark says otherwise.
Many terminals can't tell Ctrl+Shift+letter or Ctrl+Enter from the plain key, so keys of that kind need a second way on Linux.

It is worth noting that others are often graphical applications, which explains how they can use "impossible" key strokes.

### WORD-COMPLETION: Complete the word from words in the buffers
Key in others: Ctrl+Shift+Comma, Ctrl+Shift+Dot. Claude's favorite in this list. Needs a key that all terminals can send.

### SCROLL-SIDEWAYS: Scroll the window: up, down, left, right
Key in others: Shift+F1, Shift+F2, Shift+F3, Shift+F4. Blite has up and down on Ctrl+E and Ctrl+D; left and right are new.

### WORD-CASE: Word at the cursor in uppercase, lowercase, capitalized
Key in others: Ctrl+F1, Ctrl+F2, Ctrl+F7. F10 `toupper` and `tolower` change the marked block, or the whole line without one;
neither a word.

### BLOCK-CASE-KEYS: Keys for the marked block in uppercase, lowercase
Key in others: Ctrl+F3, Ctrl+F4. Only keys for F10 `toupper` and `tolower`.

### LINE-ABOVE: Open a new line above the current one
Key in others: Ctrl+Shift+Enter. Ctrl+Enter opens one below already.

### INSERT-FILE-NAME: Insert the buffer's file name
Key in others: Ctrl+A.

### BLOCK-START: Go to the beginning of the marked block
Key in others: Alt+Y. F10 `swap_anchor` goes to the other end.

### BLOCK-ONE-COLUMN: Shift the marked block one column right
Key in others: Shift+F8. Tab moves it a whole tab stop.

### BLOCK-FILL: Fill the marked block with a character
Key in others: Alt+F. Needs another key: Alt+F shows the file name in Blite (Alt+F is redundant in Blite). The only one of "Same
key, another command" below that is worth including, according to Mikael.

### BOOKMARK-LIST: Choose a bookmark from a list
Key in others: Alt+Shift+J. With the line's text; Alt+J asks for a number.

### COPY-WORD: Copy the word at the cursor to the scrap
Key in others: Ctrl+E. Needs another key: Ctrl+E scrolls in Blite.

### SCRAP-HISTORY: Paste something copied earlier, from a list
Key in others: Ctrl+L. Blite's scrap holds only the last one.

### HEX-VIEW: Show the buffer as hexadecimal
Key in others: Ctrl+Shift+H.

### ALTERNATE-KEYS: Other BRIEF clones offer these keys with other commands.
Decided: these keys stay as in BRIEF, not as in others.

F10 `backups on|off` exists since 2.1.0, so Ctrl+W could be freed, but it stays on backups until a free key is really needed
(Mikael, 2026-12-21).  Ctrl+W should probably be freed as soon as possible so as to not confuse people in the future.

#### Ctrl+K
1. BRIEF: Delete to the start of the line.
2. OTHER: Delete the word under the cursor.

#### Ctrl+W
1. BRIEF: Backups on/off (who toggles backups on and off?).   The key should be freed as soon as possible.
2. OTHER: Next window.

#### Ctrl+E
1. BRIEF: Scroll up (whoever uses this ancient TTY feature at all?).  The key should be freed as soon as possible.
2. OTHER: Copy the word under the cursor.

#### Alt-F
1. BRIEF: Show the file name.  Much easier to just hit Alt+B to see the full path in the buffer list.
2. OTHER: Fill the marked block with a character (?).

This one is the only worth including in Blite according to Mikael.

## Left out on purpose
- A yellow title on the current window, as in BRIEF 3.1: the double line already shows which window is the current one.
- A macro language.
- Compiler support for compiling (Alt+F10) as this is a pretty big and wide-ranging change, and requires constant maintenace.
  Sensible compiling support is almost there with the `F10` + "run ..." command (sentence added by Mikael).  We just need to be
  able to pick up `.err` files, possibly parse the file name, line number, and the optional character number.  This is itself a big
  task, but perhaps we can solve it with a simple regex (with named groupings, somethat would require an extension of Blite's
  regex engine) that picked out the four parts of an error message we're interested in:
  1. File path.
  2. Line number.
  3. Possibly character number.
  4. Error text.  Mikael would **love** to have `.err` support.  I guess most bake and build can, somehow, be made to make these.
  `.err` simply means that the output of the compiler for a given source file is written to a file of the same name, and path, but
  with the added extension of `.err` so that `~/Projects/Cheese/Cake.c`'s error list ends up in `~/Projects/Cheese/Cake.c.err`.
  `make clean` should remove those again and `make` should unconditionally overwrite them.  Alternatively, the output of `make ...`
  itself should be parsable by the new, enhanced regex engine, perhaps with line sentinels such as "Copyright (c) Blazeware 2026"
  so that we can fairly simply detect, extract, and process any and all error messages from a variety of compilers.
- The macro language and macro files (F9): Blite will not have them (unless we someday embed LUA or Python into the editor).
- Others' debugger, symbol and build commands, dialogs and aliases: they belong to a large development environment (an IDE).
- Commands that only make sense in Emacs, such as its frames, menu bar and prefix keys.
- Tab in a column block indents the whole lines, as in the BRIEF 3.1 manual (page 81), not only the column. To be changed only if
  Mikael cannot live with it.  People should probably be using spaces when they want to indent a column block: It already works.
