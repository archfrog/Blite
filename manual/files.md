# Files on disk
## Unicode and line endings
Files are read as UTF-8, including combining marks, and double-width CJK and emoji are laid out correctly. A file that is not valid
UTF-8 is read as Latin-1 and written back byte for byte. A UTF-8 BOM and a missing final newline are kept too.

Latin-1 holds only the first 256 characters, so when such a buffer gets others, such as `€`, saving asks whether to save it as
UTF-8 instead; no saves nothing. Writing a marked block asks the same, and a recovery file is then kept in UTF-8.

Every line keeps its own line ending, LF, CRLF or CR, so a file with mixed line endings is saved with each of them as it was; Blite
says so when it opens such a file. CR LF, LF alone and CR alone all end a line.

A new line, from Enter, pasting or wrapping, gets the ending of the line it is made from; two lines joined into one keep the lower
one's. Undo brings back every ending as it was.

A new file gets LF, or CRLF on Windows, unless `--line-ending` or `line_ending = lf`, `crlf` or `cr` in the
[settings](settings.md#settings) says otherwise; so does a file without any line ending.

The status line shows the encoding (`UTF-8`, `UTF-8 BOM` or `Latin-1`) and the line endings: `LF`, `CRLF`, `CR`, or `MIXED` when
the lines have more than one kind.

F10 `line_ending lf`, `line_ending crlf` or `line_ending cr` gives every line of the current buffer that ending, as one change that
Alt+U undoes (`crlf on` and `crlf off` also work).

## Saving
Saving never leaves half a file. Blite writes the text to a new file in the same folder, flushes it to the disk, and then puts it
in the old file's place in one step, so that a full disk, a power cut or a crash leaves either the old file or the new one. The
file keeps its permissions, owner and extended attributes (on Windows its attributes and security), and a link to it stays a link.

A file with several names (hard links), or in a folder where Blite may not create files, is written in place instead, as most
editors do then. On a network share, Windows may not tell Blite that a file has several names: only the name you save then gets the
new text, and the others keep the old one.

When a save fails, as when the disk is full or the file may not be written, a popup in the middle of the screen says why, so that
it is not missed; only Enter and Esc close it, so that typing can't by accident. Enter asks for another name to save the buffer
under, as Alt+O does and as BRIEF did; keeping the name tries the same one again. Esc leaves the buffer modified. Alt+X with w
doesn't exit then. Writing a marked block that fails gets the popup too; other errors stay on the status line.

The reasons read the same on Linux and Windows, such as "Permission denied" and "File in use by another program".

A call to the system that fails without a command to report it, such as closing a file after reading it or flushing a folder after
a save, also gets a popup, which names the call and the place in Blite's source: please report it, as it is likely a bug in Blite
or a problem with the system. What fails before Blite has taken over the screen, or after it has given it back, is written in the
terminal instead.

## Trailing spaces and empty lines
Spaces and tabs at the ends of lines are always shown on a green background, also with syntax coloring off. With
`--strip-trailing` or `strip_trailing = yes` (F10 `strip_trailing on|off` while Blite runs), saving removes them, except in
Markdown files, where two trailing spaces are a line break, and diff or patch files, where an unchanged empty line is a single
space.

Saving also removes empty lines at the end of the file, except in diff and patch files. The last line keeps its line ending, and
lines with only spaces and tabs count as empty if `strip_trailing` is on too. This is on by default: `--no-strip-empty-lines`,
`strip_empty_lines = no` or F10 `strip_empty_lines off` turns it off.

Undo (Alt+U) brings both back into the buffer. As Alt+W writes only a changed buffer, a file you haven't changed keeps them.

## Read-only buffers
Read-only buffers show `RO` on the status line, the others `RW`. Nothing changes a read-only buffer or saves it; you can still
move, search, mark and copy, and write a marked block to a file.

Alt+O gives a read-only buffer another file to be saved to, and the buffer can then be changed and saved, as that is a file of its
own.

`--readonly` (`-r`) opens the files named after it on the command line read-only, until `--writable` (`-w`, also `--no-readonly`):
`blite -r old.c -w new.c` views `old.c` and edits `new.c`. `-r` in `BLITE_FLAGS` comes before every file, so it makes them all
read-only unless `-w` follows. A file you may not write opens read-only by itself, also after `-w`, which only undoes `-r`;
Blite then says so.

F10 `read_only off` makes the current buffer writable and `read_only on` makes it read-only; a modified buffer must be saved first.

## Files changed by other programs
When another program changes a file that is open in Blite, Blite reads it again at once, and the cursor stays on its text. A buffer
you have changed yourself is not touched: Blite tells you on the status line, and asks whether to reload it when you come back to
Blite's window or from the Alt+Z shell, or save it. Alt+U takes any reload back.

A file that has been deleted is reported, and its buffer keeps the text.

A file made read-only by another program (`chmod a-w`, `attrib +r`) makes its buffer `RO`, and one made writable again makes it
`RW`, with a message for each. A buffer you have changed stays `RW`, so that you can go on typing, and Blite tells you to save it
under another name (Alt+O), as saving it there fails. A buffer you made read-only yourself (`-r`, F10 `read_only on`) stays so.

`--no-auto-reload`, `auto_reload = no`, or F10 `auto_reload off` turns this off.

Blite cannot be told of changes on some network drives, nor under WSL of files on the Windows drives (`/mnt/c`); it looks at those
when you come back to its window, if the terminal reports that. Most do, but tmux only with `set -g focus-events on`, and the Linux
console not at all.

## Recovery files
When Blite is stopped from outside with changes that are not saved, it keeps them in recovery files: when its terminal window is
closed, an ssh connection drops, the system shuts down, or its console window is closed on Windows. It also writes them after 30
seconds without a key, which covers crashes and power cuts too, as BRIEF's autosave did; `--autosave N` (or `autosave = N`) sets
another time, and `off` turns it off. The file itself is never touched: you still save it yourself.

If a recovery file can't be written, a popup says so once; Blite keeps trying, and until one has been written, says so only on the
status line.

When Blite opens a file that has one, left by a Blite that is no longer running, it asks in a popup: "TEST.md has unsaved changes
from 2026-12-21 00:31. Restore them?" y puts the changes into the buffer (Alt+U takes them out again), n asks again next time, and
d deletes them. Esc is n, so that nothing is lost, and Enter answers nothing, so that a key pressed out of habit can't.

Text of buffers without a file is offered when Blite starts.

A recovery file is deleted when its buffer is saved, when you delete the buffer, and when you exit Blite yourself, also if you
chose not to save.

The files are kept in a private folder: `~/.local/state/blite/recovery` on Linux (`$XDG_STATE_HOME/blite/recovery` if that is set),
`%LOCALAPPDATA%\Blite\recovery` on Windows.

## Long paths on Windows
Blite opens and saves files in folders of any depth, also where the path (the folders and the file's name together) is 260
characters or more, such as deep inside `node_modules`. Most programs can't: Windows refuses such paths unless long paths are
turned on, so we recommend turning them on anyway, as Git, npm and many other programs need it. It takes an administrator once,
in a Command Prompt run as administrator:

```
reg add HKLM\SYSTEM\CurrentControlSet\Control\FileSystem ^
    /v LongPathsEnabled /t REG_DWORD /d 1 /f
```

Then restart Windows. Only one thing in Blite needs it: F10 `cd` into such a folder (otherwise it says "File name too long").

Command Prompt and Windows PowerShell can't work in such a deep folder even then ("The current directory is invalid"), so start
Blite from a folder higher up with the file's full path, or with Open with in File Explorer. F10 `run` can't run commands there,
and Windows starts no shell in such a folder, not even PowerShell 7, so the Alt+Z shell can't start in the folder of a file there;
Blite says so. Linux has no such limit.
