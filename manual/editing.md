# Editing
## Insert and overstrike
<!-- keys: M-i -->
Alt+I switches between insert, where typing inserts text at the cursor, and overstrike, where typing replaces the text. The
status line shows `Ovr` while overstrike is on. The insert cursor is a thick underline and the overstrike cursor a block, as in
BRIEF.

Typing in virtual space, past the end of a line or below the end of the file, first fills the gap: with tabs and spaces, or spaces
only with `--no-use-tabs`.

## New lines
<!-- keys: Enter S-Enter C-Enter C-m -->
| Key | What it does |
| :-- | :-- |
| Enter, Shift+Enter | Splits the line at the cursor; in overstrike it only goes to the start of the next line. |
| Ctrl+Enter, Ctrl+J | Opens a new line after the current one, whatever the cursor's place in it. |
| Ctrl+M | Splits the line at the cursor, also in overstrike. |

With auto-indent, on by default (`--no-auto-indent`, F10 `auto_indent off`), a new line starts at the indentation of the line
above.

Below the end of the file Enter only moves down.

Ctrl+Enter needs a terminal that reports it; most do. Ctrl+J works everywhere.

## Tabs
<!-- keys: Tab S-Tab -->
| Key | What it does |
| :-- | :-- |
| Tab | Inserts a tab character, or spaces up to the next tab stop; in overstrike it moves to the next tab stop. |
| Shift+Tab | Moves back to the previous tab stop. |

Tab inserts spaces with `--no-use-tabs` (F10 `use_tabs off`).

With a marked block, and auto-indent on as it is by default, Tab and Shift+Tab indent and outdent its lines: see
[Blocks](blocks.md#indenting-and-columns).

The tab stops are 8 apart unless `--tab-width N` (`-t N`) or `tab_width = N` says otherwise. For the current buffer, F10
`tab_width` sets the distance in the same way (`tab_width 4`); alone, it shows the stops.

F10 `tabs` sets the current buffer's stops by their columns, as in BRIEF, with spaces or commas between them: `tabs 5 9 20` (or
`tabs 5,9,20`) gives stops at 5, 9 and 20, then the distance between the last two again and again: 31, 42 and so on. `tabs 5` gives
5, 9, 13 ..., the same as `tab_width 4`. Without columns, `tabs` asks for them a stop at a time, as BRIEF did, until you press
Enter on an empty answer; Esc forgets them all. Up to 32 stops, from column 2 to 9999, can be given, and the last two can be at
most 32 apart. It shows the stops it has set.

In a project, the session keeps the stops you set for a buffer.

Tab, Shift+Tab, indenting a block and the tabs that fill virtual space all use the buffer's stops. A file keeps its tab characters,
so another program shows them at its own stops, usually 8 apart: with uneven stops, `--no-use-tabs` (or F10 `use_tabs off`) makes
Tab insert spaces, which look the same everywhere.

## Deleting characters
<!-- keys: Bksp S-Bksp Del -->
| Key | What it does |
| :-- | :-- |
| Backspace, Shift+Backspace | Deletes the character before the cursor. |
| Del | Deletes the character at the cursor, or the marked block. |

A tab goes as a whole, also with the cursor inside it. Past the end of a line, Backspace only goes to the line's end, as in BRIEF.

In overstrike, Backspace turns the character into a space (the line's last character is deleted), and over a tab only moves the
cursor left.

At the start of a line, Backspace joins it to the line above (in overstrike it only goes to the end of that line), except in the
window's top line. BRIEF did nothing there; joining is Blite's own.

Below the end of the file, the keys that delete do nothing.

## Deleting words and lines
<!-- keys: M-d M-k C-k C-Bksp M-Bksp -->
| Key | What it does |
| :-- | :-- |
| Alt+D | Deletes the line. |
| Alt+K | Deletes to the end of the line. |
| Ctrl+K | Deletes to the start of the line. |
| Ctrl+Backspace | Deletes the word before the cursor. |
| Alt+Backspace | Deletes the word after the cursor. |

The words are those that Ctrl+Left and Ctrl+Right stop at: see [Words](cursor.md#words).

## Undo and redo
<!-- keys: M-u Pad* C-u -->
| Key | What it does |
| :-- | :-- |
| Alt+U, Keypad \* | Undoes the last change. |
| Ctrl+U | Redoes what was undone. |

Typing is taken back word by word, and every other change one at a time. Moves of the cursor (also PgDn, Go to line and searches)
and setting or removing a mark are steps too, as in BRIEF, so you can look at another place in the file and undo your way back. The
latest moves are undone one at a time, older ones five at a time.

Redo works also after moving the cursor; only a change to the text throws it away.

Each buffer has its own steps.

## Repeating a command
<!-- keys: C-r -->
Ctrl+R asks for a count (`Repeat count:`), and then runs the next key that many times: Ctrl+R, 10, Alt+D deletes ten lines.

## Quoting a key
<!-- keys: M-q -->
Alt+Q inserts the next key as it is, instead of running its command: Alt+Q and then Tab inserts a tab character, also with
`--no-use-tabs`, and Alt+Q, Ctrl+L inserts a form feed. A key without a character of its own, such as an arrow, runs its command
as usual, and a paste can't be quoted (Blite says so and inserts nothing).

## Reformatting paragraphs
F10 `reform` breaks the lines of the marked paragraphs, or of the paragraph with the cursor if nothing is marked, so that they
fit. They end before the ruler if there is one, else at column 70, as in BRIEF; `reform 100` uses column 100.

- The first line of a paragraph keeps its indentation and the other lines get that of the second one, so list items stay as
  they are.
- Comment markers (`//`, `#`, ` * ` and others) and the `>` of quotations are put at the start of every line.
- Tables, code between fences and, in Markdown, headings, HTML and indented code are left alone.
- Between fences whose language is `md` or `markdown` (```` ```md ````), the text is reformatted as Markdown, keeping its
  headings, lists, tables and fences; `text` and `txt` as plain paragraphs. Every other fence, one without a language too, is
  code. A fence ends at the first fence line as long as its own, so one inside it needs a shorter one, as on GitHub.
- Blite doesn't know what is code in a program: if you mark it, its lines are joined too (Alt+U takes it back).
- Text without spaces between the words, such as Chinese, is not broken.

F10 `wrap` does the same while you type, in the current buffer: when a word you type makes the line too wide, the paragraph is
reformatted and you go on typing on the next line. `wrap 60` makes the lines end at column 60, and `wrap on` and `wrap off` say
what you want. Each buffer has its own, kept in the session. As with `reform`, a line of code you make too wide is broken too, so
wrapping is meant for text, comments and Markdown.

## Case and sorting
F10 `toupper` and `tolower` change the marked block, or the current line, to uppercase or lowercase.

F10 `sort` sorts the marked lines, or the whole buffer if nothing is marked. With a column block it sorts the whole lines by the
text in the marked columns, so a table can be sorted by any of its columns. `sort nocase` ignores case and `sort reverse` sorts
backwards; they can be combined. The order is that of the Unicode characters: capital letters come before small ones, and letters
such as æ, ø and å after z. Equal lines keep their order.
