# The screen
## Themes and colors
`--theme` picks one of four color themes:

| Theme | Look |
| :-- | :-- |
| `brief` (default) | Light gray text on BRIEF blue, white window titles, a cyan status line |
| `dark` | nano's default look: light gray on black, with reverse-video status line and selection |
| `light` | Dark text on white, as in most Linux desktop editors |
| `mono` | The terminal's own text and background colors, with reverse video for the bars |

Put `theme = dark` in the `[settings]` of your global `blite.cfg` to make it your default. F10 `theme dark` changes the theme while
editing, and `theme` alone shows the current one.

Each theme has a 256-color and a 16-color version. The 256-color themes use the fixed part of the xterm palette, so they look the
same in every terminal, and syntax colors that would be hard to read on the theme's background are lightened or darkened.

Blite uses 256 colors on Windows, and on Linux if `TERM` contains `256color` or `COLORTERM` is `truecolor` or `24bit`; else 16, as
on the Linux console. `--colors 16` or `--colors 256` overrides the guess, and F10 `colors 256` changes it while editing.

The 16-color themes can be read in every terminal, whatever its own palette for the 16 colors: they use only the colors that keep a
clear contrast with the theme's background under the common palettes, and so fewer colors than in 256. We strongly recommend 256
colors: the themes look as they are meant to, the same in every terminal. If Blite picks 16 colors in a terminal that has 256, set
its `TERM` to a `256color` one, or put `colors = 256` in your global `blite.cfg`.

Over ssh, the colors come from the terminal on your own computer. PuTTY reports plain `xterm` unless you set *Connection → Data →
Terminal-type string* to `xterm-256color`; or put `colors = 256` in the global `blite.cfg` on the server. Inside tmux or screen,
make sure their `TERM` is a `256color` one.

## Syntax coloring
Files are colored by nano-style syntax definitions (`.nanorc`), chosen by the file's name or its first line (such as `#!/bin/sh`).
The status line shows the syntax's name. All of these are part of the executable, so no files are needed; when more than one
source has a language, the first one here is used:

- **Blite's own:** C and C++, C#, Go, HTML, JSON, Makefile, Markdown, PHP, PowerShell, Python, shell scripts, TypeScript, Windows
  batch files, XML (with .csproj and .xaml).
- **GNU nano 9.4:** Ada, Assembly, Autoconf, AWK, ChangeLog, CMake, CSS, email, Fortran, Groff, Guile (Scheme), Haskell, Java,
  JavaScript, Lua, man pages, nano help, nanorc, nftables, Objective-C, OCaml, patch and diff files, Perl, PO (translations),
  POV-Ray, RPM spec, Ruby, Rust, sources.list (apt), SQL, Tcl, TeX, Texinfo, YAML.
- **Galen Guyer's collection** (<https://github.com/galenguyer/nano-syntax-highlighting>): Apache, AsciiDoc, Beancount, BibTeX,
  Brainfuck, Brewfile, C shell, Clojure, CoffeeScript, .conf files, Conky, Creole, CSV, Cython, D, Dockerfile, DOT (Graphviz),
  Ebuild (Gentoo), Elixir, .env, /etc/hosts, Expect, F#, Fish, GDScript (Godot), Gemini, Genie, Git commit messages, Git
  configuration, Git rebase lists, GLSL, Gophermap, Groovy (Gradle), Haml, HCL (Terraform), i3, iCalendar, INI, .inputrc, Jade,
  jrnl, JSX, Julia, Keymap, Kickstart, Kotlin, Ledger, Lisp (with Emacs Lisp), M3U playlists, MoonScript, MPD configuration, Mutt,
  Nginx, Nmap, PEG, Perl 6, pkg-config, PKGBUILD, Portage (Gentoo), Privoxy, Prolog, .properties files, Pug, Puppet, Rego (Open
  Policy Agent), reStructuredText, Salt, Sass and Less, Scala, sed, Seed7, Sieve, Solidity, SPARQL, SubRip subtitles, SVN commit
  messages, Swift, Systemd, TOML, TSX, Vala, Verilog, VHDL, Vim, Vue, X11-Basic, Xresources, Yum repositories, Zeek, Zig, Zsh.

