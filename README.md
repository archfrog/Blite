# Blite (BRIEF Lite), a portable BRIEF-style console editor in C99

Blite is a small console editor for Linux and Windows.  It was coded entirely by Claude Opus 5.5 under the helpful guidance of
Mikael Egevig.  It was made mostly to see how useful "vibe coding" (pure AI coding) is, and because Mikael has missed BRIEF deeply
ever since Borland purchased it and killed it off.  He even talked to the CEO of Borland once about porting BRIEF to 32-bit
systems, but the talks didn't lead to anything useful.  Now, Blite offers true 64-bit editing and much more.  Claude and Mikael
will continue to enhance Blite until it is even better than BRIEF v3.1 was.  The only notable exception is that there are **no**
plans to add BRIEF's macro language because Mikael didn't use that after 1993 and really hasn't missed it much.

Blite supports a growing number of features from BRIEF v3.1:

* BRIEF's keymap, including the keypad keys for copy, cut, paste and undo
* The virtual cursor, which moves freely past the ends of lines, below the end of the file and into tab space
* Any number of buffers, with a buffer list (Alt+B)
* Tiled windows: split, resize, delete and zoom them, with or without borders
* Inclusive, non-inclusive, line and column blocks, and a scrap to copy, cut and paste them with
* Indenting and outdenting a marked block
* Search and translate, forward and backward, with BRIEF's regular expressions; both stay inside a marked block if there is one
* Undo and redo, of cursor moves and marks too
* Reformatting paragraphs to a right margin, also in comments and Markdown
* Ten bookmarks
* Go to line, go to routine (Ctrl+G), and go to the matching bracket (Alt+Left and Alt+Right)
* Remembering and playing back keystrokes, and repeating a command (Ctrl+R)
* Insert and overstrike mode, automatic indentation, and tabs or spaces
* Read-only buffers and backup files
* A shell in the folder of the current file (Alt+Z), and running a command into a new buffer (F10 `run`)
* A small set of commands by name (F10)

These features of BRIEF v3.1 are not supported:

* The macro language, and macro files (F9)
* Saving keystroke macros to files, and loading them
* Compiling from the editor (Alt+F10), and going through the compiler's errors
* Language templates
* Word wrap while typing
* Printing (Alt+P)
* Extending a marked block by searching (a search stays inside the block), and the restore command
* The mouse

Blite also has features of its own:

* Syntax coloring for more than 120 languages and file types, with nano's syntax files or your own (see the complete list below)
* Color themes in 16 or 256 colors, and a vertical ruler
* UTF-8, with double-width and combining characters; LF, CRLF and CR line endings are kept as they are
* Projects, with their own settings and a session that brings back the buffers, windows and bookmarks
* Reloading files that other programs have changed
* Recovery files: unsaved changes survive the terminal being closed or the system shutting down, crashes and power cuts
* Copying to and pasting from the system's clipboard
* Highlighting the line with the cursor
* Showing tabs (if you want) and trailing whitespace, and removing it when saving if you want that
* Wildcards in file names, such as `src/**/*.c`

Blite colors these languages and file types. If more than one source has a language, the first one in this table is used:

