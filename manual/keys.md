# Quick reference
### Cursor movement
| Key | What it does |
| :-- | :-- |
| Up | Moves up one line, in the same column |
| Down | Moves down one line, in the same column |
| Left | Moves left one character |
| Right | Moves right one character, also past the end of the line |
| Home | Moves to the start of the line; again, the top of the window; a third time, the top of the buffer |
| End | Moves to the end of the line; again, the end of the window; a third time, the end of the buffer |
| Ctrl+Home | Moves to the top line of the window, in the same column |
| Ctrl+End | Moves to the bottom line of the window, in the same column |
| PgUp | Moves up one page |
| PgDn | Moves down one page |
| Ctrl+PgUp | Moves to the start of the buffer |
| Ctrl+PgDn | Moves to the end of the buffer |
| Ctrl+Left | Moves to the previous word |
| Ctrl+Right | Moves to the next word |
| Alt+Right | Moves to the bracket that closes the pair: `)` `]` `}` |
| Alt+Left | Moves to the bracket that opens the pair: `(` `[` `{` |
| Shift+Home | Moves to the left side of the window |
| Shift+End | Moves to the right side of the window |
| Alt+G | Goes to a line |
| Ctrl+G | Goes to a routine: lists functions and methods, typing filters them, Enter goes there |
| Ctrl+D | Scrolls the buffer down one line in the window |
| Ctrl+E | Scrolls the buffer up one line in the window |
| Ctrl+T | Scrolls the current line to the top of the window |
| Ctrl+B | Scrolls the current line to the bottom of the window |
| Ctrl+C | Scrolls the current line to the middle of the window |

### Editing
| Key | What it does |
| :-- | :-- |
| Alt+I | Switches between insert and overstrike |
| Enter | Inserts a new line (overstrike: goes to the next line) |
| Ctrl+Enter | Opens a new line after the current one |
| Tab | Inserts a tab (overstrike: moves to the next tab stop) |
| Shift+Tab | Moves back to the previous tab stop |
| Backspace | Deletes the previous character |
| Del | Deletes the current character, or the marked block |
| Alt+D | Deletes the line |
| Alt+K | Deletes to the end of the line |
| Ctrl+K | Deletes to the start of the line |
| Ctrl+Backspace | Deletes the previous word |
| Alt+Backspace | Deletes the next word |
| Alt+Q | Inserts the next key as it is |
| Alt+U, Keypad * | Undoes the last change (also cursor moves and marks) |
| Ctrl+U | Redoes what was undone |
| Ctrl+R | Repeats the next command N times |

### Blocks and the scrap
| Key | What it does |
| :-- | :-- |
| Alt+M | Marks characters (inclusive) |
| Alt+A | Marks characters (non-inclusive) |
| Alt+L | Marks lines |
| Alt+C | Marks columns |
| Esc | Removes the mark (or press its own key again) |
| Keypad +, Ctrl+Ins | Copies the block (or the line) to the scrap and the clipboard |
| Keypad −, Shift+Del | Cuts the block (or the line) to the scrap and the clipboard |
| Ins, Shift+Ins | Pastes the scrap, or newer text from the clipboard |
| Tab | Indents the marked lines |
| Shift+Tab | Outdents the marked lines |
| Space | Moves a column block's text to the right, on all its lines |
| Alt+1 to Alt+9 | Drops bookmark 1 to 9 |
| Alt+0 | Drops bookmark 10 |
| Alt+J | Jumps to a bookmark |

### Search and translate
| Key | What it does |
| :-- | :-- |
| F5, Alt+S | Searches forward |
| Alt+F5 | Searches backward |
| Shift+F5 | Searches again |
| F6, Alt+T | Translates (replaces) forward |
| Alt+F6 | Translates backward |
| Shift+F6 | Translates again |
| Ctrl+F5 | Toggles case sensitivity |
| Ctrl+F6 | Toggles regular expressions |

With a marked block, search and translate stay inside it, and the block stays as it is until you press Esc. Regular expressions:
`? * @ + | < % > $ { } [ ] [~ ] \c \t \n \xHH`, and `\0` to `\9` in the replacement.

