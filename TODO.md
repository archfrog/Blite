# TODO
The tasks for Blite 2.3.0, aimed at a few weeks from now.

## 2.3.0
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

### DEL-MISSING: F10 del says "File deleted." for a file that doesn't exist
`del nope.txt` and `del no/such/dir/x` both answer "File deleted.". `fs_delete_file` (`src/platform/file_system.c`) takes `ENOENT`
on Linux, and `ERROR_FILE_NOT_FOUND` on Windows, for success. That is right for `recovery_store.c`, but not for `delete_file` in
`extended_commands.c`, where the user typed the name.

- Keep the lenient behavior for recovery files, and give `del` an error naming the file. Say in `file_system.h` which is which.
- Test: `del` on a file (it is gone), a missing file, a missing folder, a folder (now "Is a directory"), a file in a folder that
  takes no changes, and a name with `~`.
- It loses no data, so it needs no release of its own: it goes into 2.3.0.

### REGEX-README: README.md says the regex test covers every embedded syntax file
Found by checking the review's REGEX-DRIFT (2026-12-26): README.md's regex paragraph says "1,016 patterns, from the syntax files it
embeds", but 1,225 of `more-syntax`'s 1,289 different patterns and 12 of the built-in syntaxes' 173 are not compared (all of
`nano-syntax`'s are). Claude wrote that sentence in 1d69010. Say what is compared (nano's and most built-in patterns) until
REGEX-DRIFT makes the sentence true; `make generate` keeps the numbers.

### README-ARM64: README says that Mikael tests Windows on ARM64
He has only x64 machines, as CLAUDE.md says. Correct README.md's "What isn't automated" (line 181): Mikael tests on Windows 11 on
x64, and the ARM64 programs are only tested automatically, by CI.

### README-NUMBERS: tests/README.md has old numbers
It says 999 patterns and 3,245 sample lines; there are 1,016 and 3,251. Correct them, and add the file to `PLACES` in
`tools/gen_test_counts.py`, so that `make generate` keeps them true.

### SAVING-COMMENTS: old comments in t_saving.py
Lines 56, 71, 158 and 159 describe the line endings before 2.3.0: stray CRs that stay characters, and LF lines that become CRLF
when saved. Every line keeps its own ending now, and a CR always ends one.

### MULTIPLE-ERRORS: Several errors need one Enter each
Mikael (2026-12-25): each error at the start gets a popup of its own, one after the other (`show_open_errors` in `editor.c`). That
works, but it is annoying when many names point at the same missing share or drive: one Enter per file. Blite should probably show
one popup with a list of the problems, one per line (a popup that fits its contents, scrolled when the list is longer than the
screen), closed with one Enter or Esc. Look also at the other places that can give several errors at once: the start's messages on
the status line (several notes and errors, where only one may fit or be kept), wildcard patterns at Alt+E, and the failed system
calls (`show_system_errors`, also a popup each).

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

### WINDOWS-TESTING: Mikael needs instructions on how to setup libvirt+QEMU/KVM on CachyOS.
This also needs to be documented in the `CONTRIBUTING.md` document so that anybody can set up a full development/test environment.

I want Claude to have a full Windows 11 x64 installation to test on.  I've only got a single powerful computer so my plan is to set
up a virtual machine running Windows 11 x64 for diagnostic and testing purposes.

### WINDOWS-VM: A Windows 11 x64 guest under QEMU/KVM that Claude can drive
Mikael (2026-12-26): so that most Windows rounds don't need his laptop. Mikael installs Windows 11 x64 in virt-manager (libvirt,
QEMU/KVM on CachyOS; UEFI with OVMF, a TPM with swtpm, the virtio drivers ISO; unactivated Windows is enough for testing), turns on
Windows' OpenSSH Server, and gives Claude a user with an SSH key. Then:
- Over SSH: copy builds (`scp`), run `blite.exe` and the programs of `tests/windows/`, check Windows paths, shares and drives (as
  MISSING-SHARE needed), PowerShell.
- Try the Python harness against Blite on Windows over `ssh -tt`: Windows' SSH sessions run in a pseudo-console (ConPTY), so the
  t_* suites might run there, the first screen tests of `src/terminals/windows/`. ConPTY translates keys, so it is not the same as
  a real console window.
- Real keys and the screen of a console window: `virsh send-key` (AltGr, the keypad) and `virsh screenshot`, slow but real. Decide
with Mikael what Claude may do in the VM (permissions). The laptop stays the last check before a release; ARM64 stays with CI's
runners.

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

