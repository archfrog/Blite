# Blocks and the scrap
## Marking
<!-- keys: M-m M-a M-l M-c Esc -->
| Key | What it does |
| :-- | :-- |
| Alt+M | Marks characters, from the mark to the cursor, both included. |
| Alt+A | Marks characters without the one at the cursor (a non-inclusive mark). |
| Alt+L | Marks whole lines. |
| Alt+C | Marks a rectangle of columns. |
| Esc | Removes the mark. |

A mark starts a block, and the cursor is its other end, as in BRIEF. A mark's own key again removes it, as Esc does; another mark's
key changes the block to that kind.

While a block is marked, the status line shows its size: the number of characters (`Size: 240`), and for a column block lines by
characters (`Size: 5 x 12`).

F10 `swap_anchor` moves the cursor to the other end of the block.

## Copy, cut and paste
<!-- keys: Pad+ C-Ins Pad- S-Del Ins S-Ins -->
| Key | What it does |
| :-- | :-- |
| Keypad +, Ctrl+Ins | Copies the block to the scrap, or the current line if nothing is marked. |
| Keypad −, Shift+Del | Cuts the block to the scrap, or the current line. |
| Ins, Shift+Ins | Pastes the scrap at the cursor. |

A block is pasted as what it was: characters, lines (before the current line) or columns. After pasting columns, the cursor is
below them, so that you can paste them again into the next lines (or with Ctrl+R), also below the end of the file.

A line or column block can go on below the end of the file, as the cursor can. Those lines are part of the block, as in BRIEF: they
are copied, cut and written (Alt+W) as empty lines. As they hold no text, nothing in them is deleted or changed, so a block that
lies entirely below the end only gives the scrap its empty lines. A character block ends at the end of the last line.

Keypad + and − need a terminal that sends them differently from the main keyboard's + and −. When yours doesn't, use Ctrl+Ins,
Shift+Del and Shift+Ins. See [the terminal](screen.md#the-terminal).

## The system's clipboard
What you copy or cut also goes to the system's clipboard, and Ins pastes what was copied last, in Blite or in another program.
Blocks copied in the same Blite are pasted as what they were.

On Windows Blite uses the Windows clipboard. On Linux it needs `wl-clipboard` (Wayland) or `xclip` (X11); over ssh, copying still
reaches your own computer's clipboard if the terminal supports OSC 52, but pasting from it doesn't. `--no-clipboard`, or `clipboard
= no` in a `[settings]` section, keeps the scrap to Blite itself.

## Indenting and columns
| Key | What it does |
| :-- | :-- |
| Tab | Indents the block's lines by one tab stop. |
| Shift+Tab | Outdents the block's lines by one tab stop. |
| Space | Moves a column block's text one column to the right. |
| Del | Deletes the block. |
| Alt+W | Writes the block to a file (not a column block). |

Tab and Shift+Tab work on a block as long as auto-indent is on (it is by default; F10 `auto_indent`). Each line's indentation is
written anew, with tabs, or with spaces only under `--no-use-tabs`, so that no line ends up with a mixture of the two; lines
without indentation move too, and empty lines stay empty. Blite differs from BRIEF here on purpose: BRIEF added a tab after
whatever indentation a line had, and moved only lines that were indented.

Space moves the text on all the column block's lines.

F10 `toupper`, `tolower` and `sort` work on the marked lines: see [Case and sorting](editing.md#case-and-sorting).

## Bookmarks
<!-- keys: M-0 M-1 M-2 M-3 M-4 M-5 M-6 M-7 M-8 M-9 M-j -->
| Key | What it does |
| :-- | :-- |
| Alt+1 to Alt+9 | Drops bookmark 1 to 9 at the cursor. |
| Alt+0 | Drops bookmark 10 at the cursor. |
| Alt+J | Goes to a bookmark, in its buffer. |

Alt+J asks for the bookmark's number (`Go to bookmark [1-10]:`). The bookmarks are kept in the project's session.
