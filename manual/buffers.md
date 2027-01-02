# Buffers and files
## Editing a file
<!-- keys: M-e -->
Alt+E asks for a file's name and opens it in a buffer of its own, or shows its buffer if it is open already.

A file that doesn't exist yet gives an empty buffer, and is created when you save it, but only in a folder that exists: a name in a
folder that doesn't (also a network share or a drive that can't be reached) opens no buffer, and an error popup says so, as for a
file named on the command line.

The name may be a wildcard pattern, such as `*.c`, `src/**/*.h` or `file?.txt`, which opens every file it matches.

Blite started without files shows an empty buffer without a file, "[No file]". A file opened in its place removes it, as long as
nothing was ever typed or read into it and no other window shows it, so that it doesn't linger in the buffer list.

On Windows, the names Windows keeps for devices are never files: `CON`, `PRN`, `AUX`, `NUL`, `COM0` to `COM9` and `LPT0` to `LPT9`,
in any case and also with an extension (`aux.txt`), which Windows 10 still takes for the device. Blite refuses them wherever it
asks for a file, naming the device: "AUX is a device in Windows, not a file."

Blite can have any number of buffers, and each one remembers where its cursor was.

## Questions about files
At Alt+E, Alt+R, Alt+W and Alt+O, Tab completes the name as far as all matching names agree, and `..` to the folder above. When it
can't get any further, it opens a list, also when the name is complete already: then it is selected among the others of its
folder, so that `../` can be reached in a folder with one file. The list:

- The arrows (or Tab and Shift+Tab) select, typing more of the name shortens the list, Enter chooses, and Esc goes back to what
  you had typed.
- Enter or Right on a folder shows what is in it, and `../` at the top, or Backspace or Left with no letters typed, goes to the
  folder above, with the one you came from selected. Enter on an empty folder puts the folder into the answer.
- Choosing a file in Alt+E or Alt+R opens or reads it at once; in Alt+W and Alt+O the name only goes into the answer, for you to
  confirm with Enter.

After a wildcard pattern, such as `*.c` or `src/ma*`, Tab lists the files it matches, the ones Enter would open: with only one,
Tab completes its name. In the list, typing adds to the pattern, and Backspace takes it back until the pattern matches again.

A name without a folder, or one that starts below it (`notes.txt`, `../include/x.h`, `*.c`), is in the folder of the current
buffer's file, wherever Blite was started, and Tab lists that folder: Alt+W of a marked block writes next to the file, and Alt+E
`*` opens the files beside it. This holds at Alt+E, Alt+R, Alt+W, Alt+O and F10 `edit_file` and `del`, and Alt+O fills in the
file's name alone. In a buffer without a file, names are in the current folder, the one F10 `cd` shows and changes. BRIEF used the
current folder always.

In a file's name, `~` is your home folder when it stands alone or before a `/` (or `\` on Windows): `~/notes/TODO.md`. A name such
as `~notes.txt` is a file of that name, not the home folder.

