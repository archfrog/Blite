# Changelog
## Blite 2.3.0 (2027.01.02) C99
- The buffer list has two spaces between a name and its folder, as one was easy to miss.
- Blite's one-line description is now "a supercharged, portable BRIEF-style console editor in a single file", in `--help`, Alt+V
  (without "in a single file", to fit 80 columns), the README, the manual and the AUR, .deb and .rpm packages.
- On Windows, Tab completes a folder with the separator typed last: `src/di` and Tab gives `src/dialogs/`, no longer
  `src/dialogs\`, so that `/` alone can be used everywhere (`\` if none was typed). What Blite shows still uses `\`.
- F10 `run` shows the command's output on Blite's own screen (the terminal's alternate screen), so that the screen Blite was
  started from is left as it was: before, the output was written there, and the terminal showed it when Blite ended. Alt+Z's shell
  still goes to that screen, where the user's session goes on.
- The empty "[No file]" buffer of a start without files goes away when Alt+E (or F10 `edit_file`) opens a file in its place, as
  long as nothing was ever put in it and no other window shows it; before, it stayed in the buffer list.
- A list too long for the screen (Ctrl+G, Alt+B, the Tab lists, the help's menus) leaves one row or column of text on every side,
  inside the title row, the borders and the status line; before, it had none above it and, without borders, two below and at the
  sides.
- A Tab with nothing more to complete opens the list anyway, with the name selected: in a folder with only one file, its list and
  `../` could not be reached before. Tab after `..` adds the separator, as after other folders.
- Tab after a wildcard pattern at Alt+E and the other questions about files (`*.c`, `src/ma*`) lists the files it matches, to
  choose from, or completes the only one; before, it said "No matches." although Enter opened them.
- The status line always shows `Alt+H=Help` as its first field, so that new users find the help; the message at the start is now
  only Blite's version. A narrow screen, or a long message, leaves it out first, before the syntax.
- Fixed on Linux: in rxvt-unicode (urxvt), which sends Alt with a function key or an arrow as Esc followed by the key's own
  sequence, Alt+F1, Alt+F2, Alt+F5 and Alt+F6 typed part of that sequence, such as `[12~`, into the text instead of doing their
  work. Esc before a whole key's sequence is now Alt with that key.
- The manual (the help, Alt+H) is easier to scan: every section with keys starts with a table of them, one row per function, and
  each paragraph below it is about one feature. The quick reference has one function to a row too.
- The help (Alt+H) grows wider on a wide screen for a table or code that needs it, up to the screen less two columns on each side,
  so that the examples in "Go to a line or a routine" take one line each; the rest of the section is then wrapped to that width
  too.
- F10 `reform` no longer leaves lines wider than the margin when a word that may not start a line (`-`, `+`, `*`, or one without
  letters, which could be a rule such as `----`) falls at its end: it goes down with the word before it (`keypad's + - *`). Before,
  it stayed on the line, past the margin.
- The current window's title is yellow (orange on the `light` theme, bold and underlined on `mono`), so that the current window is
  seen at once: its double line alone could be hard to see, as in urxvt. BRIEF 3.1 had a color of its own for it too.
- Cutting (Keypad −, Shift+Del) says "Line cut to scrap." and "Block cut to scrap.", like "Block copied to scrap.": "deleted", as
  before, sounded as if the text were gone. BRIEF 3.1 said "Line cut to scrap." too, and "Block deleted to scrap." for a block.
- The buffer list (Alt+B) has two spaces between a buffer's number and its name, and a modified buffer's `*` right before the name
  (`3) *notes.txt`), where it is easy to see in a long list. Before, there were three, with the `*` in the middle one.
- The buffer list (Alt+B) shows each buffer's folder after its name, not its whole path, which repeated the name and took the room
  that long folders need (`3) *notes.txt  ~/notes`); typing a `/` still searches the whole path. The name is the full path's, so on
  Windows a file given by its short name (`SOME_L~1.TXT`) is listed by its long one, as in the title.
- F10 `reform` reformats the text between fences whose language is `md` or `markdown` as Markdown, keeping its headings, lists,
  tables and fences, and that of `text` and `txt` fences as plain paragraphs, so that a document quoting Markdown can be made
  narrow enough for GitHub. Other fences, those without a language too, still hold code and stay as they are.
- A path too long for the buffer list (Alt+B) or for the status line is shortened as in the window's title, with `…` for folders in
  the middle (`~/…/src/main.c`), so that its end, which tells files apart, stays in sight. Before, the buffer list cut it at the
  frame, and messages that show a path (Alt+F, F10 `cd`, Alt+R's "doesn't exist", "already exists. Overwrite it?") ran off the
  line, taking the rest of the message with them.
- Error messages give the same reason on Linux and Windows, in the same words: "Permission denied", "No space left on device",
  "File in use by another program", and so on. On Windows, many said only a number before, such as "cannot write C:\a.txt (error
  32)", and F10 `cd` to a missing folder said "Could not find a part of the path"; the Linux builds, too, worded some errors
  differently (the release builds use another C library). An error not in Blite's list gets the system's own text, on Windows with
  its number.
- Alt+W writes only a buffer that was changed, as BRIEF did: for one that wasn't, or was undone back to the text as saved, it says
  "File has not been modified -- not written." and leaves the file as it is (the buffer list's Alt+W: "Buffer not modified.").
  Before, it wrote every time, and so also removed the trailing spaces and empty lines of files nobody had changed. A buffer
  without a file still asks for a name, and one whose file was deleted on disk is written back.
- F10 `run` runs the command with your own shell (`$SHELL`), as if typed at your prompt: bash and zsh start as an interactive
  shell, so that your settings (`~/.bashrc`), aliases and variables are there, and fish and csh read theirs anyway. Before, it used
  `/bin/sh`, which knows none of them (`system()` does the same). With bash, Ctrl+C on a line of several commands gives exit status
  1 instead of "The command was stopped", as bash exits with it; the manual says so.
- F10 `run`: keys typed while the command runs that it doesn't read are dropped when it ends. Before, Blite read them afterwards,
  so that text typed while `make` ran was typed into the buffer, and on Windows a Ctrl+Z zoomed the window.
- Fixed on Windows: Ctrl+Break ended Blite (writing recovery files for modified buffers); it is now ignored, also in the Alt+Z
  shell and F10 `run`, where it stops only the command, as Ctrl+C does.
- Fixed on Windows: Ctrl with the left Alt typed nothing where AltGr types a character (`@`, `{`, `€` on many European
  layouts), though Windows and its other programs take it for AltGr, as keyboards without AltGr need. Now it types them, except
  Ctrl+Alt+1 to 9 in Windows Terminal, which keeps them for switching tabs (the manual says so).
- Fixed on Windows: a name Windows keeps for a device (`CON`, `NUL`, `PRN`, `AUX`, `COM1`, `LPT1`, in any case, also with an
  extension) was taken for a file: opening `con` said that it "doesn't exist or can't be reached", and on Windows 11 `aux.txt`
  became a file that Windows 10 can't open. Blite now refuses them wherever it asks for a file, naming the device as DOS did: "CON
  is a device in Windows, not a file."
- Fixed on Windows: an emoji or another character beyond U+FFFF became two `�` when it was typed over SSH or pasted with the
  console window's own Paste (Windows delivers it there as two Alt+keypad entries, one for each half of its UTF-16 surrogate pair,
  and Blite took each half on its own). In a file's name at Alt+E too.
- On Windows, Blite opens, saves, watches and lists files whose path is 260 characters or longer, also where long paths are not
  turned on in Windows (which takes an administrator): it hands such paths to Windows in their `\\?\C:\...` form, which works
  everywhere. Where they are turned on (the manual's "Long paths on Windows" says how), F10 `cd` can go into such folders too, as
  blite.exe now says in its manifest that it can use them. A file that File Explorer hands over in the `\\?\` form is taken as
  `C:\...`, so that the title, the buffer list and Tab at Alt+E work, and it is the same buffer as the file opened by its plain
  name. F10 `run` and the Alt+Z shell say that they can't start in such a folder, instead of running somewhere else.
- Fixed on Windows: a file given by its short name (NTFS's 8.3 names, such as `C:\BLITE\FOLDER~1\DEEP.TXT`, which File Explorer
  hands over for a file in a deep folder) showed that name in the title and the buffer list, and opened as a second buffer beside
  the same file opened by its long name. Blite now uses the long names.
- A buffer without a file that was typed into and emptied again no longer gets a recovery file, so the next start doesn't ask
  about a buffer that holds nothing.
- The 16-color themes can be read in every terminal: several colors could hardly be seen with some terminals' own palettes, such as
  `#include` and numbers in `brief`, comments and keywords in `light`, and the help's headings and code. Each theme now uses only
  colors that keep a clear contrast under the common palettes (the Linux console, xterm, GNOME, Windows), and bright colors are
  written as such, not as bold, which some terminals don't show bright. `light` has a white background in 16 colors too. The
  256-color themes are unchanged.
- Fixed on Linux: typing `O` or `[` and certain letters within 1.5 seconds after Esc and another key (`OQ`, `OA`, `[A`) could
  be taken for a key, such as F2 or Up, and the letters were lost. Only the very next key after Esc is now waited for as the
  late rest of a key sequence (slow connections).
- The buffer list and the routine list show the text typed to filter them in the title too ("Buffer List (filter: d)"), so that
  a filtered list isn't taken for one that lost buffers, as a plain D (BRIEF's key for deleting) is typed into the filter.
  The hint on the status line then says `Bksp=unfilter`; Alt+H's Keys popup, which has the room, spells it out as Backspace,
  also in the help.
- A file name without a folder (or `../x`, or a wildcard such as `*`) at Alt+E, Alt+R, Alt+W, Alt+O and F10 `edit_file` and
  `del` is in the folder of the current buffer's file, and Tab lists that folder; before, it was in the folder Blite was started
  in, so a block written with Alt+W could end up far from the file. Alt+O fills in the file's name alone. A buffer without a file
  still uses the current folder.
- Every line keeps its own line ending, so a file with mixed LF, CRLF and CR is saved as it was read; 2.2.1 made them all CRLF.
  CR LF, LF and CR all end a line in every file (a lone CR was a character in a file with LFs). New lines get the ending of the
  line they come from, undo and redo restore endings exactly, and the status line shows `MIXED` for more than one kind; F10
  `line_ending` converts every line as one undoable change. `--line-ending lf|crlf|cr` (`line_ending`) decides what new files,
  and files without any line ending, get: LF, or CRLF on Windows.
- A file in a folder that doesn't exist (also a network share or drive that isn't there) opens no buffer, as it could never be
  saved: an error popup says so, for the files named at the start and at Alt+E. Before, it became a new file.