The review (below) asks for the same as `make coverage`, to keep its gaps from coming back. It needs LEAK-CHECK's signal, so that
a Blite ended by the harness writes its counters (`__gcov_dump()`) instead of the patch in the copy: else 66% instead of 92%. Do
LEAK-CHECK first.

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

### MAC-PORT: Characters and keys to plan for (waits for a Mac to test on)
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

### LEAK-CHECK: the sanitizer job sees no leaks in a Blite that is killed
`Ed.close()` in `tests/harness.py` sends SIGKILL, so LeakSanitizer, which reports at exit, never runs there. Only about 66% of the
lines run in a process that exits normally, against 92% in all. (Other AddressSanitizer errors are reported at once, killed or
not.)

- Shown by: a leak planted in `line_sorter_sort` gave no report in the whole sanitizer run. With a leak check just before the kill,
  `t_sort` alone gave 23 reports.
- What worked: a signal handler for SIGUSR1 that calls `__lsan_do_recoverable_leak_check()` and then `_exit(0)`; `Ed.close()` sends
  the signal, waits up to 3 seconds, and only then kills. It must be compiled only into sanitizer builds, never into a release.
- Don't use SIGTERM for it: that writes recovery files.
- The real source had no leaks with this check, so CI should stay green.
- Done when a leak planted in the sort code makes the sanitizer job fail.

### TEST-UMASK: t_safe_save fails with another umask than 022
The suite prints the new file's mode and the umask, and `expected/t_safe_save.out` holds 022's. With umask 002, which some
distributions give ordinary users, it fails every time. Set `os.umask(0o022)` in `harness.py`, so that it holds for every suite. A
second case with umask 077 would show that Blite follows the umask.

### TEST-ROOT: three suites fail as root, without saying why
`t_safe_save`, `t_session` and `t_help` need files and folders that can't be written, and root can write them all. `run_suites.sh`
should stop at once with a clear message when `id -u` is 0.

### TEST-FOLDERS: two runs at the same time break each other
All suites use fixed names in `/tmp`, for their folders and for `.actual`, `.diff` and `.status`; so does `regex/run.sh`. When two
runs overlapped by accident, nearly every suite failed. It also means that two users, or two checkouts, can't test at once.

- Let `run_suites.sh` make one folder with `mktemp -d`, pass it on in a variable, and have `harness.py` give each suite its own
  folder in it, including `STATE_FOLDER`. Print where the diffs are, and remove the folder when all is well.
- Some expected output holds the path (`/tmp/t_session/...`), and `t_status` depends on its length in the window title tests.
  Replace the path in the output, and give `t_status` a folder of a known length.
- Name the folders after their suites at the same time: `t2` to `t11` don't say whose they are.
- Update the CI step "Show test differences", which reads `/tmp/t_*.diff`.

### TEST-TIMEOUT: a suite that hangs blocks the run forever
`run_suites.sh` waits without a limit, and no CI job sets `timeout-minutes`. Give each suite a time limit (a run takes about 32
seconds on 2 cores; sanitizer runs need more), report the suite as timed out with its last output, and set `timeout-minutes` in CI.

### HELP-FLAKY: t_help fails at random
Part 6c ("error popup still there") printed `Keys` instead of `Error` in 1 of 6 normal runs: the screen was read before the Keys
popup had closed. `t_help` also failed once more in a later run of unchanged code; its diff was not kept.

- Add a harness function that waits until a condition on the screen holds, as `wait_status` does for the status line, and use it
  after closing a popup. A longer `BL_WAIT` only makes the failure rarer.
- Look for the same pattern (a key that closes something, then a read at once) in the other suites. `t_more` once failed for an
  injected bug in `recovery_store.c` that it seems to have nothing to do with, which may be a second flaky test.
- Done when 20 runs in a row pass.

## Tests: what no test runs, and tidying up (after the section above)
From the same review. "I" is Claude Opus 5.6, who tried most of these by hand.

### SAVE-UNNAMED: saving a buffer without a file name
Alt+W in a new buffer asks "Write as:"; no suite answers it. This is the most important gap, as it is about the user's text. Test:
a name, Esc, an empty answer, a name with `~`, a name that exists, a folder that doesn't, and that the syntax follows the new name.

