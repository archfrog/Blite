# Other keys

## Keystroke macros
<!-- keys: F7 S-F7 F8 -->

F7 starts remembering keystrokes (`Defining keystroke macro.`), and F7 again stops (`Keystroke macro defined.`). Shift+F7 pauses
and resumes the remembering. F8 plays the keystrokes back. The status line shows `Rec` or `Paused` while F7 is on. There is one
keystroke macro, which lasts while Blite runs.

## A shell
<!-- keys: M-z -->

Alt+Z suspends Blite and starts a shell in the folder of the current file; type `exit` to return. The shell is `$SHELL` on Linux;
on Windows it is the one Blite was started from, such as PowerShell, or else `cmd.exe`. Files that changed meanwhile are read
again; for modified buffers, Blite asks.

## The version
<!-- keys: M-v -->

Alt+V shows Blite's version on the status line.

## What Blite doesn't do
<!-- keys: M-p F9 M-F10 -->

These keys of BRIEF only say that Blite doesn't do what they did:

| Key | In BRIEF |
| :-- | :-- |
| Alt+P | Print the block or the buffer; use Alt+W to write the block to a file |
| F9 | Load a macro file; Blite has no macro language, on purpose |
| Alt+F10 | Compile the buffer; F10 `run make` runs a build |