- Errors that put text at risk are shown in a popup that only Enter and Esc close: a save that fails (Enter then asks for
  another name and saves again, as BRIEF did), a marked block that can't be written, a file that can't be opened, and an
  autosave that can't write a recovery file. The question whether to restore a recovery file is asked in such a popup too;
  only y, n, d and Esc answer it. Alt+O now works in a read-only buffer: the new name is a file of its own.
- Failed system calls that nothing else reports (closing a file, flushing a folder after a save, restoring a file's attributes on
  Windows) are shown in the error popup, with the call and its place in the source, and a request to report them. Blite refuses to
  start when the terminal's raw mode can't be set, and output that can't be written (`blite --version > /dev/full`) gives exit
  status 2. F10 `run` no longer says "exit 0" when the command's status couldn't be read.
- Line and column blocks keep their lines below the end of the file, as in BRIEF: they are copied, cut and written as empty
  lines, and a block entirely below the end is left alone by commands that change text (cutting one used to delete the file's
  last line). The cursor goes at most a window's height below the end, and no scrolling takes the end of the file out of sight.
- Up at a question skips an earlier answer equal to the one shown, so the first Up at F5 (which opens with the last pattern)
  now shows the one before it, and Down past the newest answer brings back what was there before the first Up (the answer
  filled in, or text begun to type) instead of emptying the question.