### Buffers and files
| Key | What it does |
| :-- | :-- |
| Alt+E | Edits a file (Tab completes or lists; wildcards such as `*.c`) |
| Alt+B | Lists the buffers |
| Alt+N | Shows the next buffer |
| Alt+Minus | Shows the previous buffer |
| Ctrl+Minus | Deletes the current buffer |
| Alt+R | Reads a file into the buffer at the cursor |
| Alt+W | Writes the buffer (or the marked block) |
| Alt+O | Changes the output file name |
| Alt+F | Shows the file name |
| Ctrl+W | Toggles backups (also F10 `backups`) |
| Alt+X | Exits |
| Ctrl+X | Writes all modified buffers and exits |
| Alt+Z | Starts a shell, in the folder of the current file |

### Windows
| Key | What it does |
| :-- | :-- |
| F1 and an arrow | Changes window |
| Shift and an arrow | Changes window at once |
| F2 and an arrow | Resizes a window: picks an edge, the arrows move it, Enter ends |
| F3 and an arrow | Creates a window: splits the current one toward the arrow |
| F4 and an arrow | Deletes the window on the other side of an edge |
| Alt+F2, Ctrl+Z | Zooms the current window, and back |
| Alt+F1 | Toggles the borders on all sides of the windows |

### Other keys
| Key | What it does |
| :-- | :-- |
| F7 | Starts remembering keystrokes, and stops again |
| Shift+F7 | Pauses and resumes the remembering |
| F8 | Plays the keystrokes back |
| F10 | Executes a command (Tab lists them all with what they do) |
| Up | At a question: brings back the earlier answers to that kind of question |
| Down | At a question: goes forward again through those answers |
| Alt+H | Shows this help; in a popup, its keys |
| Alt+V | Shows the version |

### Commands (F10)
| Command | What it does |
| :-- | :-- |
| `auto_indent [on\|off]` | Indents a new line as the one above |
| `auto_reload [on\|off]` | Reads files changed by other programs again |
| `backups [on\|off]` | Keeps the old file as `.bak` when saving, as Ctrl+W |
| `cd [FOLDER]` | Shows or changes the current folder |
| `colors [16\|256]` | Uses 16 or 256 colors |
| `crlf [on\|off]` | Gives every line Windows line endings (off: Linux ones) |
| `del FILE` | Deletes a file |
| `edit_file FILE` | Edits a file, as Alt+E |
| `exit` | Exits, as Alt+X |
| `goto_line N` | Goes to a line, as Alt+G |
| `highlight_line [on\|off]` | Highlights the line with the cursor |
| `line_ending [lf\|crlf\|cr]` | Shows the buffer's line endings, or gives every line one kind |
| `read_only [on\|off]` | Protects the buffer against changes (RO or RW on the status line) |
| `reform [N]` | Breaks the lines of the marked paragraphs, or the current one, at the ruler, column N, or column 70 |
| `ruler [N\|off]` | Draws a vertical ruler at column N, as `--ruler N` |
| `run COMMAND` | Runs a command and shows its output in a buffer |
| `show_tabs [on\|off]` | Shows tabs as an arrow and dots |
| `sort [nocase] [reverse]` | Sorts the marked lines or the whole buffer; by the marked columns of a column block |
| `strip_empty_lines [on\|off]` | Saving removes the empty lines at the end |
| `strip_trailing [on\|off]` | Saving removes trailing spaces and tabs |
| `swap_anchor` | Goes to the other end of the marked block |
| `syntax [on\|off\|NAME]` | Toggles syntax coloring, or picks another language; Alt+F shows the current one |
| `syntax_coloring [on\|off]` | Toggles syntax coloring |
| `tab_width [N]` | Shows or sets the distance between the tab stops |
| `tabs [STOPS]` | Sets the tab stops by their columns |
| `theme [brief\|dark\|light\|mono]` | Shows or changes the color theme |
| `tolower` | Changes the marked block or the line to lowercase |
| `toupper` | Changes the marked block or the line to uppercase |
| `use_tabs [on\|off]` | Inserts tab characters, not spaces |
| `wrap [on\|off\|N]` | Reformats while typing, as `reform` does, in this buffer, at the ruler or column 70, or column N |
| `write_buffer` | Writes the buffer (or the marked block), as Alt+W |
