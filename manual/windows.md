# Windows
## Changing window
<!-- keys: F1 S-Up S-Down S-Left S-Right -->
| Key | What it does |
| :-- | :-- |
| F1, then an arrow | Goes to the window the arrow points to. |
| Shift+Up, Shift+Down, Shift+Left, Shift+Right | Goes at once to the window in that direction. |

F1 asks for the arrow (`Point to destination (use cursor keys).`), as in BRIEF. Shift and an arrow is Blite's own.

## Creating a window
<!-- keys: F3 -->
F3 and then an arrow splits the current window toward the arrow, and the new window shows the same buffer. Any window can be split
again, either way, as often as you like.

## Resizing a window
<!-- keys: F2 -->
F2 and then an arrow picks the edge to move; then the arrows move it, and Enter finishes.

## Deleting a window
<!-- keys: F4 -->
F4 and then an arrow deletes the window on the other side of that edge, and the current window takes its place.

## Zooming
<!-- keys: M-F2 C-z -->
Alt+F2, or Ctrl+Z, zooms the current window to the whole screen, and back.

## Borders
<!-- keys: M-F1 -->
Alt+F1 toggles the windows' borders. Without them there are only the titles and a line between side-by-side windows, which leaves
more room for text and makes it easier to copy text with the terminal's mouse. `--no-borders`, or `borders = no`, starts without
them.

Each window has a border on all sides, shared with its neighbors. The current window's is a double line, with its title in yellow
(orange on the `light` theme, bold and underlined on `mono`), so that you see at once which window you are in.

Each window's title shows the full path of its file, followed by `*` when the buffer is modified. Your home folder is shown as `~`,
as in `~/notes/TODO.md`, so that a file outside it stands out. A path too long for the window keeps its first folder and as many of
the last ones as fit, with `…` for the rest: `~/…/src/main.c`. The buffer list and the status line's messages, such as Alt+F's,
shorten a path too long for them in the same way, so that its end, which tells files apart, is always in sight.

## The status line
The status line shows messages on the left and fields on the right.

An error message, such as `Pattern not found.`, is white on red (in the `mono` theme bold and in reverse video), so that it is not
missed.

The fields are:

- `Alt+H=Help`, which is always first, so that the fields are seen to begin there;
- `Ovr` in overstrike mode, and `Rec` or `Paused` while keystrokes are remembered;
- the syntax that colors the file, such as `Markdown` (nothing for plain text);
- the encoding (`UTF-8`, `UTF-8 BOM` or `Latin-1`) and the line endings (`LF`, `CRLF`, `CR`, or `MIXED`);
- `RO` or `RW`;
- the size of the marked block, if there is one;
- the cursor's position: `Line` and `Char`.

On a narrow screen, `Alt+H=Help` is left out first, and then the syntax. In popups and at questions, the status line shows their
keys instead.