- Backspace works as in BRIEF in three more places: past the end of a line it goes to the line's end, a tab goes as a whole
  also with the cursor inside it (it was split into spaces), and in overstrike the line's last character is deleted instead of
  leaving a trailing space. At the start of a line it still joins the line to the one above, which BRIEF didn't.
- Alt+R says why a file can't be read: "notes.txt doesn't exist.", "old/notes.txt can't be read: the folder old doesn't
  exist.", "old is a folder." or the system's reason, as F10 `del` does; before, it only said "Unable to read". F10 `syntax`
  with a name it doesn't know says "Tab lists the syntaxes." instead of listing about a hundred names that didn't fit.
- Backups (`.bak`) and marked blocks written with Alt+W are saved the way files are: to a new file that replaces the old one
  only when it is complete. A full disk left a half-written backup or block file before, and had already emptied an earlier
  backup, or a file that the block was to replace.
- A recovery file that can't be deleted after a save is reported, like every other failed system call; it was ignored.
- A paste right after Alt+Q says "A paste can't be quoted." instead of vanishing without a word.
- Alt+W no longer overwrites an existing file without asking: "Write as:" (in a buffer without a file) and writing a marked
  block ask "old.txt already exists.  Overwrite it [yn]?", and only y replaces the file. "Write as:" also refuses the name of a
  file that another buffer has, as Alt+O does. Before, the old file was lost.
- F10 `del` says when the file it is given doesn't exist, or its folder doesn't (`nope.txt doesn't exist.`), where it said "File
  deleted.".
- Alt+G says when a line is past the end (it goes to the last line), or "Invalid number specified." for what isn't a line
  number, as in BRIEF; a huge number no longer wraps around to line 1.
- An empty answer ends a command, as Esc does: Alt+O with its name left as it is, and an emptied F5 or F6 question, no longer
  go on. An empty replacement in F6 still deletes the matches.
- The routine list (Ctrl+G) shows each routine's line number, its name, a little brighter, its parameters and `→` with the
  type it returns, then its modifiers in brackets, such as `[static, proto]`. In C and C++ it also lists typedefs and
  prototypes, and functions whose type starts with `const`. Typing filters the list by the names, ignoring case.
