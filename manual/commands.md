# Commands (F10)
## Running a command
<!-- keys: F10 -->
F10 asks for a command, as BRIEF's Execute command did, and runs it: `theme dark`, `ruler 132`, `sort reverse`. Tab completes the
command's name, and what can follow it, such as the themes after `theme`; F10 and then Tab lists all commands with what they do.
Up brings back the earlier commands.

A command that takes `on` or `off`, such as `show_tabs`, toggles the setting without it. Such a command has the name of the setting
it changes (see [Settings](settings.md)).

The names Blite and BRIEF used before still work, without being listed: `use_tab_char` (BRIEF's) for `use_tabs`, and `autoindent`
and `indent` for `auto_indent`.

## The commands
| Command | What it does |
| :-- | :-- |
| `auto_indent [on\|off]` | Indents a new line as the one above. |
| `auto_reload [on\|off]` | Reads files changed by other programs again. |
| `backups [on\|off]` | Keeps the old file as `.bak` when saving, as Ctrl+W. |
| `cd [FOLDER]` | Shows or changes the current folder. |
| `colors [16\|256]` | Uses 16 or 256 colors. |
| `crlf [on\|off]` | Gives every line Windows line endings (off: Linux ones). |
| `del FILE` | Deletes a file. |
| `edit_file FILE` | Opens a file, as Alt+E. |
| `exit` | Exits Blite, as Alt+X. |
| `goto_line N` | Goes to a line, as Alt+G; without N it asks for the number. |
| `highlight_line [on\|off]` | Highlights the line with the cursor. |
| `line_ending [lf\|crlf\|cr]` | Shows the line endings, or gives every line one kind. |
| `read_only [on\|off]` | Protects the buffer against changes. |
| `reform [N]` | Reformats the marked paragraphs or the current one. |
| `ruler [N\|off]` | Draws a vertical ruler at column N. |
| `run COMMAND` | Runs a command and shows its output in a buffer. |
| `show_tabs [on\|off]` | Shows tabs as an arrow and dots. |
| `sort [nocase] [reverse]` | Sorts the marked lines or the whole buffer. |
| `strip_empty_lines [on\|off]` | Removes empty lines at the end when saving. |
| `strip_trailing [on\|off]` | Removes trailing spaces and tabs when saving. |
| `swap_anchor` | Goes to the other end of the marked block. |
| `syntax [on\|off\|NAME]` | Toggles syntax coloring, or picks another language. |
| `syntax_coloring [on\|off]` | Toggles syntax coloring. |
| `tab_width [N]` | Shows or sets the distance between the tab stops: `tab_width 4` for stops at 5, 9, 13 ... |
| `tabs [STOPS]` | Sets the tab stops by their columns, as in BRIEF: `tabs 5 9 20` for stops at 5, 9, 20, 31, 42 ... |
| `theme [brief\|dark\|light\|mono]` | Shows or changes the color theme. |
| `tolower` | Changes the marked block or the line to lowercase. |
| `toupper` | Changes the marked block or the line to uppercase. |
| `use_tabs [on\|off]` | Inserts tab characters, not spaces. |
| `wrap [on\|off\|N]` | Wraps the lines while typing, as `reform`. |
| `write_buffer` | Saves the buffer, or writes the marked block, as Alt+W. |

More about [reform and wrap](editing.md#reformatting-paragraphs), [sort](editing.md#case-and-sorting), [colors and
themes](screen.md#themes-and-colors) and [the ruler](screen.md#the-ruler-tabs-and-the-current-line).

## Running a program
F10 `run` followed by a command, such as `run make` or `run diff -r old new`, runs it in Blite's current folder (F10 `cd` shows it)
with your own shell, `$SHELL`, as if you typed it at your prompt: bash, zsh and their kind start as an interactive shell, so that
they read your settings (`~/.bashrc`, `~/.zshrc`), and your aliases and variables are there; fish and csh read theirs anyway.
Without `$SHELL` it is `/bin/sh`, and on Windows `cmd.exe`.

Blite steps aside as for Alt+Z, so you see the output as it comes, and Ctrl+C stops the command, not Blite; Ctrl+Z does nothing.
Unlike Alt+Z, the output is shown on Blite's own screen, not on the one you started Blite from, so that this one is left as it was
when Blite ends.

Keys you type meanwhile that the command doesn't read are dropped when it ends, so that they can't change your text.

Then Blite comes back with what the command wrote, standard error too, in a buffer without a file, called "(run: make)" in its
title and in the buffer list, and the status line gives its exit status.

The buffer is read-only, so that a stray key doesn't change the output, and the next `run` puts its output in the same buffer; F10
`read_only off` makes it writable, and keeps it.

A command that writes nothing gives no buffer. Open files that the command changes are read again.

As an interactive bash does at the prompt, it says `exit` when the command ends with `exit`, and when Ctrl+C stops a line of
several commands (`make; make install`), it exits with 1, so Blite gives that exit status instead of saying that the command was
stopped.

On Windows, `cmd.exe` cannot run in a network folder (`\\server\share`): use a drive letter for the share.