| Source | Languages and file types |
| :-- | :-- |
| **Blite's own** | C and C++, C#, Go, HTML, JSON, Makefile, Markdown, PHP, PowerShell, Python, shell scripts, TypeScript, Windows batch files, XML (with .csproj and .xaml) |
| **GNU nano** 9.4 | Ada, Assembly, Autoconf, AWK, ChangeLog, CMake, CSS, email, Fortran, Groff, Guile (Scheme), Haskell, Java, JavaScript, Lua, man pages, nano help, nanorc, nftables, Objective-C, OCaml, patch and diff files, Perl, PO (translations), POV-Ray, RPM spec, Ruby, Rust, sources.list (apt), SQL, Tcl, TeX, Texinfo, YAML |
| **[Galen Guyer's collection](https://github.com/galenguyer/nano-syntax-highlighting)** | Apache, AsciiDoc, Beancount, BibTeX, Brainfuck, Brewfile, C shell, Clojure, CoffeeScript, .conf files, Conky, Creole, CSV, Cython, D, Dockerfile, DOT (Graphviz), Ebuild (Gentoo), Elixir, .env, /etc/hosts, Expect*, F#, Fish, GDScript (Godot), Gemini, Genie, Git commit messages, Git configuration, Git rebase lists, GLSL, Gophermap, Groovy (Gradle), Haml, HCL (Terraform), i3, iCalendar, INI, .inputrc, Jade, jrnl, JSX, Julia, Keymap, Kickstart, Kotlin, Ledger, Lisp (with Emacs Lisp), M3U playlists, MoonScript, MPD configuration, Mutt*, Nginx, Nmap, PEG, Perl 6, pkg-config, PKGBUILD, Portage (Gentoo), Privoxy, Prolog, .properties files, Pug, Puppet, Rego (Open Policy Agent), reStructuredText, Salt*, Sass and Less, Scala, sed, Seed7, Sieve, Solidity, SPARQL, SubRip subtitles, SVN commit messages, Swift, Systemd, TOML, TSX, Vala, Verilog, VHDL, Vim, Vue, X11-Basic, Xresources, Yum repositories, Zeek, Zig, Zsh |

All of them are part of the executable. [LICENSE-SYNTAXES.md](LICENSE-SYNTAXES.md) has the notices of the authors of the last two
groups.

\* Chosen with F10, such as `syntax Salt`, because the file name is not enough (see [Syntax coloring](#syntax-coloring)).

Blite is written in C99. It needs no runtime and no libraries beyond the C library, and everything is in one executable of about
600 KB, syntax coloring for all the languages above included.

The home page of Blite is <https://github.com/archfrog/Blite>, where you also find new versions and can report problems.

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

## Running

    blite [options] [+line] [file ...]

    +N                     go to line N of the first file
    -h, --help             this help
    -n, --no-restore       don't restore or save the project's session
    -r, --readonly         open the files named here read-only
    -s, --new-session      make the current folder a project that keeps a session:
                           create .blite.cfg in it, unless it has one
    -v, --version          version

    --autosave N           after N seconds without a key, keep the changes of
                           modified buffers in recovery files (default 30;
                           off: never)
    --check-syntax         report syntax-file patterns that cannot be used
    --colors N             16 or 256 colors (default: from TERM; 256 on Windows)
    --ruler N              show a vertical ruler at column N (off: none)
    --syntax-folder DIR    use the .nanorc files in this folder and those below it
                           before the built-in syntaxes (off: none)
    --tab-width N          tab width (default 8: stops at 9, 17, 25 ...)
    --theme NAME           color theme: brief (white on blue, the default),
                           dark (nano's colors), light, or mono (the terminal's own)

    Each of these also has a --no- form, such as --no-auto-indent:
    --auto-indent          indent a new line as the one above (default on)
    --auto-reload          read files changed by other programs again (default on)
    --backups              keep the old version of a saved file as .bak (default off)
    --borders              borders on all sides of the windows (default on; off: titles)
    --clipboard            copy to and paste from the system's clipboard (default on)
    --highlight-line       highlight the line with the cursor (default on; needs
                           256 colors)
    --restore              restore and save the project's session (default on)
    --show-tabs            show tab characters as an arrow and dots (default off)
    --strip-empty-lines    remove empty lines at the end of the file when saving
                           (default on; diff and patch files keep theirs)
    --strip-trailing       remove trailing whitespace when saving (default off;
                           Markdown, diff and patch files keep theirs)
    --syntax-coloring      color the text by its syntax (default on)
    --use-tabs             insert tab characters, not spaces (default on)

    --                     ignore options from here on; file names may start with -

Only the options you are likely to type often have a short form. A value can follow a space or `=`: `--ruler 132` or
`--ruler=132`.  The old DOS-style options (`-t`, `-b`, `-T4` and so on) are gone since Blite 2.0.

Options can also be placed in the `BLITE_FLAGS` environment variable (`BFLAGS` before Blite 2.0), and settings in your global
`blite.cfg` and a project's `.blite.cfg` (see [Configuration files](#configuration-files)).  Press **Alt+H** in the editor for the
help, which is also the [manual](manual/README.md).

* **Linux:** any xterm-compatible terminal (GNOME Terminal, Konsole, xterm, kitty, Alacritty, Windows Terminal over ssh, the Linux
  console…). Alt must send ESC (the default almost everywhere; in xterm set `metaSendsEscape`).
* **Windows:** Windows 10 or later, in Windows Terminal or the classic console. Keys are read through the Win32 console API, so
  Alt, the keypad keys and AltGr characters (e.g. `@ { [ $` on a Danish keyboard) all work.

Files may be wildcard patterns: `*.cs`, `A*/*.cs`, `file?.txt`, `[a-c]*.md`, and `src/**/*.cs` for every folder below `src`. Quote
them on Linux if you want Blite rather than the shell to expand them (the result is the same); in CMD.EXE Blite always expands them
itself. Names starting with `.` only match patterns that start with `.`. Alt+E accepts wildcards too.

## Themes and colors

`--theme` picks one of three color themes (or mono):

| Theme | Look |
|:--|:--|
| `brief` (default) | Light gray text on BRIEF blue, white window titles, a cyan status line |
| `dark` | nano's default look: light gray on black, with reverse-video status line and selection |
| `light` | Dark text on white, as in most Linux desktop editors; nano's colors are darkened to suit |
| `mono` | The terminal's own text and background colors, with reverse video for the bars |

To make a theme your default, put `theme = dark` in the `[settings]` of your global `blite.cfg` (see [Configuration
files](#configuration-files)).  **F10** `theme dark` switches theme while editing, and `theme` alone shows the current one.

**256 colors.** Each theme has a 256-color version and a 16-color version. The 256-color themes use the fixed part of the xterm
palette, so they look the same in every terminal regardless of its color settings, and syntax colors that would be hard to read on
the theme's background are automatically lightened (on dark themes) or darkened (on the light theme). nano's named shades
(`orange`, `pink`, `lagoon`, `sky` …) and `#rgb` colors get their real colors instead of the nearest of the basic 16.

Blite picks the color depth like this:

* **Windows:** always 256 colors (both the classic console and Windows Terminal support them on Windows 10 and later).
* **Linux:** 256 colors if `TERM` contains `256color` (e.g. `xterm-256color`, `tmux-256color`) or `COLORTERM` is
  `truecolor`/`24bit`; otherwise 16. The Linux text console (`TERM=linux`) has only 16.
* `--colors 16` or `--colors 256` overrides the guess, and **F10** `colors 256` changes it while editing.

**Over SSH** the colors are produced by the terminal on your own computer; the server only sends escape sequences. ssh forward your
terminal's `TERM`, so it works automatically from Windows Terminal, GNOME Terminal, macOS Terminal and others that report
`xterm-256color`. PuTTY reports plain `xterm` unless you change *Connection → Data → Terminal-type string* to `xterm-256color`;
alternatively put `colors = 256` in your global `blite.cfg` on the server. Inside tmux or screen, make sure their `TERM` is a
`256color` variant.

## Ruler

`--ruler N` draws a vertical ruler at column N, as nano's guide stripe does, so you can see where to break long lines: with
`--ruler 132`, text in column 132 or beyond is past the ruler.  The ruler column gets a background of its own in each theme
(reverse video in mono), and in 256 colors the text in it keeps its syntax colors.  A marked block and the search highlight are
drawn over it.  Put `ruler = 132` in the `[settings]` of your global `blite.cfg` (or a project's `.blite.cfg`) to always have it,
and use **F10** `ruler 132`, `ruler off` or `ruler` (shows the current column) while editing.

`--show-tabs` shows every tab character as an arrow, and dots up to the next tab stop: `→·······`. This is only on the screen: the
text, the cursor and copying work as without it. They have a dim color in each theme, except in a marked block, a search match and
tabs at the end of a line. Spaces are not shown. Put `show_tabs = yes` in the `[settings]` of your global `blite.cfg` to always
have it, and use **F10** `show_tabs on` or `show_tabs off` while editing.

The line with the cursor has a slightly different background, in the current window only. The text keeps its syntax colors, and a
marked block, search matches and trailing spaces keep theirs. It needs 256 colors and a theme other than `mono`; otherwise nothing
is highlighted. It is on by default: `--no-highlight-line`, or `highlight_line = no` in the `[settings]` of your global
`blite.cfg`, turns it off, as does **F10** `highlight_line off` while editing.

## Configuration files

Blite reads two files, both plain text with `[section]` lines and `key = value` lines (`#` and `;` start
comments, on a line of their own or after a value).  Blite never creates them on its own, and without them it simply uses its
defaults.

* **The global file**, `~/.config/blite/blite.cfg` (on Windows `%USERPROFILE%\.config\blite\blite.cfg`; on Linux
  `$XDG_CONFIG_HOME/blite/blite.cfg` if that is set), holds your own settings.  Blite only reads it.
* **A project file**, `.blite.cfg`, makes a folder a project: start `blite -s` (`--new-session`) in the project's top folder to
  create it, or create an empty one yourself.  One that is there is kept as it is.  Blite looks for it in the folder you start it
  in and then in each folder above, and uses the first one it finds, so the project is the same anywhere in it.  It can override
  your settings for the project, and Blite keeps the project's session in it.

Blite writes the files it writes with LF line ends only; it reads files with CRLF too.

### Settings

A `[settings]` section sets options. They are applied in this order, each overriding the ones before: `BLITE_FLAGS`, the global
file, the project file, and last the options on the command line. The settings have the names of the long options, with `_`
instead of `-`; the names with `-` from Blite 2.0 still work. `on` and `off` mean the same as `yes` and `no`.

    [settings]
    tab_width = 4
    use_tabs = no            # insert spaces instead of tab characters
    auto_indent = yes        # indent a new line as the one above
    backups = yes            # .bak files (off by default)
    auto_reload = yes        # read files changed by other programs again
    clipboard = yes          # copy to and paste from the system's clipboard
    strip_trailing = yes     # remove trailing whitespace when saving
    strip_empty_lines = yes  # remove empty lines at the end of the file when saving
    show_tabs = yes          # tab characters as an arrow and dots
    highlight_line = yes     # a background of its own for the line with the cursor
    syntax_coloring = yes
    borders = yes            # on all sides of the windows; no: only the titles
    restore_session = yes    # no: neither restore nor save the project's session (--no-restore)
    ruler = 132              # off for none
    autosave = 30            # seconds without a key before changes go to recovery files; off for never
    theme = dark
    colors = 256

Leave out what you don't want to change.  An unknown setting or a bad value is reported on the status line when Blite starts, named
by the file it is in, and the other settings still apply.  Settings are read when Blite starts.

### Files to open at every start

A `[startup]` section in the global `blite.cfg` names files that Blite opens every time it starts, whatever else it opens: say a
to-do list you always want at hand.

    [startup]
    open = "~/notes/TODO.md"
    open = "~/notes/*.md"

They are opened after the session's buffers and the files on the command line, and the window shows them only when there is
nothing else to show.  `~` is your home folder (`%USERPROFILE%` on Windows), and paths use `/` on Windows too; a path must start
with `~` or be a full path.  Wildcards work as on the command line.  A file that does not exist is reported rather than created.
`[startup]` is read only from the global file.

### Paths in the files

Paths in Blite's configuration files always use `/`, on Windows too, and `~` for your home folder.  The session stores paths
relative to the project folder.

### Sessions

When you exit, Blite writes the session into `.blite.cfg`.  It records the open buffers and which one was current, the windows (how
they are split and sized, which file each shows and where, and whether one is zoomed) and the bookmarks.  A buffer you delete is
forgotten, and opens at the top the next time.  Only files inside the project folder and its subfolders are recorded, and Blite
ignores any path in the file that leads outside them, so a project file that came with someone else's project cannot open your
other files.  Start `blite` anywhere in the project to get it all back.  Files you name on the command line are added to the
session's buffers, and the first one is shown in the current window; `+N` sets its line.  Paths are stored relative to the project
folder, so a project can be moved. `-n` (`--no-restore`), or `restore_session = no` in a `[settings]` section, neither reads nor
writes the session (the project settings still apply).  If you delete `.blite.cfg`, Blite does not create it again.

The session is one section per item:

    [session]
    version = 2
    current = "src/main.c"

    [buffer]
    path = "src/main.c"
    line = 120
    column = 5
    top = 101
    read-only = true
    wrap = ruler

`read-only` is there only for a read-only buffer: `true` when you made it so (`--readonly` or F10 `read_only on`), `disk` when the
file itself could not be written. A `disk` buffer can be changed again once its file can. `wrap` is there only when typing wraps
the buffer's lines (F10 `wrap`): `ruler` when they end before the ruler, or the column they end at.

Paths are always quoted (`\"`, `\\`, `\t`, `\n`, `\r` and `\xHH` escape what needs it), so any file name works, and lines and
columns count from 1 as on the status line.  A damaged section is skipped on its own, and a damaged window layout gives one window.
At exit Blite rewrites only the session's sections (`[session]`, `[buffer]`, `[split]`, `[window]` and `[bookmark]`),
reading the file again first: `[settings]` and every other section, and the comments before the first section, are kept as the file
holds them then, so changes you made to them while Blite ran are not lost.  They move ahead of the session.  Comments inside the
session's sections are not kept.  Blite writes a new file and then replaces the old one with it, so a failed save (a full disk, a
read-only folder) leaves the old file as it was and is reported when Blite exits.  A `.blite.cfg` Blite cannot read is reported at
start, and neither its settings nor its session are used; Blite never writes it.  The `.blite-session` files of Blite 1.6 and
earlier are not read, and Blite leaves them alone.

## Go to routine (Ctrl+G)

Ctrl+G lists the routines of the current buffer (functions, methods, constructors, classes; headings in Markdown; labels in batch
files; targets in Makefiles), with the routine containing the cursor selected. Enter jumps to it; typing a letter selects the next
routine whose name starts with it. Lines inside block comments and multi-line strings are skipped, using the syntax coloring's view
of the file.

Each built-in language has its own patterns. Languages from nano's syntax files use general patterns that recognize `def`,
`function`, `func`, `fn`, `sub`, `proc`, `class` and similar keywords, and C-style declarations (Java, JavaScript, Rust, Lua, Perl
...). You can add patterns for any language in your own `.nanorc` files with a BRIEF Lite extension:

    routine "^[[:blank:]]*(?:public[[:blank:]]+)?function[[:blank:]]+(?P<name>[[:word:]]+)"
    extendsyntax rust routine "^[[:blank:]]*macro_rules![[:blank:]]+(?P<name>[[:word:]]+)"

The group named `name` is the routine's name. Patterns added with `extendsyntax` are used in addition to the language's own (or the
general) ones.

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
    make style       # every if/else/loop body on its own lines, in braces
    make generate    # after changing a .nanorc file or manual/: embeds them in the source code

`tests/README.md` describes the tests, including a check of the regex engine against 161,000 results from .NET's regex engine.
GitHub Actions builds all four targets and runs the tests on every push; pushing a tag such as `v1.6.1` builds the release
archives and puts them in a draft release on GitHub, to be tried and then published by hand.

## History

I, Mikael Egevig, designed Blite, and Claude Opus 5.5, an AI model made by Anthropic, wrote it. I decide how Blite behaves, set the
rules for the code, and test it on real machines. I sometimes edit the documentation, but I haven't written a single line of the
code: I wanted to see what today's AI can and cannot do. I scorned AI for a long time, because I had only tried weaker models. If
you feel the same way, try a capable one before you decide.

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
for an OOP C99 project with 29 test suites, 161,000 regex tests, sanitizer runs, and GitHub CI on Linux and Windows (x64 and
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
| `dialogs/` | `prompter`, `popup_list`, `completion_list`, `completion_popup`, `file_name_completer`, `help_browser` (Alt+H), `help_viewer` |
| `help/` | The manual as the help shows it: `manual` (the pages of `manual/`, embedded in `manual_files.c` by `tools/gen_manual.py`), `markdown_page` and `markdown_inline` (GitHub Markdown), `styled_text`, `help_layout` (lines at a width) |
| `navigation/` | `routine_finder`, `routine`, `routine_list_coloring` |
| `sessions/` | `session` (the session in the project file `.blite.cfg`), `session_entry`, `session_layout_node` (the remembered window tree), `session_bookmark`, `recovery_store` (recovery files) and `recovered_text` |
| `input/` | `input_queue`, `keystroke_recorder` |
| `terminals/` | `terminal` (the interface) and key events; `unix/` (termios, poll, escape-sequence parser) and `windows/` (console API, key decoding) |
| `characters/` | Unicode categories, case mapping and display widths (`unicode_tables.c` is generated by `tools/gen_unicode.py`) |
| `foundation/` | `string_builder`, `rune`, `rune_list`, `int_list`, `pointer_list`, `string_list`, `string_map`, `line_list`, `utf8`, `memory` |
| `platform/` | `file_system`, `process`, `helper_program`, `clipboard`, `file_watcher`, `clock`, `arguments` (POSIX and Windows) |

Conventions: C99, `-Wall -Wextra -pedantic` with no warnings, no global state outside the editor, and every `if`/`else`/loop body
on its own lines in braces. `tools/gen_builtin.py` turns the `.nanorc` files into C.

## What works like BRIEF

* **Virtual cursor.** The cursor moves freely past the end of a line and into tab space. Up and down keep the column. Typing in
  virtual space fills the gap with tabs and spaces (or spaces only with `--no-use-tabs`). In virtual space the cursor stops
  blinking (see Cursor below). Down also goes on below the end of the file, and PgDn a page below it. The lines there are empty,
  and the file only changes when you type, press Tab or paste there: then the empty lines up to the cursor are added too. Enter
  only moves down there, and the keys that delete do nothing.
* **Buffers.** You can load any number of files. Alt+E edits a file (Tab completes the name), Alt+B opens the buffer list, Alt+N /
  Alt+Minus switch buffers, Ctrl+Minus deletes a buffer, Alt+R reads a file in and Alt+O renames the output file. Each buffer
  remembers its last position. D in the buffer list deletes the selected buffer, also one that is shown: the next buffer in the
  list takes its place, so holding D down deletes one after the other, stopping to ask about modified ones. Deleting the last
  buffer leaves an empty one without a file.
* **Windows.** F3+arrow splits the current window toward the arrow. Any window can be split again, either way, as often as you
  like. F1+arrow changes window, as in BRIEF; Shift+arrow does it too, which is Blite's own. F2+arrow picks an edge, the arrows
  move it and Enter finishes. F4+arrow deletes the window across that edge. Alt+F2 or Ctrl+Z zooms, and Alt+F1 turns
  the borders around the windows off and on; the titles stay.
* **Blocks.** Alt+M (inclusive), Alt+A (non-inclusive), Alt+L (line) and Alt+C (column) marks; Esc, or the same key again, removes
  the mark. Keypad +, Keypad − and Ins copy, cut and paste, and without a mark they act on the current line. Del deletes the
  block, Alt+W writes it to a file, Tab and Shift+Tab indent and outdent it. In a column block, Space moves its text one column to
  the right, on all its lines. After pasting columns, the cursor is below them, so that you can paste them again into the next
  lines (or with Ctrl+R), also below the end of the file.
* **Search and translate** use BRIEF regular expressions: `? * @ + | < % > $ { } [ ] [~ ] \c \t \n \xHH`. Matching is minimal, as
  in BRIEF, and `\0`–`\9` in the replacement refer to the `{ }` groups. Translate asks `Change [Yes|No|Global|One]?` for each
  match. If a block is marked, search and translate stay inside it; without a mark they use the whole buffer. The first search or
  translate locks the block: it stays the same when the cursor moves, so you can search it again, also after a mistake. Press Esc
  to remove it. Ctrl+F5 toggles case sensitivity and Ctrl+F6 toggles regular expressions.
* **Undo and redo.** Alt+U or Keypad \* takes back typing word by word, every other change, every cursor move (also PgDn, Go to
  line and searches), and setting or removing a mark. So you can look at another place in the file and undo your way back. The
  latest moves are undone one at a time, older ones five at a time. Ctrl+U redoes what was undone, also after moving the cursor;
  only a change to the text throws it away. Each buffer has its own steps.
* **Other keys:** bookmarks (Alt+0–9, Alt+J), Ctrl+R repeat, F7/Shift+F7/F8 keystroke remember and playback, Alt+Q quote, Alt+I
  insert/overstrike, Home Home Home / End End End, and Alt+Z for a shell in the folder of the current file (type `exit` to return).
  The shell is `$SHELL` on Linux; on Windows it is the one Blite was started from, such as PowerShell, or else CMD.EXE.
* **Words.** Ctrl+Left and Ctrl+Right stop at every word (letters, digits and `_`) and at every run of punctuation, such as `->`,
  `]++;` or `----`, as BRIEF does in C files. On the last word of the file, Ctrl+Right stays. Ctrl+Backspace and Alt+Backspace
  delete to the same stops.
* **Brackets.** On an opening bracket, `(`, `[` or `{`, Alt+Right goes to the one that closes it, and on a closing bracket
  Alt+Left goes back to the one that opens it. Elsewhere they go to the brackets of the pair the cursor is in, such as the
  `{` and `}` of a block. Brackets in strings (`"..."`) and character literals (`'('`) don't count, those in comments do, and one
  without a partner is passed over.
* **The clipboard.** What you copy (Keypad +) or cut (Keypad -) also goes to the system's clipboard, and Ins pastes what was
  copied last, in Blite or in another program. Blocks copied in the same Blite are pasted as what they were: characters, lines or
  columns. On Linux this needs `wl-clipboard` or `xclip` (see [Installation](#installation)). `--no-clipboard`, or `clipboard =
  no` in a `[settings]` section, keeps Blite's scrap to itself.
* **Completion.** Tab completes file names (Alt+E and the other questions about files) as far as all matching names agree. When it
  can't get any further, it opens a list: the arrow keys (or Tab and Shift+Tab) select, typing more of the name shortens the list,
  Enter chooses, and Esc goes back to what you had typed. For files it is a navigator, as a panel of Midnight Commander: Enter or
  Right on a folder shows what is in it, and `../` at the top, or Backspace or Left with no letters typed, goes to the folder
  above, with the one you came from selected, up to the root. A folder with nothing in it says so; Enter there puts the folder into
  the answer. Choosing a file in Alt+E or Alt+R opens or reads it at once; in the questions that write a file (Alt+O, Alt+W), the
  name only goes into the answer, for you to confirm with Enter. At the F10 question, Tab does the same for the commands and for
  what can follow them, such as the themes after `theme`. F10 and then Tab lists all commands with what they do.
* **Answer history.** At a question, Up brings back the earlier answers to that kind of question, the newest first, and Down goes
  forward again; past the newest one, the answer is empty. File names (Alt+E, Alt+R, Alt+W, Alt+O), search patterns (searching and
  translating share them), replacements, line numbers, F10 commands, tab stops and bookmarks each have their own list. It lasts
  while Blite runs.
* **F10** runs a small set of commands: `tabs`, `use_tab_char`, `show_tabs`, `highlight_line`, `autoindent`, `auto_reload`,
  `backups`, `toupper`, `tolower`, `sort`, `reform`, `wrap`, `run`, `strip_trailing`, `strip_empty_lines`, `swap_anchor`,
  `goto_line`, `edit_file`, `cd`, `del`, `crlf`, `line_ending`, `read_only`, `write_buffer`, `exit`, plus `syntax`, `theme`,
  `colors` and `ruler`.
* **Sorting.** **F10** `sort` sorts the marked lines, or the whole buffer if nothing is marked. With a column block it sorts the
  whole lines by the text in the marked columns, so a table can be sorted by any of its columns. `sort nocase` ignores case and
  `sort reverse` sorts backwards; they can be combined. The order is that of the Unicode characters: capital letters come before
  small ones, and letters such as æ, ø and å after z, which is not the alphabetical order of every language. Equal lines keep
  their order.
* **Reformatting paragraphs.** **F10** `reform` breaks the lines of the marked paragraphs, or of the paragraph with the cursor if
  nothing is marked, so that they fit. They end before the ruler if there is one, else at column 70, as in BRIEF; `reform 100` uses
  column 100. The first line of a paragraph keeps its indentation and the other lines get that of the second one, so list items
  stay as they are. Comment signs (`//`, `#`, ` * ` and others) and the `>` of quotations are put at the start of every line.
  Tables, code between fences and, in Markdown, headings, HTML and indented code are left alone. Blite does not know what is code
  in a program: if you mark it, its lines are joined too (Alt+U takes it back). Text without spaces between the words, such as
  Chinese, is not broken.
* **Running a command.** **F10** `run` followed by a command, such as `run make` or `run diff -r old new`, runs it with the
  system's shell (`/bin/sh`, or `cmd.exe` on Windows) in Blite's current folder (F10 `cd` shows it). Blite steps aside as for
  Alt+Z, so you see the output as it comes, and Ctrl+C stops the command, not Blite. Then Blite comes back with what the command
  wrote, standard error too, in a buffer without a file, called "(run: make)" in its title and in the buffer list, and the
  status line gives its exit status. The buffer is read-only, so that a stray key doesn't change the output, and the next `run`
  puts its output in the same buffer; F10 `read_only off` makes it writable, and keeps it. A command that writes nothing gives no
  buffer. Open files that the command changes are read again. On Windows,
  `cmd.exe` cannot run in a network folder (`\\server\share`): use a drive letter for the share.
* **Wrapping while typing.** **F10** `wrap` toggles it for the current buffer: when a word you type makes the line too wide, the
  paragraph is reformatted as `reform` does it, and you go on typing on the next line. The lines end before the ruler, also when
  you move the ruler later, or at column 70 without one; `wrap 60` makes them end at column 60, and `wrap on` and `wrap off` say
  what you want. Each buffer has its own, kept in the session. As with `reform`, Blite does not know what is code: in a program,
  a line of code that you make too wide is broken too, so wrapping is meant for text, comments and Markdown.

## Syntax coloring

Files are colored according to nano-style syntax definitions (`.nanorc`).

* **Built in** (identical on Windows and Linux): C#, PHP, C/C++, Go, TypeScript, Python, shell, Makefile, Markdown, JSON, XML/HTML
  (including .csproj, .xaml, .config), Windows batch files and PowerShell. These use white keywords, green types, yellow strings,
  magenta numbers, cyan comments and red preprocessor lines and attributes (shown in each theme's own shades). C# and TypeScript
  have three colors of keywords: white for statements (`if`, `return`), light blue for declarations (`public`, `static`, `const`)
  and golden brown for operators and queries (`new`, `is`, `from`, `where`). In C#, PHP, C/C++, Go, TypeScript, Python and
  PowerShell, `//` or `#` inside a string is not mistaken for a comment.
* **PHP** covers PHP 8: attributes (`#[...]`), `match`, enums, readonly, named arguments, heredoc/nowdoc strings, `//`, `#` and
  `/* */` comments, and variables in their own color. Ctrl+G lists classes, interfaces, traits, enums, functions and methods.
* **GNU nano's syntaxes** (about 40 more languages: Java, JavaScript, Rust, Ruby, Perl, Lua, SQL, CSS, YAML, TeX …).
* **More languages** from a larger collection: AsciiDoc, Clojure, CSV, D, Dockerfile, Elixir, F#, Fish, GLSL, Groovy/Gradle,
  HCL/Terraform, INI, Julia, Kotlin, Lisp, nginx, PKGBUILD, Prolog, Puppet, reStructuredText, Sass, Scala, Solidity, Swift,
  systemd, TOML, Vala, Verilog, VHDL, Vim, Zig, Git commit messages and many others. They are only used for files that the
  syntaxes above don't know. A few share their file name ending with another language, or have none, and must be chosen with F10:
  `syntax Salt`, `syntax EXPECT` and `syntax Mutt`.
* **No files needed:** all of these are part of the executable. An installed nano's own files are only used if you ask for them,
  as below.
* **A newer set of syntax files:** `--syntax-folder DIR`, or `syntax_folder = DIR` in the `[settings]` of your global `blite.cfg`,
  reads all `.nanorc` files in a folder and the folders below it, such as the `syntax` folder of a newer nano (`/usr/share/nano`
  on Linux) or a whole collection. They replace the built-in syntaxes of the same name and come before the others, so the colors
  can be kept up to date without a new Blite. Go to routine keeps working. As in nano, the last syntax in the folder that fits a
  file is used. `blite --check-syntax --syntax-folder DIR` tells how many syntaxes the folder has, which built-in ones they
  replace, and whether Blite can use them all.
* **Your own files:** files in `~/.config/blite/syntax/*.nanorc` (on Windows `%USERPROFILE%\.config\blite\syntax`, and also a
  `syntax` folder next to `blite.exe` or `%APPDATA%\blite\syntax`, where Blite 1.6 looked), take priority over everything else. To
  replace a built-in definition, give your file the same syntax name (e.g. `syntax csharp "\.cs$"`). `extendsyntax` is supported
  too.

The language is chosen by file name, or by the first line (e.g. `#!/bin/sh`). Alt+F shows which syntax is active. **F10** `syntax
off`, `syntax on` or `syntax NAME` (e.g. `syntax csharp`) switches it for the current buffer, and `--no-syntax-coloring` starts
with coloring off.

The colors nano's files ask for are adjusted to the theme so they stay readable (see Themes and colors above).

## Files and Unicode

Files are read as UTF-8, including combining marks, and double-width CJK and emoji are laid out correctly. A file that is not valid
UTF-8 is treated as Latin-1 and written back byte for byte. Line endings (LF, CRLF or CR), a UTF-8 BOM and a missing final newline
are all preserved. A file is read as CR only if it has no LF at all.

Spaces and tabs at the ends of lines are always shown on a green background, also with syntax coloring off. With `--strip-trailing`
or `strip_trailing = yes` (F10 `strip_trailing on|off` while Blite runs), saving removes them, except in Markdown files (where two
trailing spaces are a line break) and diff or patch files (where an unchanged empty line is a single space). Undo (Alt+U) brings
them back into the buffer.

Saving never leaves half a file. Blite writes the text to a new file in the same folder, flushes it to the disk, and then puts it
in the old file's place in one step, so that a full disk, a power cut or a crash leaves either the old file or the new one. The
file keeps its permissions, owner and extended attributes (on Windows its attributes and security), and a link to it stays a link.
A file with several names (hard links), or in a folder where Blite may not create files, is written in place instead, as most
editors do then. On a network share, Windows may not tell Blite that a file has several names: only the name you save then gets the
new text, and the others keep the old one. With `--backups` (`backups = yes`; off by default), the first save of a session also
keeps the old file as `foo.c.bak`, next to it. While Blite runs, F10 `backups on|off` changes the setting and Ctrl+W toggles it.

**Recovery files.** When Blite is stopped from outside, with changes that are not saved, it keeps them in recovery files: when its
terminal window is closed, an ssh connection drops, the system shuts down (SIGHUP or SIGTERM on Linux), or its console window is
closed on Windows. It also writes them after 30 seconds without a key, which covers crashes and power cuts too, as BRIEF's autosave
did; `--autosave N` (or `autosave = N`) sets another time, and `off` turns it off. The file itself is never touched: you still save
it yourself.

Recovery files are kept in a private folder: `~/.local/state/blite/recovery` on Linux (`$XDG_STATE_HOME/blite/recovery` if that is
set), `%LOCALAPPDATA%\Blite\recovery` on Windows. When Blite opens a file that has one, left by a Blite that is no longer running,
it asks: `TEST.md has unsaved changes from 2026-12-21 00:31. Restore them [ynd]?` y puts the changes into the buffer (Alt+U takes
them out again), n asks again next time, and d deletes them. Text of buffers without a file is offered when Blite starts. A
recovery file is deleted when its buffer is saved, when you delete the buffer, and when you exit Blite yourself, also if you chose
not to save.

Saving also removes empty lines at the end of the file, except in diff and patch files. The last line keeps its line ending. Lines
with only spaces and tabs count as empty if `strip_trailing` is on too. Undo brings these back as well. This is on by default:
`--no-strip-empty-lines`, `strip_empty_lines = no` or F10 `strip_empty_lines off` turns it off.

When another program changes a file that is open in Blite, Blite reads it again at once, and the cursor stays on its text. A buffer
you have changed yourself is not touched: Blite tells you on the status line, and asks whether to reload it when you come back to
Blite's window or from the Alt+Z shell, or save it. Alt+U takes any reload back. A file that has been deleted is reported, and its
buffer keeps the text. `--no-auto-reload`, `auto_reload = no` in a `[settings]` section, or F10 `auto_reload off` turns this off.
Blite cannot be told of changes on some network drives, nor under WSL of files on the Windows drives (`/mnt/c`). It looks at those
when you come back to its window, if the terminal reports that: most do, but tmux only with `set -g focus-events on`, and the Linux
console not at all.

Each window has a border on all sides, shared with its neighbors, and the current window's is a double line.  Alt+F1 turns the
borders off and on; without them there are only the titles and a line between side-by-side windows, which leaves two more columns
and one more row for text and makes it easier to copy text with the terminal's mouse.  `--no-borders`, or `borders = no` in a
`[settings]` section, starts without them.

Each window's top border shows the full path of its file, followed by `*` when the buffer is modified: `/home/me/TEST.md*`. A
buffer without a file shows no path. A path too long for the window keeps its first folder and as many of the last ones as fit,
with `…` for the rest: `/home/…/src/main.c`.

The status line shows messages on the left and these fields on the right: `Ovr` in overstrike mode, `Rec` or `Paused` while
recording keystrokes, the syntax that colors the file (such as `Markdown`; nothing for plain text), the encoding (`UTF-8`, `UTF-8
BOM` or `Latin-1`), the line endings (`LF`, `CRLF` or `CR`), `RO` or `RW`, the size of the marked block if there is one, and the
cursor's position, `Line` and `Char`. F10 `line_ending lf`, `line_ending crlf` or `line_ending cr` changes the line endings of the
current buffer (`crlf on` and `crlf off` also work).

**Read-only buffers** show `RO` on the status line, the others `RW`. Nothing changes a read-only buffer or saves it; you can still
move, search, mark and copy, and write a marked block to a file. `--readonly` opens the files named on the command line read-only
(not the session's buffers), and a file you may not write opens read-only by itself. F10 `read_only off` makes the current buffer
writable and `read_only on` makes it read-only; a modified buffer must be saved first.

While a block is marked, `Size` is its number of characters, a line ending counting as one (`Size: 240`), and for an Alt+C block
lines x characters (`Size: 5 x 12`).

## Cursor

The insert cursor is a thick DOS-style underline and the overstrike cursor a full block, as in BRIEF. Both are bright white. They
blink over the text and stop blinking in virtual space (past the end of a line, inside a tab and below the end of the file), so
that you see where typing would first add spaces or lines.

* **Windows console (conhost / CMD.EXE windows):** the height is set through the console API: 25% of the cell in insert mode, 100%
  in overstrike. Blinking is turned on and off with an escape sequence.
* **Linux console (Ubuntu Server without a desktop):** the console's own cursor sizes are used: lower third in insert mode, a full
  block in overstrike. Its cursor always blinks, so in virtual space the cell around it is light gray instead.
* **Terminal emulators (ssh from another machine, Windows Terminal, GNOME Terminal…):** the editor can only ask for "underline" or
  "block", blinking or steady. The terminal decides how thick the underline is, and most draw it thin. A terminal set never to
  blink its cursor shows no difference in virtual space.

## Terminal notes

* **Keypad + − \*** need a terminal that sends them differently from the main keyboard's + − \*. `blite` turns on both keypad
  application mode and the kitty keyboard protocol (which Alacritty needs), so most do; some send plain characters while Num Lock
  is on, and COSMIC Terminal never sends them. Under WSL2 they always type + − \*, as WSL2 doesn't pass these keys on to Linux
  programs; Blite cannot change that. When yours doesn't send them, use Ctrl+Ins (copy), Shift+Del (cut) and Shift+Ins (paste).
* **Ctrl+Enter** needs a terminal that reports it. Most do, using xterm's modifyOtherKeys mode, which `blite` turns on. Ctrl+J also
  works.
* **Arrow and function keys** reach the editor as short Esc sequences. Over ssh the editor waits up to 250 ms for the rest of a
  sequence (60 ms locally) before it treats Esc as a key press. On a slow link you can set `BLITE_ESCDELAY` to a value in
  milliseconds.
* **Ctrl+Backspace** is recognized wherever the terminal sends ^H for it. Alt+Backspace works everywhere.

## License

Blite is free software: you can redistribute it and/or modify it under the terms of the **GNU General Public License** as
published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is
distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; see `LICENSE` for the details.

    Copyright (C) 2026 Mikael Egevig

The executable holds syntax files by others, under the same license (see below). [LICENSE-SYNTAXES.md](LICENSE-SYNTAXES.md) has
their authors and notices; keep it and `LICENSE` with the executable when you pass it on. Before version 2.0 Blite was under the
BSD 3-Clause License.

## Credits

Blite was designed by Mikael Egevig and written by Claude Opus 5.5, an AI model made by Anthropic, in stages: first in Go, then
in C#, and finally in C99.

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
