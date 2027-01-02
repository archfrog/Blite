# Commands (F10)
## Running a command
<!-- keys: F10 -->
F10 asks for a command, as BRIEF's Execute command did, and runs it: `theme dark`, `ruler 132`, `sort reverse`. Tab completes the
command's name, and what can follow it, such as the themes after `theme`; F10 and then Tab lists all commands with what they do.
Up brings back the earlier commands.

A command that takes `on` or `off`, such as `show_tabs`, toggles the setting without it. Such a command has the name of the
setting it changes (see [Settings](settings.md)). The names Blite and BRIEF used before still work, without being listed:
`use_tab_char` (BRIEF's) for `use_tabs`, and `autoindent` and `indent` for `auto_indent`.

## The commands
| Command | What it does |
| :-- | :-- |
| `auto_indent [on\|off]` | Indent a new line as the one above |
| `auto_reload [on\|off]` | Read files changed by other programs again |
| `backups [on\|off]` | Keep the old file as `.bak` when saving, as Ctrl+W |
| `cd [FOLDER]` | Show or change the current folder |
| `colors [16\|256]` | Use 16 or 256 colors |
| `crlf [on\|off]` | Windows line endings (off: Linux) |
| `del FILE` | Delete a file |
| `edit_file FILE` | Open a file, as Alt+E |
| `exit` | Leave Blite, as Alt+X |
| `goto_line N` | Go to a line, as Alt+G; without N it asks for the number |
| `highlight_line [on\|off]` | Highlight the line with the cursor |
| `line_ending [lf\|crlf\|cr]` | Show the line endings, or give every line one kind |
| `read_only [on\|off]` | Protect the buffer against changes |
| `reform [N]` | Reformat the marked paragraphs or the current one |
| `ruler [N\|off]` | A vertical ruler at column N |
| `run COMMAND` | Run a command and show its output in a buffer |
| `show_tabs [on\|off]` | Show tabs as an arrow and dots |
| `sort [nocase] [reverse]` | Sort the marked lines or the whole buffer |
| `strip_empty_lines [on\|off]` | Remove empty lines at the end when saving |
| `strip_trailing [on\|off]` | Remove trailing spaces and tabs when saving |
| `swap_anchor` | Go to the other end of the marked block |
| `syntax [on\|off\|NAME]` | Syntax coloring on or off, or another language |
| `syntax_coloring [on\|off]` | Syntax coloring on or off |
| `tab_width [N]` | Show or set the distance between the tab stops: `tab_width 4` for stops at 5, 9, 13 ... |
| `tabs [STOPS]` | Set the tab stops by their columns, as in BRIEF: `tabs 5 9 20` for stops at 5, 9, 20, 31, 42 ... |
| `theme [brief\|dark\|light\|mono]` | Show or change the color theme |
| `tolower` | Change the marked block or the line to lowercase |
| `toupper` | Change the marked block or the line to uppercase |
| `use_tabs [on\|off]` | Insert tab characters, not spaces |
| `wrap [on\|off\|N]` | Wrap the lines while typing, as `reform` |
| `write_buffer` | Save the buffer, or write the marked block, as Alt+W |

More about [reform and wrap](editing.md#reformatting-paragraphs), [sort](editing.md#case-and-sorting),
[colors and themes](screen.md#themes-and-colors) and [the ruler](screen.md#the-ruler-tabs-and-the-current-line).

## Running a program
F10 `run` followed by a command, such as `run make` or `run diff -r old new`, runs it in Blite's current folder (F10 `cd` shows it)
with your own shell, `$SHELL`, as if you typed it at your prompt: bash, zsh and their kind start as an interactive shell, so that
they read your settings (`~/.bashrc`, `~/.zshrc`), and your aliases and variables are there; fish and csh read theirs anyway.
Without `$SHELL` it is `/bin/sh`, and on Windows `cmd.exe`. Blite steps aside as for Alt+Z, so you see the output as it comes, and
Ctrl+C stops the command, not Blite; Ctrl+Z does nothing. Keys you type meanwhile that the command doesn't read are dropped when
it ends, so that they can't change your text.

Then Blite comes back with what the command wrote, standard error too, in a buffer without a file, called "(run: make)" in its
title and in the buffer list, and the status line gives its exit status. The buffer is read-only, so that a stray key doesn't
change the output, and the next `run` puts its output in the same buffer; F10 `read_only off` makes it writable, and keeps it. A
command that writes nothing gives no buffer. Open files that the command changes are read again.

As an interactive bash does at the prompt, it says `exit` when the command ends with `exit`, and when Ctrl+C stops a line of
several commands (`make; make install`), it exits with 1, so Blite gives that exit status instead of saying that the command was
stopped.

On Windows, `cmd.exe` cannot run in a network folder (`\\server\share`): use a drive letter for the share.