### CASE-TESTS: F10 toupper and tolower
`toupper` runs only in places where it changes nothing, and `tolower` not at all. Test the current line and all four kinds of
block, with letters outside ASCII (`å`, `Æ`), undo, and a read-only buffer.

### ANCHOR-TESTS: F10 swap_anchor
Test every kind of block, twice in a row (the cursor comes back and the size stays), a block marked upward, no block, and a locked
block, whose own code (`go_to_other_end`) no test runs. The locked block was not tried.

### PROMPT-HISTORY: Up's first press seems to do nothing, and Down loses what was typed
Up and Down go through the earlier answers at every prompt (`prompter_ask`, `manual/buffers.md`). Two things in it are awkward:

- The search prompt opens with the last answer in it, and the first Up shows that same answer again. After searching for `one`,
  `two` and `three`: F5 shows `three`, Up `three`, Up `two`. F10's prompt opens empty, so its first Up works as expected.
- Down past the newest answer always empties the prompt, instead of bringing back what was there before Up: the filled-in answer,
  or text the user had begun to type.

Suggested: Up skips an answer equal to the text shown, and Down past the newest one restores the text from before the first Up. See
first what BRIEF 3.1 does, as that is the default answer, and let Mikael decide if it differs.

### PROMPT-TESTS: history, pasting and quoting at the prompts
In `prompter.c` no test runs Up and Down through earlier answers, a bracketed paste (only its first line is used), or quoting a key
at a prompt (`insert_quoted_key`; not tried). For the history, do PROMPT-HISTORY first, then test:

- a prompt that opens with an answer (search) and one that opens empty (F10); Up at the oldest answer and Down at the newest
- text typed before Up, and an earlier answer that is edited before Enter
- each kind of question keeping its own answers, and a repeated answer

### QUOTE-TESTS: Alt+Q with control keys
No test covers the control characters it types, `Ctrl+\`, `Ctrl+]`, `Ctrl+^` and `Ctrl+-` among them, nor a paste after Alt+Q.
Removing the line that draws the "Quote:" message went unnoticed too. Only Ctrl+A, an arrow key and Tab were tried.

### OVERSTRIKE-TESTS: Backspace, Enter and tabs in overstrike mode
Much of `editing_backspace` never runs (18 of 35 lines do), and neither does Enter on the last line in overstrike mode. Test
Backspace after and inside a tab, on wide and combining characters, and in virtual space; also in insert mode where the cursor is
inside a tab.

### WRONG-ANSWERS: messages for values that Blite doesn't know
No test gives an unknown `theme` or `syntax`, a wrong `colors` or `ruler` value, or the old `block_search`; nor writes a column
block to a file, reads a file into itself, or reads one that doesn't exist with Alt+R.

### RECOLOR-TESTS: trailing whitespace after changing theme or colors
`syntax_highlighter_recolor` forgets the cached color of trailing whitespace; an injected bug that kept it went unnoticed. Show
trailing spaces, change the theme and the color depth with F10, and compare the color with that of a fresh start.

### FAILED-CALLS: more failing system calls in t_system_errors
`fail_calls.c` can make `fsync`, `fclose` and `tcsetattr` fail. The paths for a failing `write`, `rename`, `fchmod` or `close`
while saving, a backup that can't be made, a recovery file that can't be deleted, and `pipe` and `fork` for F10 `run` have no test
or only a partial one. Begin with those that save text: the old file must stay whole.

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

- Mikael has the C# source, and commit 1d69010 used it on December 25: its `PosixRegex` first gave the old `expected.out` exactly.
  Do the same check again before adding anything.
- `rx.csproj` needs only two files of it, `Highlighting/PosixRegex.cs` and `Characters/CodePoints.cs`. Put both in
  `tests/regex/cs/`, so that the results can be made again from this repository alone, and change `rx.csproj` and `tests/README.md`
  to match.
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

### ALTERNATE-KEYS: Other BRIEF clones offer the keys key with other commands.
Decided: these keys stay as in BRIEF, not as in others.

F10 `backups on|off` exists since 2.1.0, so Ctrl+W could be freed, but it stays on backups until a free key is really needed
(Mikael, 2026-12-21).  Ctrl+W should probably be freed as soon as possible so as to not confuse people in the future.

#### Ctrl+K
1. BRIEF: Delete to the start of the line.
2. OTHER: Delete the word under the cursor.

#### Ctrl+W
1. BRIEF: Backups on/off.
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
