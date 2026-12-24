# Moving the cursor

## Characters and lines
<!-- keys: Up Down Left Right Home End -->

The arrows move the cursor one character or one line. Up and Down keep the column, and the cursor moves freely past the end of a
line and into the space a tab takes. This is BRIEF's *virtual space*: nothing changes until you type there, and then the gap is
filled with tabs and spaces (spaces only with `--no-use-tabs`). In virtual space the cursor stops blinking.

Down goes on below the end of the file. The lines there are empty until you type, press Tab or paste there; then the lines up to
the cursor are added too. The cursor goes at most a window's height less one below the last line, and the window never scrolls
further than to have the last line on its top row, so the file's end is always in sight. (BRIEF used the screen's height in
every window, and let PgDn scroll the file out of sight.)

| Key | Once | Twice | Three times |
| :-- | :-- | :-- | :-- |
| Home | Start of the line | Top of the window | Top of the buffer |
| End | End of the line | End of the window | End of the buffer |

## Pages and the buffer
<!-- keys: PgUp PgDn C-PgUp C-PgDn -->

| Key | Moves to |
| :-- | :-- |
| PgUp, PgDn | The page above or below; PgDn goes on below the end of the file, keeping its last line in the window |
| Ctrl+PgUp, Ctrl+PgDn | The start or the end of the buffer |

## The window
<!-- keys: C-Home C-End S-Home S-End M-Home M-End -->

| Key | Moves to |
| :-- | :-- |
| Ctrl+Home, Ctrl+End | The top or the bottom line of the window, in the same column |
| Shift+Home, Shift+End | The left or the right side of the window (also Alt+Home and Alt+End) |

## Words
<!-- keys: C-Left C-Right -->

Ctrl+Left and Ctrl+Right stop at every word (letters, digits and `_`) and at every run of punctuation, such as `->`, `]++;` or
`----`, as BRIEF does in C files. On the last word of the file, Ctrl+Right stays. Ctrl+Backspace and Alt+Backspace delete to the
same stops: see [Editing](keys.md#editing) in the quick reference.

## Brackets
<!-- keys: M-Left M-Right -->

On an opening bracket, `(`, `[` or `{`, Alt+Right goes to the one that closes it, and on a closing bracket Alt+Left goes back to
the one that opens it. Elsewhere they go to the brackets of the pair the cursor is in, such as the `{` and `}` of a block.

Brackets in strings (`"..."`) and character literals (`'('`) don't count, those in comments do, and one without a partner is
passed over.

## Go to a line or a routine
<!-- keys: M-g C-g -->

Alt+G asks for a line number and goes there. A number past the end of the file goes to the last line, and the status line
says so; an empty answer does nothing, as Esc.

Ctrl+G lists the routines of the buffer: functions, methods, classes, headings in Markdown, targets in Makefiles. The one the
cursor is in is selected. Enter goes to the selected routine, and typing a letter selects the next one whose name starts with it.
Lines inside block comments and strings of several lines are passed over, as the syntax coloring sees them.

Each of Blite's own languages has patterns of its own; the others use general ones that know `def`, `function`, `func`, `fn`,
`sub`, `proc`, `class` and similar words, and declarations as in C. Your own `.nanorc` files can add patterns for any language:
see [Syntax coloring](screen.md#syntax-coloring).

## Scrolling
<!-- keys: C-d C-e C-t C-b C-c -->

| Key | What it does |
| :-- | :-- |
| Ctrl+D, Ctrl+E | Scroll the buffer down or up in the window, one line |
| Ctrl+T | The current line to the top of the window |
| Ctrl+B | The current line to the bottom of the window |
| Ctrl+C | The current line to the middle of the window |
