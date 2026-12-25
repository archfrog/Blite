# Quick reference
### Cursor movement
| Key | What it does |
| :-- | :-- |
| Arrows | Move; the column is kept, and the cursor may go past the end of a line |
| Home, Home Home, Home Home Home | Start of the line, top of the window, top of the buffer |
| End, End End, End End End | End of the line, end of the window, end of the buffer |
| Ctrl+Home, Ctrl+End | Top or bottom line of the window, in the same column |
| Ctrl+PgUp, Ctrl+PgDn | Start or end of the buffer |
| PgUp, PgDn | Page up or down |
| Ctrl+Left, Ctrl+Right | Previous or next word |
| Alt+Left, Alt+Right | Matching bracket, or the one around: `(` `[` `{` |
| Shift+Home, Shift+End | Left or right side of the window |
| Alt+G | Go to a line |
| Ctrl+G | Go to a routine: lists functions and methods, typing filters them, Enter goes there |
| Tab, Shift+Tab | Insert a tab (overstrike: to the next tab stop), or go back one |
| Ctrl+D, Ctrl+E | Scroll the buffer down or up in the window |
| Ctrl+T, Ctrl+B, Ctrl+C | The current line to the top, bottom or center of the window |

### Editing
| Key | What it does |
| :-- | :-- |
| Alt+I | Insert or overstrike |
| Enter | Insert a new line (overstrike: go to the next line) |
| Ctrl+Enter | Open a new line after the current one |
| Backspace, Del | Delete the previous or the current character (Del: the block) |
| Alt+D | Delete the line |
| Alt+K, Ctrl+K | Delete to the end or to the start of the line |
| Ctrl+Backspace, Alt+Backspace | Delete the previous or the next word |
| Alt+Q | Insert the next key as it is |
| Alt+U, Keypad * | Undo (also cursor moves and marks) |
| Ctrl+U | Redo |
| Ctrl+R | Repeat the next command N times |

### Blocks and the scrap
| Key | What it does |
| :-- | :-- |
| Alt+M, Alt+A | Mark (inclusive), non-inclusive mark |
| Alt+L, Alt+C | Line mark, column mark |
| Esc | Remove the mark (or press its own key again) |
| Keypad +, Ctrl+Ins | Copy the block (or the line) to the scrap and the clipboard |
| Keypad −, Shift+Del | Cut the block (or the line) to the scrap and the clipboard |
| Ins, Shift+Ins | Paste the scrap, or newer text from the clipboard |
| Tab, Shift+Tab | Indent or outdent the marked lines |
| Space | In a column block: move its text to the right, on all lines |
| Alt+0 to Alt+9 | Drop bookmark 10, 1 to 9 |
| Alt+J | Jump to a bookmark |

### Search and translate
| Key | What it does |
| :-- | :-- |
| F5, Alt+S, Alt+F5 | Search forward, or backward |
| Shift+F5 | Search again |
| F6, Alt+T, Alt+F6 | Translate (replace) forward, or backward |
| Shift+F6 | Translate again |
| Ctrl+F5, Ctrl+F6 | Case sensitivity, regular expressions on or off |

With a marked block, search and translate stay inside it, and the block stays as it is until you press Esc. Regular expressions:
`? * @ + | < % > $ { } [ ] [~ ] \c \t \n \xHH`, and `\0` to `\9` in the replacement.

### Buffers and files
| Key | What it does |
| :-- | :-- |
| Alt+E | Edit a file (Tab completes or lists; wildcards such as `*.c`) |
| Alt+B | The buffer list |
| Alt+N, Alt+Minus | Next or previous buffer |
| Ctrl+Minus | Delete the current buffer |
| Alt+R | Read a file into the buffer at the cursor |
| Alt+W | Write the buffer (or the marked block) |
| Alt+O | Change the output file name |
| Alt+F | Display the file name |
| Ctrl+W | Backup files on or off (also F10 `backups`) |
| Alt+X | Exit |
| Ctrl+X | Write all modified buffers and exit |
| Alt+Z | A shell, in the folder of the current file |

### Windows
| Key | What it does |
| :-- | :-- |
| F1 and an arrow | Change window (also Shift and an arrow) |
| F2 and an arrow | Resize a window: pick an edge, move it with the arrows, Enter |
| F3 and an arrow | Create a window: split the current one toward the arrow |
| F4 and an arrow | Delete the window on the other side of an edge |
| Alt+F2, Ctrl+Z | Zoom or unzoom the current window |
| Alt+F1 | Borders on all sides of the windows on or off |

### Other keys
| Key | What it does |
| :-- | :-- |
| F7, Shift+F7, F8 | Remember, pause, play back keystrokes |
| F10 | Execute a command (Tab lists them all with what they do) |
| Up, Down | At a question: earlier answers to that kind of question |
| Alt+H | This help; in a popup, its keys |
| Alt+V | Version |

### Commands (F10)
| Command | What it does |
| :-- | :-- |
| `auto_indent [on\|off]` | Indent a new line as the one above |
| `auto_reload [on\|off]` | Read files changed by other programs again |
| `backups [on\|off]` | Keep the old file as `.bak` when saving, as Ctrl+W |
| `cd [FOLDER]` | Show or change the current folder |
| `colors [16\|256]` | Use 16 or 256 colors |
| `crlf [on\|off]` | Windows line endings (off: Linux) |
| `del FILE` | Delete a file |
| `edit_file FILE` | Edit a file, as Alt+E |
| `exit` | Exit, as Alt+X |
| `goto_line N` | Go to a line, as Alt+G |
| `highlight_line [on\|off]` | Highlight the line with the cursor |
| `line_ending [lf\|crlf\|cr]` | Show the buffer's line endings, or give every line one kind |
| `read_only [on\|off]` | Protect the buffer against changes (RO or RW on the status line) |
| `reform [N]` | Break the lines of the marked paragraphs, or the current one, at the ruler, column N, or column 70 |
| `ruler [N\|off]` | A vertical ruler at column N, as `--ruler N` |
| `run COMMAND` | Run a command and show its output in a buffer |
| `show_tabs [on\|off]` | Show tabs as an arrow and dots |
| `sort [nocase] [reverse]` | Sort the marked lines or the whole buffer; by the marked columns of a column block |
| `strip_empty_lines [on\|off]` | Saving removes the empty lines at the end |
| `strip_trailing [on\|off]` | Saving removes trailing spaces and tabs |
| `swap_anchor` | Go to the other end of the marked block |
| `syntax [on\|off\|NAME]` | Syntax coloring on or off, or another language; Alt+F shows the current one |
| `syntax_coloring [on\|off]` | Syntax coloring on or off |
| `tab_width [N]` | Show or set the distance between the tab stops |
| `tabs [STOPS]` | Set the tab stops by their columns |
| `theme [brief\|dark\|light\|mono]` | Show or change the color theme |
| `tolower` | Change the marked block or the line to lowercase |
| `toupper` | Change the marked block or the line to uppercase |
| `use_tabs [on\|off]` | Insert tab characters, not spaces |
| `wrap [on\|off\|N]` | Typing reformats as `reform` does, in this buffer, at the ruler or column 70, or column N |
| `write_buffer` | Write the buffer (or the marked block), as Alt+W |
