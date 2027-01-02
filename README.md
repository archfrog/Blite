# Blite
Blite stands for "BRIEF Lite" and is a supercharged, portable BRIEF-style console editor in a single file, written in C99.

Blite is a small console editor.  It was coded entirely by Claude Opus 5.5 under the helpful guidance of
Mikael Egevig.  It was made mostly to see how useful "vibe coding" (pure AI coding) is, and because Mikael has missed BRIEF deeply
ever since Borland purchased it and killed it off.  He even talked to the CEO of Borland once about porting BRIEF to 32-bit
systems, but the talks didn't lead to anything useful.  Now, Blite offers true 64-bit editing and much more.  Claude and Mikael
will continue to enhance Blite until it is even better than BRIEF v3.1 was.  The only notable exception is that there are **no**
plans to add BRIEF's macro language because Mikael didn't use that after 1993 and really hasn't missed it much.

![Blite with two windows on its own C source code, in the brief theme](images/blite.png)

Blite is written in C99. It needs no runtime and no libraries beyond the C library, and everything is in one executable of about
750 KB, including the manual and the syntax coloring for all its languages: about the size of BRIEF 3.1 itself, whose 71 files take
742 KB.

Blite supports a growing number of features from BRIEF v3.1:

* BRIEF's keymap, including the keypad keys for copy, cut, paste and undo
* The virtual cursor, which moves freely past the ends of lines, below the end of the file and into tab space
* Any number of buffers, with a buffer list (Alt+B)
* Tiled windows: split, resize, delete and zoom them, with or without borders
* Inclusive, non-inclusive, line and column blocks, and a scrap to copy, cut and paste them with
* Indenting and outdenting a marked block
* Search and translate, forward and backward, with BRIEF's regular expressions; both stay inside a marked block if there is one
* Undo and redo, of cursor moves and marks too
* Reformatting paragraphs to a right margin, also in comments and Markdown, and wrapping lines while typing
* Ten bookmarks
* Go to line, go to routine (Ctrl+G), and go to the matching bracket (Alt+Left and Alt+Right)
* Remembering and playing back keystrokes, and repeating a command (Ctrl+R)
* Insert and overstrike mode, automatic indentation, and tabs or spaces
* Read-only buffers and backup files
* A shell in the folder of the current file (Alt+Z)
* Running a command into a new buffer (F10 `run`)
* A small set of commands by name (F10)

These features of BRIEF v3.1 are not supported:

* The macro language, and macro files (F9)
* Saving keystroke macros to files, and loading them
* Compiling from the editor (Alt+F10), and going through the compiler's errors
* Language templates
* Printing (Alt+P)
* Extending a marked block by searching (a search stays inside the block), and the restore command
* The mouse

Blite also has features of its own:

* Syntax coloring for more than 120 languages and file types, with nano's syntax files or your own
  ([the list](manual/screen.md#syntax-coloring))
* Color themes in 16 or 256 colors
* A vertical ruler
* UTF-8, with double-width and combining characters
* LF, CRLF and CR line endings, kept as they are; even mixed line endings are supported, each line keeping its own
* Projects, with their own settings and a session that brings back the buffers, windows and bookmarks
* Reloading files that other programs have changed
* Recovery files: unsaved changes survive the terminal being closed or the system shutting down, crashes and power cuts
* A popup for errors that put your text at risk, such as a save that fails, so that they are not missed
* A routine list (Ctrl+G) with the names first and the type returned last
* Typing in the routine list to show only the names you want
* Typing in the buffer list to show only the buffers you want, by name or by folder
* Copying to and pasting from the system's clipboard
* Highlighting the line with the cursor
* Showing tabs, if you want
* Trailing whitespace shown, so that it is never missed
* Optionally removing trailing whitespace when saving
* Removing empty lines at the end of the file when saving, which can be turned off
* Wildcards in file names, such as `src/**/*.c`, on the command line and in Alt+E
* `~` for your home folder in file names, on Linux and Windows alike: on the command line, at the prompts, in the settings
  files, and in the window titles and the buffer list
* No network code: Blite never goes on the Internet, so it can't send anything anywhere

Blite differs from BRIEF v3.1 on purpose in a few places, where we think another way works better. If you know BRIEF well, these
are the ones to know about:

* Tab and Shift+Tab on a marked block write each line's indentation anew, with tabs only or (with `--no-use-tabs`) spaces only,
  and move lines without indentation too. BRIEF added a tab after the indentation that was there, and moved only indented lines.
* Search and translate in a marked block lock it: its ends stay where they are when the cursor moves, until Esc or the mark key
  removes it. So a search can't extend a block, but a stray key can't cost you the block either.
* Undo: redo still works after moving the cursor (in BRIEF, any move ended it), and typing is undone a word at a time.
* Backspace at the start of a line joins it to the line above in insert mode, as in most editors; BRIEF did nothing there.
* A file name without a folder at Alt+E, Alt+R, Alt+W and Alt+O is in the folder of the current buffer's file, as source trees
  are deep today; BRIEF took it from the current folder.
* Up and Down at a question stop at the oldest and the newest answer, and Down past the newest brings back what you had typed.
  BRIEF went round in a ring and lost the text typed.
* Alt+W asks before it overwrites an existing file, both for a buffer without a file and for a marked block; BRIEF replaced
  the file without asking.
* The cursor goes at most a window's height below the end of the file, and no scrolling takes the end of the file out of the
  window. BRIEF's limit was the screen's height, and its PgDn could scroll the whole file out of sight.
* Ctrl+Left, Ctrl+Right and the keys that delete words use BRIEF's word stops for C files in every file; BRIEF used white space
  alone in other files.
* In virtual space (past the end of a line, inside a tab, below the end of the file) the cursor keeps its insert or overstrike
  shape and stops blinking, the same on every system; BRIEF used shapes of their own there.
* The routine list (Ctrl+G) shows each name with its parameters and, after `→`, the type it returns, and typing filters it by
  the names; BRIEF listed the names alone.
* Typing in the buffer list shows only the buffers whose name holds it, so its commands are on Alt+E, Alt+D and Alt+W instead of
  E, D and W.
* Backup files are off by default (`--backups` turns them on), and keep the whole name: `foo.c.bak`, so that `foo.c` and `foo.h`
  don't share one.
* Saving removes empty lines at the end of the file, except in diff and patch files (`--no-strip-empty-lines` turns it off).
* Error messages are white on red, so that they are not missed; BRIEF colored only their letters.
* There is no clock on the status line.
* Options have long names in the GNU style, such as `--no-backups`, and come from `BLITE_FLAGS` (not `BFLAGS`, which other BRIEF
  clones use too), the configuration files and the command line.

The home page of Blite is <https://brief-editor.org>. The source code, new versions and the place to report problems are on GitHub,
<https://github.com/archfrog/Blite>.

## Installation
Everything is on the [Releases page](https://github.com/archfrog/Blite/releases), for x64 and ARM64.

| System | File | How to install it |
| :-- | :-- | :-- |
| Debian, Ubuntu, Linux Mint | `.deb` | `sudo apt install ./blite_*.deb` in the folder you downloaded it to |
| Fedora | `.rpm` | `sudo dnf install ./blite-*.rpm` |
| openSUSE | `.rpm` | `sudo zypper install --allow-unsigned-rpm ./blite-*.rpm` |
| Arch Linux, CachyOS, Manjaro | AUR | `blite-bin` on the AUR: `yay -S blite-bin` or `paru -S blite-bin` |
| Other Linux distributions | `.tar.gz` | Unpack it and copy `blite` to a folder in your `PATH`, such as `~/.local/bin` |
| Windows 10 and 11 | `.zip` | Unpack it and copy `blite.exe` to a folder in your `PATH` |

`amd64` and `x86_64` in the name of a package mean x64; `arm64` and `aarch64` mean ARM64. The packages are not in the
distributions' own repositories, so a new version has to be downloaded in the same way. There is nothing else to install, except
for the clipboard on Linux. To build Blite yourself, see [Building](#building).

**The clipboard on Linux** needs one small program, which Blite runs to copy to and paste from other programs:

| Desktop | Package | Arch, CachyOS | Debian, Ubuntu | Fedora |
| :-- | :-- | :-- | :-- | :-- |
| Wayland | `wl-clipboard` | `sudo pacman -S wl-clipboard` | `sudo apt install wl-clipboard` | `sudo dnf install wl-clipboard` |
| X11 | `xclip` | `sudo pacman -S xclip` | `sudo apt install xclip` | `sudo dnf install xclip` |

`echo $XDG_SESSION_TYPE` tells which of the two you have. Everything else works without them, and so does copying and pasting
within Blite. Blite then asks the terminal to set the clipboard (OSC 52), as it also does over SSH. Not all terminals do that,
tmux only with `set -g set-clipboard on`, and only up to 75,000 bytes, and what other programs have copied can then only be pasted
with the terminal's own key, often Ctrl+Shift+V. Windows needs nothing for the clipboard.

## Uninstalling
Remove the program in the way it was installed:

| System | How to remove it |
| :-- | :-- |
| Debian, Ubuntu, Linux Mint | `sudo apt remove blite` |
| Fedora | `sudo dnf remove blite` |
| openSUSE | `sudo zypper remove blite` |
| Arch Linux, CachyOS, Manjaro | `sudo pacman -R blite-bin` |
| Other Linux distributions | Delete the `blite` you copied, such as `~/.local/bin/blite` |
| Windows 10 and 11 | Delete the `blite.exe` you copied |

Blite changes nothing else on the system, and it has no installer on Windows and writes nothing in the registry. The packages leave
your own files alone, as packages do; these are all that Blite can have left:

| What | Linux | Windows |
| :-- | :-- | :-- |
| Your settings and syntax files, if you made them | `~/.config/blite` | `%USERPROFILE%\.config\blite` |
| Recovery files of unsaved text | `~/.local/state/blite` | `%LOCALAPPDATA%\Blite` |
| Project settings and sessions, where you asked for them | `.blite.cfg` in the project's folder | the same |
| Backups, if you turned them on | `notes.txt.bak` beside each `notes.txt` saved | the same |

To remove the first two on Linux, `rm -r ~/.config/blite ~/.local/state/blite` (`$XDG_CONFIG_HOME/blite` and
`$XDG_STATE_HOME/blite` instead, if you have set those variables), and in PowerShell on Windows,
`Remove-Item -Recurse "$env:USERPROFILE\.config\blite", "$env:LOCALAPPDATA\Blite"`. `find ~ -name .blite.cfg` lists your
project files on Linux. If you opened files with Blite through File Explorer's "Open with", Windows itself keeps Blite in that
list; delete the key `HKEY_CURRENT_USER\Software\Classes\Applications\blite.exe` with the Registry Editor to remove it.

## Using Blite
    blite file.c             # edit a file
    blite 'src/**/*.c'       # edit every .c file below src
    blite -s                 # make the current folder a project, which keeps its session

Press **Alt+H** in Blite for the help: it is the [manual](manual/README.md), which describes every key, command and setting.

![Blite's help, on BRIEF's regular expressions](images/help.png)

Its pages:

* [Quick reference](manual/keys.md): every key on one page
* [Moving the cursor](manual/cursor.md), [Editing](manual/editing.md), [Blocks and the scrap](manual/blocks.md),
  [Search and translate](manual/search.md)
* [Buffers and files](manual/buffers.md), [Windows](manual/windows.md), [Commands (F10)](manual/commands.md),
  [Other keys](manual/other.md)
* [Files on disk](manual/files.md), [The screen](manual/screen.md), [Settings and sessions](manual/settings.md)

## Building
Any C99 compiler and `make`. On Arch-based systems such as CachyOS: `sudo pacman -S base-devel git`.

    git clone https://github.com/archfrog/Blite blite
    cd blite
    make -j$(nproc)          # builds ./blite, one job per processor core
    sudo make install        # /usr/local/bin/blite, and the documentation in /usr/local/share/doc/blite
    make install PREFIX=~/.local     # or just for you

[CONTRIBUTING.md](CONTRIBUTING.md) has the rest: cross-compiling, the tests, the source map, and how Blite came to be.

## How Blite is tested
The tests run before every commit, and again in GitHub's CI for every push and pull request:

* **The editor itself:** 32 test suites start Blite in a pseudo-terminal, press keys, and read the screen back, text and colors
  alike ([pyte](https://github.com/selectel/pyte)). They cover editing, blocks, search and replace, undo, windows, the buffer
  list, sessions, saving and recovery files, and compare everything Blite shows with the recorded output, so that a change nobody
  meant shows up.
* **The regular expressions:** Blite has an engine of its own. 1,016 patterns, from the syntax files of GNU nano and nearly all
  of Blite's own, and some for what they don't use (backreferences, `\x` and `\u`), search 3,251 sample lines, and
  the 172,833 lines of results (every match, where it starts and how long it is) must be identical to .NET's. The patterns of
  the other collection Blite embeds aren't compared yet.
* **Memory errors and undefined behavior:** the suites run again under AddressSanitizer and UndefinedBehaviorSanitizer, which must
  report nothing.
* **Compilers and platforms:** gcc and clang with `-Wall -Wextra -pedantic` and warnings as errors, and zig for the static release
  builds. The static ARM64 build runs the suites on an ARM64 machine, the Windows x64 and ARM64 builds run 2 test programs (saving
  and pasting) on Windows, and the .deb and .rpm packages are installed on Debian, Ubuntu, Fedora and openSUSE.
* **Self-checks:** `blite --check-syntax` checks that every syntax pattern can be used, and `blite --check-manual` the built-in
  manual's links and that it describes every key.
* **Refactorings:** `tests/t_compare.py` compares every screen cell of the old and the new build.

What isn't automated:

* **BRIEF 3.1:** where Blite follows BRIEF, it is compared with BRIEF 3.1 itself, running in a DOS emulator (dosemu2); this is not
  part of CI.
* **The Windows console:** keys, AltGr, the keypad and drawing can't be tested by the suites, which need a Unix pseudo-terminal.
  Mikael tests them on Windows 11 on x64, as well as Linux on CachyOS and Ubuntu Server. The ARM64 programs are tested only by
  CI.

[tests/README.md](tests/README.md) describes every test.

## License
Blite is free software: you can redistribute it and/or modify it under the terms of the **GNU General Public License** as
published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is
distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; see `LICENSE` for the details.

    Copyright (C) 2026-2027 Mikael Egevig

The executable holds syntax files by others, under the same license (see below). [LICENSE-SYNTAXES.md](LICENSE-SYNTAXES.md) has
their authors and notices; keep it and `LICENSE` with the executable when you pass it on. Before version 2.0 Blite was under the
BSD 3-Clause License.

## Credits
Blite was designed by Mikael Egevig and written by Claude Opus 5.5, an AI model made by Anthropic, in stages: first in Go, then
in C#, and finally in C99.

Claude Opus 5.5 writes the code.  Mikael guides and tests.  Claude Opus 5.6 reviews the project now and then.

### Improved Nano Syntax Highlighting Files
The `more-syntax` folder of the source code holds 95 files from this collection
(<https://github.com/galenguyer/nano-syntax-highlighting>, version 2026.12.01), unchanged. Galen Guyer maintains it; Anthony
Scopatz started it in 2010 (<https://github.com/scopatz/nanorc>), and at least a hundred people have contributed. Its copyright
notice:

    Copyright (C) 2022+ Galen Guyer
    Copyright (C) 2014+ Anthony Scopatz et al.

It is distributed under the **GNU General Public License, version 3 or later**; some files name other authors and compatible
licenses. `more-syntax/README.txt` says which files were left out, and why. Thanks to all of them.

### GNU nano
Blite's syntax coloring is built on the work of the **GNU nano** project (<https://nano-editor.org/>). Blite reads nano's `.nanorc`
syntax format, its color names and its 256-color shade numbers. The `dark` theme copies nano's default look.

The `nano-syntax` folder of the source code holds the syntax files of **GNU nano 9.4**, unchanged, and `debian.nanorc` from
Debian's nano package. They are

    Copyright © 1999-2011, 2013-2016 Free Software Foundation, Inc.
    Copyright © 2014-2026 The contributors to GNU nano

and are distributed under the **GNU General Public License, version 3 or later**. The full license text is in
`nano-syntax/COPYING`, and some files name their original authors in their headers. You can get nano's source, including these
files, from <https://nano-editor.org/dist/>. The files are embedded in Blite's executable without their comments. Blite's own
syntax definitions use nano's format and share some short, generic patterns with nano's files, such as a language's keyword list
and the quoted-string pattern.

Thanks to Chris Allegretta, David Lawrence Ramsey, Benno Schulenberg and all nano contributors.