- Typing filters the buffer list (Alt+B) the same way, by the names, or by the paths once a `/` is typed.
- Paths in the home folder are shown with `~` in the window title, the buffer list and Alt+F: `~/notes/TODO.md`, or
  `~\notes\TODO.md` on Windows. As before, `~` can be typed on Windows too, for the user's profile folder (`%USERPROFILE%`),
  with `~/` or `~\` alike: at the prompts, on the command line (where `cmd.exe` leaves it to Blite) and in the configuration
  files. `~` is the home folder only alone or before a separator: `~notes.txt` is a file of that name.
- F10 `tabs` takes uneven tab stops, as in BRIEF: `tabs 5 9 20` gives 5, 9, 20, 31, 42 and so on; without columns it asks
  for one stop at a time. F10 `tab_width N` sets the distance between the stops. Both say where the stops are. The session
  keeps a buffer's stops, and `-t` is short for `--tab-width`.
- `-r` makes only the files named after it read-only, and `-w` (`--writable`, also `--no-readonly`) ends it: `blite -r old.c
  -w new.c`. A file made read-only or writable by another program (`chmod`, `attrib`) changes its buffer's `RO` or `RW`.
- The F10 commands that change a setting have the setting's name (`use_tabs`, `auto_indent`, `syntax_coloring`); the old
  names still work. `--restore-session` and `--no-restore-session` are the options' long names.
- The help: Alt+H in every popup shows its keys, one a line, in a small Keys popup, and every popup writes its keys as
  `key=action`, such as `Esc=close`. Esc in the help goes back one step, from a page to its menu, or from key-specific help
  to its question. The manual's code blocks are shown line by line.
- Error messages are white on red in every theme, also `brief` in 16 colors, where they were red on the cyan status line.
- Keys: in rxvt and urxvt, Shift+F5, Shift+F6 and Shift+F7 (search again, translate again, pause), Shift+arrows, Ctrl+arrows,
  and Shift+Ins, Shift+Del, Shift+Home and Shift+End now work; on the Linux console, the shifted F keys are read as its
  keymap sends them. Modifiers sent as `ESC O 1 ; 5 P` are read right (that was Ctrl+Alt+F1, not Ctrl+F1). Key-specific
  help calls Ctrl+Space by its name.
- Blite calls itself "a BRIEF-style portable console editor" in `--help`, Alt+V and the packages' descriptions.
- For contributors: braces only where a body needs them, with astyle and `make style` (also lines of at most 131
  characters); a new suite, `t_keys`, and tests for wildcards, the commands no test ran, the manual's and the syntaxes'
  checks, and the regex engine's backreferences against .NET. The tests pass with any umask, refuse to run as root, stop a
  suite that hangs, and keep each run in a folder of its own, so that two runs at the same time don't disturb each other. The
  sanitizer runs report memory leaks of the Blites that the tests end, which they couldn't before, and the tests no longer fail
  at random when run over SSH, where Blite waits longer after Esc.

## Blite 2.2.1 (2026.12.24) C99
- Saving a Latin-1 file no longer writes `?` for the characters Latin-1 can't hold, such as `€`: it asks whether to save the file
  as UTF-8 instead, and saves nothing if not. Writing a marked block asks the same, and recovery files keep such text in UTF-8.
- Opening a file with mixed line endings, where saving gives every line CRLF, says so: "Mixed line endings in a.txt: saving makes
  them all CRLF (3 lines end in LF)." It changed them without a word before.
- Windows: pasted text that starts with Enter or Tab, such as indented code, or a later part of a long paste, is pasted as it is.
  It was typed key by key, so Enter indented the next line and the code's own indentation came on top of it.

## Blite 2.2.0 (2026.12.22) C99
- F10 `reform`, as in BRIEF, reformats the marked paragraphs or the current one, so that the lines end before the ruler, at the
  column given (`reform 100`) or at column 70. It knows comments, lists and quotations, and leaves tables, code and headings in
  Markdown alone.
- The help (Alt+H) is new and works as BRIEF's did: a menu of topics, a menu of each topic's sections, and pages that scroll,
  with links to follow (Tab, Enter, Backspace) and Keypad minus back to the menu. The bottom of a page's frame lists the keys it
  describes. "Key-specific help" asks for a key and shows what it does. The pages are the files of the new `manual` folder, in
  Markdown, so that they are also the manual on GitHub: thirteen pages, from the quick reference (the old Alt+H list) and every
  key to the settings and sessions. `--check-manual` reports links that lead nowhere and keys the manual doesn't describe.
- README.md is short now: what Blite is, installing it, and where the manual is. What it said about using Blite is in the
  manual, and building, the tests, the source map and Blite's story are in the new CONTRIBUTING.md.
- Alt+Right and Alt+Left go to the matching bracket, `(`, `[` or `{`, or to the brackets of the pair the cursor is in, as in
  brief.el. Brackets in strings and character literals don't count. Alt+arrows no longer change windows (F1+arrow and Shift+arrow
  still do), and Alt+Up and Alt+Down do nothing for now.
- F10 `run` runs a command, such as `run make`, with the system's shell in Blite's current folder, and puts what it writes into a
  read-only buffer called "(run: make)", the same one each time. The terminal shows the output meanwhile, as for Alt+Z, and
  Ctrl+C stops the command.
- F10 `wrap` (BRIEF's `wp`) wraps the lines while typing, in the current buffer: a word typed past the margin reformats the
  paragraph as `reform` does. The margin follows the ruler, or is 70 without one; `wrap 60` sets it. The session keeps it.
- Every list is only as wide as its contents and title need, at least 20 columns, as the help's menus are: the buffer list (Alt+B),
  Go to routine (Ctrl+G), and the lists of Tab at the questions, such as Alt+E's file navigator. They were at least 76 columns
  wide. A help page is no taller than its text, and Go to routine's line numbers are only as wide as the largest one.
- In the buffer list (Alt+B), a letter selects the next buffer whose name starts with it. The commands are now
  Alt+E (or Enter), Alt+D (or Del or Minus) and Alt+W, not BRIEF's plain E, D and W.
- The home page is now <https://brief-editor.org> (in `--help`, `--version`, the help and the packages); the source code stays on
  GitHub.
- Windows: Ctrl+C in the Alt+Z shell no longer stops Blite (it wrote recovery files and exited); it is for the shell's program.
- A very long answer at a prompt, such as a line of 100,000 characters put into the search prompt with Ins, no longer makes Blite
  stop for seconds at every key.
- Undo (Alt+U) takes back cursor moves and marks too, as in BRIEF, and not only changes to the text: after Alt+M, Down and Down, it
  moves the cursor up twice and then removes the mark. So you can look at another place in the file and undo your way back. The
  latest moves are undone one at a time, older ones five at a time. Redo (Ctrl+U) brings all of it back. Unlike in BRIEF, moving
  the cursor after an undo doesn't lose what can be redone; only a change to the text does.
- Redo puts the cursor where it was after the command, and not always at the end of the changed text.
- Undo and redo work for cursor moves and marks in read-only buffers.
- The cursor is easy to see on marked blocks, search matches and at the prompts: it is black on light colors there, as it was in
  DOS. It was always white in the `brief` and `dark` themes, almost the same as the colors below it.
- Search and translate show the match in line and column blocks too. The block hid it before.

## Blite 2.1.0 (2026.12.21) C99
- Space moves the text of a column block (Alt+C) one column to the right, on all its lines, and the block with it. Before, the
  space only went into the line with the cursor.
- After pasting columns, the cursor is on the line below them, in the same column, as in BRIEF, so that they can be pasted again
  at once.
- The cursor goes below the end of the file, as in BRIEF: Down goes on below the last line, and PgDn a page below it. Only moving
  there doesn't change the file; typing, Tab or pasting there adds the empty lines up to the cursor. Pasting columns into the last
  line no longer adds an empty line for the cursor.
- The cursor stops blinking in virtual space (past the end of a line, inside a tab and below the end of the file), so that you see
  where typing would first add spaces or lines. BRIEF changed the cursor's shape there. On the Linux console, whose cursor always
  blinks, the cell around it turns light gray instead.
- The overstrike cursor is a full block in the Windows and Linux consoles too, as in BRIEF; it was a half block there.
- In Windows Terminal, the cursor is an underline for insert and a block for overstrike; before, it was always the shape of the
  terminal's profile, a vertical bar by default. The underline is thin there, as Windows Terminal draws it.
- Recovery files: when Blite is stopped from outside with unsaved changes (its terminal or console window is closed, an ssh
  connection drops, the system shuts down), it keeps them in recovery files in a private folder, and offers them back when the file
  is opened again. It also writes them after 30 seconds without a key, as BRIEF's autosave did; `--autosave N` (`autosave = N`)
  sets another time, and `off` turns it off. Before, such changes were lost.
- Saving no longer empties the file before writing it: Blite writes a new file next to it, flushes it to the disk, and puts it in
  the old file's place in one step. A full disk, a power cut or a crash while saving now leaves the old file whole, where before it
  could leave half a file. Permissions, owner, extended attributes and links are kept.
- The `.tar.gz` and `.zip` archives have their files at the top, with no folder around them, so they unpack where you want
  them. The text files in them are no longer marked as executable.
- `SYNTAXES.md`, with the notices of the authors of the syntax files, is now `LICENSE-SYNTAXES.md`, next to `LICENSE`.
- Saving no longer keeps the old file as `.bak` unless asked to: `--backups`, `backups = yes` in a `[settings]` section, or
  Ctrl+W or F10 `backups on` while Blite runs. Before, backups were on by default, as in BRIEF.
- Packages for Debian and Ubuntu (`.deb`) and for Fedora and openSUSE (`.rpm`), for x64 and ARM64, and for Arch Linux and its
  derivatives on the AUR: `blite-bin`.
- The settings in `blite.cfg` and `.blite.cfg` are now written with `_` instead of `-`, as the F10 commands are: `tab_width = 4`.
  The old names still work. The options on the command line keep their `-`. The settings also take `on` and `off` for `yes` and
  `no`.
- The scrap is now shared with the system's clipboard: text copied or cut in Blite can be pasted in other programs, and Ins pastes
  what was copied last, also in another program. On Linux this needs `wl-clipboard` (Wayland) or `xclip` (X11); without them, many
  terminals can still be given what is copied. `--no-clipboard`, or `clipboard = no` in a `[settings]` section, turns it off.
- Tab at a question about a file opens a list to choose from when several names match; before, they were only shown as text.
  Typing more of the name shortens the list.
- That list of files is a navigator, as a panel of Midnight Commander: choosing a folder shows what is in it, and `../` at the top,
  or Backspace with no letters typed, goes to the folder above, with the one you came from selected. Left and Right do the same as
  Backspace and Enter there, so the hand can stay on the arrow keys. Enter on a folder with nothing in it puts the folder into the
  answer. Choosing a file in Alt+E or Alt+R opens or reads it at once, without a second Enter; the questions that write a file
  still wait for Enter.
- Tab also completes the F10 commands and what can follow them, such as themes, syntaxes and file names. F10 and then Tab lists
  all commands with what they do.
- Fixed: Tab after a lone `~` in a file name did not work.
- Ctrl+Left, Ctrl+Right, Ctrl+Backspace and Alt+Backspace also stop at punctuation, as BRIEF does in C files; before, they
  skipped it. A run of punctuation, such as `->`, `]++;` or `----`, is one stop. On the last word of the file, Ctrl+Right stays
  where it is, as in BRIEF, instead of going to the end of the line.
- Tab characters can be shown, as an arrow and dots up to the next tab stop: `--show-tabs`, `show_tabs = yes` in a `[settings]`
  section, or F10 `show_tabs on` (off by default).
- The line with the cursor is highlighted, in 256 colors: `--no-highlight-line`, `highlight_line = no` in a `[settings]` section,
  or F10 `highlight_line off` turns it off.
- Saving the session keeps the permissions and attributes of `.blite.cfg` (such as hidden on Windows), and a link to it stays a
  link. A project file you may not write is no longer replaced: Blite reports it when it exits.
- F10 `sort` sorts the marked lines, or the whole buffer if nothing is marked; with a column block by the text in its columns.
  `sort nocase` ignores case, and `sort reverse` sorts backwards.
- F10 `backups on` and `backups off` turn the `.bak` files on and off; a bare `backups` toggles the setting, as Ctrl+W does.
- F10 `auto_reload on|off` turns the reloading of files that other programs change on and off, as `--auto-reload` and
  `--no-auto-reload` do; a bare `auto_reload` toggles the setting.
- F10 `strip_trailing on|off` and `strip_empty_lines on|off` change the settings of `--strip-trailing` and
  `--strip-empty-lines` while Blite runs; a bare name toggles the setting.
- Saving removes empty lines at the end of the file, except in diff and patch files: `--no-strip-empty-lines`, or
  `strip_empty_lines = no` in a `[settings]` section, turns it off.
- On Windows, a file whose permissions don't let you write it is read-only in Blite, also when it doesn't have the read-only
  attribute, as on a Samba share. Saving never replaces such a file.
- C, C++ and C#: only the `#` of a preprocessor directive is red. Its name has the color of a keyword, and the rest of the line is
  colored as other code; the text after `#error`, `#warning`, `#region` and `#endregion` is colored as a comment. Before, the whole
  line was red.
- The hint below the list of routines (Ctrl+G) fits in 80 columns; its end was cut off.

## Blite 2.0.0 (2026.12.19) C99
This is the first public release of Blite with binaries: ready-to-run programs for Linux and Windows, on x64 and ARM64.

**The ARM64 programs have not been tried by hand**, as the author has no ARM64 computer at hand. The Linux one passes all the
automatic tests on a real ARM64 machine; of the Windows one it is only known that it starts and can read its syntax files.
Reports of how they work are welcome.

- **Blite is now under the GNU General Public License, version 3 or later** (the BSD 3-Clause License before), the license of the
  syntax files it comes with.
- **Blite is one file:** the syntax files are part of the executable, and the `nano-syntax` folder is no longer needed. On Linux,
  the files of an installed nano (`/usr/share/nano`) are not read anymore, so Blite colors files the same way everywhere.
- `--syntax-folder DIR`, and `syntax-folder` in the global `blite.cfg`, read a whole tree of nano syntax files, such as a newer
  nano's, before the built-in ones, so that the colors can be updated without a new Blite.
- New command-line options, GNU style: `--readonly`, `--new-session`, `--no-restore`, `--tab-width N`, `--ruler N`, `--theme NAME`,
  `--colors N`, and `--use-tabs`, `--auto-indent`, `--backups`, `--strip-trailing`, `--syntax-coloring` and `--restore`, each with
  a `--no-` form.  Only `-r` (`--readonly`), `-s` (`--new-session`), `-n` (`--no-restore`), `-h` and `-v` are short.  **The old
  options `-b`, `-t`, `-T`, `-y`, `-?`, `--mono` (use `--theme mono`) and `--no-session` (use `--no-restore`) are gone, and `-n`
  and `-s` mean something else**, also in `BLITE_FLAGS`.  A bad or missing value is reported.
- `--new-session` (`-s`) makes the current folder a project: it creates an empty `.blite.cfg` there, unless there is one.
- `--no-restore` (`-n`), or `restore-session = no` in a `[settings]` section, neither restores nor saves the session.
- A vertical ruler: `--ruler N` (also in `BLITE_FLAGS`) draws column N in a color of its own on every row, like nano's guide
  stripe, so you can see where to break long lines.  F10 `ruler N`, `ruler off` and `ruler` change and show it while editing.  In
  256 colors the text in the ruler column keeps its syntax colors; a marked block and the search highlight are drawn over it.
- The environment variable `BFLAGS` is now `BLITE_FLAGS`, so it cannot clash with other BRIEF-like editors; `BFLAGS` is no longer
  read.
- Projects: a folder becomes a project when you create the file `.blite.cfg` in it (`touch .blite.cfg`).  Blite uses the first one
  it finds in the folder it starts in or a folder above, so the project is the same anywhere in it.  Blite creates the file only
  when asked to with `--new-session`.
- A global configuration file, `~/.config/blite/blite.cfg` (on Windows `%USERPROFILE%\.config\blite\blite.cfg`), holds your own
  settings in a `[settings]` section: `tab-width`, `use-tabs`, `auto-indent`, `backups`, `syntax-coloring`, `ruler`, `theme` and
  `colors`.  Blite only reads it.
- Project settings: a `[settings]` section in a project's `.blite.cfg` overrides them for the project.  Settings are applied in
  the order `BLITE_FLAGS`, global file, project file, command line, each overriding the ones before.  Unknown settings and bad
  values are reported at start, named by their file.
- `[startup]` in the global `blite.cfg` names files to open at every start (`open = "~/notes/TODO.md"`), after the
  session's buffers and the command line's files.
- Paths in the configuration files use `/` on every system and `~` for the home folder.
- Comments may follow a value in the configuration files, as in `tab-width = 4  # comment`. A value with ` #` or ` ;` in it needs
  quotes.
- On Windows, your own syntax files are also read from `%USERPROFILE%\.config\blite\syntax`, ahead of the folder next to
  `blite.exe` and `%APPDATA%\blite\syntax`.
- Sessions are kept only for projects, in `.blite.cfg`; without the file Blite writes nothing.  At exit Blite rewrites only the
  session's sections, reading the file again first, so `[settings]` and any other section (also when changed while Blite ran) and
  the comments before the first section are kept.  A `.blite.cfg` Blite cannot read is reported and never written.
- A new session format: plain key = value sections with quoted paths, so any file name works, including names with tabs, quotes or
  backslashes.  The `.blite-session` files of 1.6 and earlier are not read, and are left alone.
- A session only records files inside its project folder and subfolders, and ignores paths in the file that lead outside them, so a
  project file that came with someone else's project cannot open other files.
- The session also restores the window layout (splits, sizes, each window's file and position, the current window and zoom) and the
  bookmarks.
- The session is always restored, also when you name files on the command line: they are added to its buffers, and the first one is
  shown in the current window.  Before, opening a single file replaced the session's buffers with it at exit.
- The session remembers only the open buffers.  It no longer keeps the cursor positions of closed files, so a deleted buffer is
  gone from the project file, which does not grow over time.
- The session file is written to a temporary file that then replaces it, so a failed save (a full disk, a read-only folder) leaves
  the old session intact; the failure is reported when Blite exits.  Buffers of the session that can no longer be read are reported
  at start.
- Files changed by other programs are read again at once, without polling (inotify on Linux, change notifications on Windows). If
  you have changed the buffer too, Blite tells you, and asks when you come back to its window or save. Alt+U takes a reload back,
  and the cursor stays on its text. `--no-auto-reload`, or `auto-reload = no` in a `[settings]` section, turns it off.
- A file opened by a relative name is saved where it was opened also after F10 `cd`; it was written to the new folder before.
- Alt+Z starts the shell in the folder of the current file instead of the one Blite was started in, which is still used for a
  buffer without a file.
- Windows: Alt+Z starts the shell that Blite was started from, such as PowerShell, instead of always CMD.EXE.
- Numbers too large for an `int` in `--tab-width`, `+N` and F10 `goto_line` are rejected instead of wrapping around.
- Keypad +, − and \* work in Alacritty and other terminals that support the kitty keyboard protocol, which Blite now turns on
  (only its first level, "disambiguate"). Alacritty sent the keypad's +, − and \* as plain characters before.
- Python: the text between two strings on a line is no longer colored as a string, as in `"bar" + os.sep + "biz"`.
- Trailing spaces and tabs are always shown on a green background: in every syntax, nano's included, in files without a syntax,
  and with syntax coloring off. It used to depend on the syntax file, and Markdown and many of nano's syntaxes had no such
  rule.
- Windows have borders on all sides, as in BRIEF: neighbors share them, and the current window has a double line all around.
  Alt+F1 turns them off and on; without them Blite looks as before, with only the titles and a line between side-by-side windows.
  `--no-borders`, or `borders = no` in a `[settings]` section, starts without them.
- The status line's fields have a new order, each followed by two spaces and without padding: `Ovr`, `Rec` or `Paused` while on,
  the syntax (new, such as `Markdown`), the encoding, the line endings, `RO` or `RW`, `Size` while a block is marked, `Line`, and
  `Char` (before: `Col`). The asterisk for a modified buffer is now only in the window title.
- While a block is marked, the status line shows its size in characters, and lines x characters for Alt+C blocks.
- The window title shows the file's full path instead of the name it was opened by, followed by `*` if the buffer is modified; a
  buffer without a file has no title instead of `[No file]`. A path too wide for the window keeps its first folder and the last
  ones that fit, with `…` in between.
- Saving can remove trailing spaces and tabs: `--strip-trailing`, or `strip-trailing = yes` in a `[settings]` section (off by
  default). Markdown and diff/patch files keep theirs. Alt+U undoes the removal in the buffer.
- Read-only buffers, to avoid changing documentation, logs and the like by accident: `--readonly` opens the files named on the
  command line read-only, files you cannot write open read-only by themselves, and F10 `read_only on|off` changes the current
  buffer.  The status line shows `RO` or `RW`, and the session remembers it (`read-only = true`, or `disk` when it is the file that
  is read-only).
- A buffer shown in a window can be deleted from the buffer list: the window shows the next buffer in the list, so you can hold D
  down to delete them all.  Blite asks about modified ones.  Deleting the last buffer leaves an empty one without a file, also with
  Ctrl+Minus.
- A file that holds only a single line ending is saved as it was, no longer as an empty file.
- Files with CR line endings (classic Mac OS) are read and written as such instead of showing as one long line; the status line
  and Alt+F say `CR`. F10 `line_ending [lf|crlf|cr]` shows or changes a buffer's line endings.
- C#: keywords have three colors instead of one: white for statements, light blue for declarations such as `public` and `static`,
  and golden brown for operators and queries such as `new` and `from`.
- A built-in syntax for TypeScript (`.ts`, `.mts`, `.cts`), with Ctrl+G; it knows template strings and regular expressions.
- The bundled syntax files are now those of GNU nano 9.4 (from 9.2): nano's own configuration files know its new options.
- Syntax coloring for some 80 more languages and file types, such as Kotlin, Swift, TOML, Dockerfile, nginx and Verilog, from
  Galen Guyer's collection <https://github.com/galenguyer/nano-syntax-highlighting>.
- Search (F5) stays inside a marked block if there is one, as translate (F6) does. Both lock the block: it stays the same when the
  cursor moves, so that it can be searched again, until the mark is removed. A search no longer extends a block.
- `--help`, `--version` and the Alt+H help show the address of Blite's home page.
- Esc removes the mark.
- Undoing a cut (Keypad −) or a deletion (Del) of a marked block brings back the mark too.
- Translate (F6) in a marked column block changes only the columns; it changed the whole lines.

## Blite 1.6.1 (2026.12.12) C99
- The status line shows an asterisk when the current buffer is modified, so it is visible even with window borders turned off
  (Alt+F1).
- The buffer list (Alt+B) lines up its columns for any number of buffers and any length of file name: the number and name columns
  are as wide as their widest entry.
- The built-in C syntax recognizes Emacs mode lines such as `-*- C++ -*-` and `-*- mode: c; tab-width: 4 -*-`.
- The bundled syntax files are now those of GNU nano 9.2 (from 7.2), which includes a syntax for apt's `sources.list` files.
- Added `make test` (Unix only), `make expected`, `make style`, `make generate` and `make unicode`.

## Blite 1.6.0 (2026.12.12) C99
- The status line shows the current buffer's encoding (`UTF-8`, `UTF-8 BOM` or `Latin-1`) and line endings (`LF` or `CRLF`) instead
  of a clock.
- The `-c` (24-hour clock) option is gone as the clock was removed.
- `Blite` no longer wakes up every minute to update the clock; it waits for input.
- Alt+F says `Latin-1` instead of `8-bit`.

## Blite 1.5.3 (2026.12.12) C99
- The project itself was renamed from `blite` to `Blite` to make it a name instead of a command: The executables remain `blite` and
  `blite.exe`.
- US English spelling throughout.

## blite 1.5.2 (2026.12.11) C99 ported from C# by Claude
- Mikael asked Claude to port the OOP C# version to C99 because C# has a hefty toll in either the size of the runtime or the size
  of the binary.
- blite is now written in C99: a port of the C# version 1.5.2 that behaves the same, with its own regular-expression engine. The
  executable is about 330 KB and needs no runtime.
- The Go to routine list (Ctrl+G) is colored with the buffer's syntax colors.
- The C99 version worked so well that I told Claude that it was the new main version so that the Go and C# versions were abandoned
  permanently.

## blite 1.5.2 (2026.12.11) C#
- This was the last version of blite in C#.
- TODO: Add the list of changes for this last version of blite in C#.

## blite 1.5.1 (2026.12.11) C#
- The Go to routine list shows declarations without their indentation, and is as wide as the screen allows.

## blite 1.5 (2026.12.11) C#
- 256-color support on Linux and Windows.
- Themes: `brief` (the default), `dark`, `light` and `mono`, chosen with `--theme` or F10 `theme`; `--colors 16|256` and F10
  `colors`.
- A built-in PHP syntax for color coding.
- nano's syntax files are bundled in `nano-syntax/`.

## blite 1.4 (2026.12.11) C#
- A bit of confusion about the version number, this version should be 1.6.
- Renamed from `bl` to `blite` (BRIEF Lite) to get a short, unique name.
- Wildcards in file names on the command line and in Alt+E.
- Go to routine (Ctrl+G) supported in all languages that `blite` supports.
- Sessions: the buffers of a folder are restored when blite starts there without file names (WORK IN PROGRESS AS MIKAEL HASN'T
  FINALIZED IT YET).

## bl 1.5 (2026.12.11) C#
- Rewritten in object-oriented C# from scratch by Claude because Mikael did not like the many Go-isms that existed in the directly
  ported C# code.
- Claude was specifically instructed to not use tuples, LINQ, and implicit usings. Furthermore, Claude was told to use one source
  file per type.
- Claude was happy to have v1.4 to compare against when rewriting everything.

## bl 1.4 (2026.12.11) C# (a direct port to C# from Go)
- Still named `bl` but ported from Go to C# by Claude because Mikael does not use Go himself, but he is fairly competent in vanilla
  C# (no LINQ).
- Slightly slower than the Go version just as expected.

## bl 1.3 (2026.12.11) Go
- Color highlighting aka color coding was added.  A number of languages were built-in (C#, C/C++, Go, Python, shell, Makefile,
  Markdown, JSON, XML/XHTML, Windows batch files, and PowerShell - the rest were borrowed from the [GNU Nano
  editor](https://www.nano-editor.org) so as to save time and not be stupid about this fairly complex feature. The GNU Nano syntax
  files can be copied from any updated system that has GNU Nano installed or taken from the source distribution available on GNU
  Nano's website.

## bl 1.2 (2026.12.11) Go
- Fixed a problem with cursor and functions keys over SSH (which Claude could not test): The timeout was too small so it was
  increased to 250 ms over SSH and 60 ms locally.

## bl 1.1 (2026.12.11) Go
- Renamed from `b` to `bl` (for *BRIEF light*) and still written in Go.
- The `-c` option was added to display a 24-hour clock instead of the default 12-hour clock.

## b 1.0 (2026.12.11) Go
- The very first version made by Claude Opus 5.5 in perhaps 20 minutes.
- This version was named `b` and was written in Go.
- This version was made primarily to test if Claude Opus 5.5 could code well.
- This version was written in Go because Mikael forgot to specify the target language and Claude simply picked the best one for the
  job.
- This version supported the BRIEF keymap, multiple buffers, tiled windows, UTF-8, and the BRIEF virtual cursor.
