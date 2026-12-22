# The screen

## Themes and colors

`--theme` picks one of four color themes:

| Theme | Look |
| :-- | :-- |
| `brief` (default) | Light gray text on BRIEF blue, white window titles, a cyan status line |
| `dark` | nano's default look: light gray on black, with reverse-video status line and selection |
| `light` | Dark text on white, as in most Linux desktop editors |
| `mono` | The terminal's own text and background colors, with reverse video for the bars |

Put `theme = dark` in the `[settings]` of your global `blite.cfg` to make it your default. F10 `theme dark` changes the theme
while editing, and `theme` alone shows the current one.

Each theme has a 256-color and a 16-color version. The 256-color themes use the fixed part of the xterm palette, so they look the
same in every terminal, and syntax colors that would be hard to read on the theme's background are lightened or darkened. Blite
uses 256 colors on Windows, and on Linux if `TERM` contains `256color` or `COLORTERM` is `truecolor` or `24bit`; else 16, as on the
Linux console. `--colors 16` or `--colors 256` overrides the guess, and F10 `colors 256` changes it while editing.

Over ssh, the colors come from the terminal on your own computer. PuTTY reports plain `xterm` unless you set *Connection → Data →
Terminal-type string* to `xterm-256color`; or put `colors = 256` in the global `blite.cfg` on the server.

## Syntax coloring

Files are colored by nano-style syntax definitions (`.nanorc`), chosen by the file's name or its first line (such as `#!/bin/sh`).
The status line shows the syntax's name. Blite has about 150 of them built in: its own for C#, PHP, C/C++, Go, TypeScript, Python,
shell, Makefile, Markdown, JSON, XML/HTML, batch files and PowerShell, GNU nano's, and a larger collection for the rest. No files
are needed.

F10 `syntax off`, `syntax on` or `syntax NAME` (such as `syntax csharp`) changes it for the current buffer, and
`--no-syntax-coloring` starts with coloring off.

Your own `.nanorc` files in `~/.config/blite/syntax` (on Windows `%USERPROFILE%\.config\blite\syntax`) come before everything
else; one with the name of a built-in syntax replaces it, and `extendsyntax` adds to one. `--syntax-folder DIR`, or `syntax_folder
= DIR` in the global `blite.cfg`, reads all `.nanorc` files below a folder, such as those of a newer nano, before the built-in
ones. `blite --check-syntax` tells whether Blite can use them all.

A `routine` line adds patterns for Go to routine (Ctrl+G); the group named `name` is the routine's name:

    routine "^[[:blank:]]*(?:public[[:blank:]]+)?function[[:blank:]]+(?P<name>[[:word:]]+)"

## The ruler, tabs and the current line

`--ruler N` draws a vertical ruler at column N, so you can see where to break long lines: with `--ruler 132`, text in column 132 or
beyond is past it. F10 `ruler 132`, `ruler off` or `ruler` (shows the column) changes it while editing, and `ruler = 132` in
`[settings]` keeps it. `reform` and `wrap` end the lines before it.

`--show-tabs` (F10 `show_tabs`) shows every tab character as an arrow, and dots up to the next tab stop: `→·······`. This is only
on the screen. Spaces are never shown, so a dot always means a tab.

The line with the cursor has a slightly different background, in the current window only. It needs 256 colors and a theme other
than `mono`. `--no-highlight-line`, `highlight_line = no` or F10 `highlight_line off` turns it off.

Spaces and tabs at the ends of lines always have a green background.

## The cursor

The insert cursor is a thick underline and the overstrike cursor a full block, as in BRIEF. They blink over the text and stop
blinking in virtual space (past the end of a line, inside a tab and below the end of the file), so that you see where typing would
first add spaces or lines. On the Linux console, whose cursor always blinks, the cell around it is light gray there instead. Most
terminal emulators draw the underline thin, and one set never to blink its cursor shows no difference in virtual space.

## The terminal

- **Linux:** any xterm-compatible terminal, also the Linux console. Alt must send Esc, as it does almost everywhere; in xterm set
  `metaSendsEscape`.
- **Windows:** Windows 10 or later, in Windows Terminal or the classic console. Alt, the keypad keys and AltGr characters all work.
- **Keypad + − \*** need a terminal that sends them differently from the main keyboard's + − \*. Most do; some send plain
  characters while Num Lock is on, and under WSL2 they always type + − \*. Use Ctrl+Ins (copy), Shift+Del (cut) and Shift+Ins
  (paste) then, and Alt+U for undo.
- **Ctrl+Enter** needs a terminal that reports it. Most do; Ctrl+J also works.
- **Esc:** over ssh, Blite waits up to 250 ms for the rest of a key's sequence (60 ms locally) before it takes Esc as a key. On a
  slow link, set `BLITE_ESCDELAY` to a time in milliseconds.
- **Ctrl+Backspace** works where the terminal sends ^H for it. Alt+Backspace works everywhere.
