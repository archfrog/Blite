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
cursor is in is selected, and Enter goes to the selected routine. Lines inside block comments and strings of several lines are
passed over, as the syntax coloring sees them.

Each routine is shown by its line number and its name first, a little brighter than the rest, so that the names can be read
down the list. Then come the parameters, after `→` the type it returns, and last, in brackets and quieter, words such as
`static`, `public` and `async`, in their order; `proto` there means a prototype. Words that only say that this is a routine
(`function`, `def`, `fn`) are left out:

| In the file | In the list |
| :-- | :-- |
| `static int helper(int value, const char *name)` | `helper(int value, const char *name) → int [static]` |
| `EditorWindow *command_window(const Editor *editor)` | `command_window(const Editor *editor) → EditorWindow *` |
| `public static async Task<int> LoadAsync(string path)` | `LoadAsync(string path) → Task<int> [public, static, async]` |
| `public function find($id): ?User` | `find($id) → ?User [public]` |
| `void editor_free(Editor *self);` | `editor_free(Editor *self) → void [proto]` |
| `def second(a, b) -> int:` | `second(a, b) → int` |

In C and C++, prototypes (at the start of a line, outside of bodies) and typedefs are listed too. The constants of an `enum`
are not, as they are its body.

Parameters that go on in the next line end in `…)`. A line that can't be split so is shown as it is: classes, headings, a macro
before the name (`BLITE_API int f(void)`), a function pointer, a method in Go. A comment after the parameters is left out.

Typing shows only the routines whose name holds what you type, anywhere in it and ignoring case: `baz` finds `foo_bar_baz`
among names that all start alike. What you have typed is shown in the title ("(filter: baz)") and the bottom of the list's frame,
and marked in the names as a search match is. Backspace takes the last character back; when no name holds the text, the list
is empty until you do.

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