F10 `syntax off`, `syntax on` or `syntax NAME` (such as `syntax csharp`) changes it for the current buffer; `syntax_coloring off`
and `syntax_coloring on` do as `syntax off` and `syntax on`, and `--no-syntax-coloring` starts with coloring off.

A few syntaxes share their file names with another, or have none, and are only used when chosen so: `syntax Salt`, `syntax EXPECT`
and `syntax Mutt`.

Your own `.nanorc` files in `~/.config/blite/syntax` (on Windows `%USERPROFILE%\.config\blite\syntax`, also a `syntax` folder next
to `blite.exe` or `%APPDATA%\blite\syntax`) come before everything else; one with the name of a built-in syntax replaces it, such
as `syntax csharp "\.cs$"`, and `extendsyntax` adds to one.

`--syntax-folder DIR`, or `syntax_folder = DIR` in the global `blite.cfg`, reads all `.nanorc` files in a folder and those below
it, such as the `syntax` folder of a newer nano (`/usr/share/nano` on Linux), before the built-in ones, so the colors can be kept
up to date without a new Blite. As in nano, the last syntax in the folder that fits a file is used. `blite --check-syntax
--syntax-folder DIR` tells how many syntaxes it has, which built-in ones they replace, and whether Blite can use them all.

A `routine` line adds patterns for Go to routine (Ctrl+G), used along with the language's own; the group named `name` is the
routine's name:

```
routine "^[[:blank:]]*(?:public[[:blank:]]+)?function[[:blank:]]+(?P<name>[[:word:]]+)"
extendsyntax rust routine "^[[:blank:]]*macro_rules![[:blank:]]+(?P<name>[[:word:]]+)"
```

## The ruler, tabs and the current line
`--ruler N` draws a vertical ruler at column N, so you can see where to break long lines: with `--ruler 132`, text in column 132 or
beyond is past it. F10 `ruler 132`, `ruler off` or `ruler` (shows the column) changes it while editing, and `ruler = 132` in
`[settings]` keeps it.

`reform` and `wrap` end the lines before the ruler.

`--show-tabs` (F10 `show_tabs`) shows every tab character as an arrow, and dots up to the next tab stop: `→·······`. This is only
on the screen. Spaces are never shown, so a dot always means a tab.

The line with the cursor has a slightly different background, in the current window only. It needs 256 colors and a theme other
than `mono`. `--no-highlight-line`, `highlight_line = no` or F10 `highlight_line off` turns it off.

Spaces and tabs at the ends of lines always have a green background.

## The cursor
The insert cursor is a thick underline and the overstrike cursor a full block, as in BRIEF. They blink over the text and stop
blinking in virtual space (past the end of a line, inside a tab and below the end of the file), so that you see where typing would
first add spaces or lines.

On the Linux console, whose cursor always blinks, the cell around it is light gray there instead. Most terminal emulators draw the
underline thin, and one set never to blink its cursor shows no difference in virtual space.

## The terminal
- **Linux:** any xterm-compatible terminal, also the Linux console. Alt must send Esc, as it does almost everywhere; in xterm set
  `metaSendsEscape`.
- **Windows:** Windows 10 or later, in Windows Terminal or the classic console. Alt, the keypad keys and AltGr characters all work,
  AltGr also as Ctrl with either Alt; but Windows Terminal keeps Ctrl+Alt+1 to 9 for switching tabs, so there AltGr itself types
  `@`, `{` and the others on those keys.
- **Keypad + − \*** need a terminal that sends them differently from the main keyboard's + − \*. Most do; some send plain
  characters while Num Lock is on, COSMIC Terminal never sends them, and under WSL2 they always type + − \*. Use Ctrl+Ins
  (copy), Shift+Del (cut) and Shift+Ins (paste) then, and Alt+U for undo.
- **Ctrl+Enter** needs a terminal that reports it. Most do; Ctrl+J also works.
- **Esc:** over ssh, Blite waits up to 250 ms for the rest of a key's sequence (60 ms locally) before it takes Esc as a key. On a
  slow link, set `BLITE_ESCDELAY` to a time in milliseconds.
- **Ctrl+Backspace** works where the terminal sends ^H for it. Alt+Backspace works everywhere.