On Windows, `/` works wherever `\` does, in the questions, on the command line and in the configuration files, so you never need
`\`: `C:/Users/me/notes.txt` and `//server/share/a.txt` too. Tab completes a folder with the separator you typed last, or `\` if
you typed none. What Blite shows, such as the window title and the buffer list, uses `\`. A name is the same file in any case and
with either separator, so it is one buffer.

At any question, Up brings back the earlier answers to that kind of question, the newest first, and stops at the oldest; an answer
equal to the one shown is skipped, so the first Up at F5, which opens with the last pattern, shows the one before it. Down goes
forward again, and past the newest answer brings back what the question showed before the first Up: the answer filled in, or what
you had begun to type. File names, search patterns, replacements, line numbers, F10 commands, tab stops and bookmarks each have
their own list, which lasts while Blite runs.

An empty answer ends the command, as Esc does, at every question but one: an empty replacement in F6 deletes what the pattern
matches. Alt+O ends too when you leave the name as it is.

## The buffer list
<!-- keys: M-b -->
Alt+B lists the buffers, with the current one selected: their numbers, names and folders, as in `3) *notes.txt  ~/notes`. A
modified buffer has a `*` right before its name. A file in the root folder has `/` (or `C:\`) as its folder, and a buffer without
a file `(no file)`.

| Key | What it does |
| :-- | :-- |
| Typing | Shows only the buffers whose name holds what you type, anywhere in it and ignoring case. |
| Backspace | Takes the last character typed back. |
| Enter, Alt+E | Shows the selected buffer in the window. |
| Alt+D, Del, Keypad − | Deletes the selected buffer. |
| Alt+W | Writes the selected buffer to its file, if it was changed ("Buffer not modified." if not). |

Typing works as in the [routine list](cursor.md#go-to-a-line-or-a-routine): what you have typed is shown in the title ("Buffer List
(filter: d)") and the bottom of the list's frame, and marked in the names. The buffers keep their numbers, so a buffer that seems
to be missing is only filtered out (the status line's hint then says `Bksp=unfilter`). When no buffer is left, Enter and the other
commands do nothing until Backspace brings them back.

Once you type a `/` (or `\` on Windows), the paths are searched instead of the names, so `dialogs/` lists the files of that folder.
Folder and name are searched together, so `src/main` finds `main.c` in `src`.

A folder too long for the list is shortened as in the window's title (`~/…/src/blite`). What you typed is marked where it is shown,
in the name and the folder, and on the `…` if it is in the folders left out.

BRIEF used plain E, D and W for the commands; in Blite every character is typed into the filter, the `-` of names such as
`my-notes.txt` too.

Deleting works also on a buffer that is shown: the next buffer in the list takes its place, so holding Alt+D down deletes one after
the other, stopping to ask about modified ones.

## Changing buffers
<!-- keys: M-n M-- -->
| Key | What it does |
| :-- | :-- |
| Alt+N | Shows the next buffer in the current window. |
| Alt+Minus | Shows the previous buffer in the current window. |

## Deleting a buffer
<!-- keys: C-- -->
Ctrl+Minus deletes the current buffer, not its file. For a modified buffer it asks first:
`This buffer has not been saved.  Delete [ynw]?`, where w writes it first. Deleting the last buffer leaves an empty one without a
file.

## Reading a file into a buffer
<!-- keys: M-r -->
Alt+R asks for a file's name and inserts the file at the cursor.

## Writing
<!-- keys: M-w M-o -->
| Key | What it does |
| :-- | :-- |
| Alt+W | Writes the buffer to its file, or the marked block to a file. |
| Alt+O | Changes the name the buffer is written to. |

Only a buffer you have changed is written, as in BRIEF: for one you haven't, or have undone back to the text as it was saved, Alt+W
says "File has not been modified -- not written.", and leaves the file as it is, also the trailing spaces and empty lines that
saving would remove. A buffer whose file was deleted by another program is written, so that Alt+W brings the file back.

A buffer without a file asks for a name first ("Write as:"), and the syntax follows the name; not that of a file another buffer
has.

With a marked block, Alt+W asks for a file's name and writes the block there instead (not a column block).

When a file of that name exists, both ask whether to overwrite it: y replaces it, n and Esc write nothing. See
[Saving](files.md#saving) for how Blite writes files.

Alt+O's name is the one the buffer is written to from then on. It must not be the name of a file that exists. In a read-only buffer
it works too, and the buffer can then be changed, as the new name is a file of its own.

## The file's name
<!-- keys: M-f -->
Alt+F shows the buffer's full file name on the status line. The window's title shows it too, followed by `*` when the buffer is
modified: `~/TEST.md*`. Your home folder is shown as `~` there and in the buffer list, so that a file outside it stands out.

## Backups
<!-- keys: C-w -->
Ctrl+W toggles backups while Blite runs; so does F10 `backups on|off`, and `--backups` or `backups = yes` starts with them on.
They are off by default.

With backups on, the first save of a file in a session also keeps the old file as `.bak` next to it: `foo.c.bak`.

## Exiting
<!-- keys: M-x C-x -->
| Key | What it does |
| :-- | :-- |
| Alt+X | Exits Blite, asking first about modified buffers. |
| Ctrl+X | Writes all modified buffers and exits. |

Alt+X asks `2 buffers have not been saved. Exit [ynw]?`, where y exits without saving them and w writes them first.

In a project, Blite keeps its buffers and windows in the session when it exits: see [Sessions](settings.md#sessions).
