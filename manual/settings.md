# Settings and sessions
## Starting Blite
    blite [options] [+line] [file ...]

`+N` goes to line N of the first file. The files may be wildcard patterns: `*.c`, `src/**/*.h`, `file?.txt`, `[a-c]*.md`. Blite
expands them itself, the same on Linux and Windows; names starting with a dot only match patterns that start with one.

On Linux, put a pattern with `**` in quotes, as in `blite 'src/**/*.c'`. Otherwise the shell expands it first, and bash's `**`
(without `shopt -s globstar`) is a single folder, so `src/main.c` and the files two or more folders down are left out.

| Option | What it does |
| :-- | :-- |
| `-h`, `--help` | Lists the options |
| `-v`, `--version` | Shows the version |
| `-r`, `--readonly` | Opens the files named here read-only |
| `-n`, `--no-restore` | Neither restores nor saves the project's session (short for `--no-restore-session`) |
| `-s`, `--new-session` | Makes the current folder a project: creates `.blite.cfg` in it, unless it has one |
| `-t N`, `--tab-width N` | The tab width (8: stops at 9, 17, 25 ...) |
| `--autosave N` | Seconds without a key before changes go to recovery files (30; `off`: never) |
| `--colors N` | 16 or 256 colors |
| `--line-ending KIND` | `lf`, `crlf` or `cr` for new files and files without any line ending (LF; CRLF on Windows) |
| `--ruler N` | A vertical ruler at column N (`off`: none) |
| `--syntax-folder DIR` | Use the `.nanorc` files below this folder before the built-in syntaxes |
| `--theme NAME` | `brief`, `dark`, `light` or `mono` |
| `--check-syntax` | Reports syntax patterns that cannot be used |
| `--check-manual` | Reports problems in this manual |
| `--` | Ends the options, so that file names may start with `-` |

These are on or off, and each has a `--no-` form, such as `--no-auto-indent`:

| Option | Default | What it does |
| :-- | :-- | :-- |
| `--auto-indent` | on | Indent a new line as the one above |
| `--auto-reload` | on | Read files changed by other programs again |
| `--backups` | off | Keep the old version of a saved file as `.bak` |
| `--borders` | on | Borders on all sides of the windows (off: only titles) |
| `--clipboard` | on | Copy to and paste from the system's clipboard |
| `--highlight-line` | on | Highlight the line with the cursor (256 colors) |
| `--restore-session` | on | Restore and save the project's session (`--restore` for short) |
| `--show-tabs` | off | Show tab characters as an arrow and dots |
| `--strip-empty-lines` | on | Remove empty lines at the end of the file when saving |
| `--strip-trailing` | off | Remove trailing whitespace when saving |
| `--syntax-coloring` | on | Color the text by its syntax |
| `--use-tabs` | on | Insert tab characters, not spaces |

A value can follow a space or `=`: `--ruler 132` or `--ruler=132`. Options can also be put in the `BLITE_FLAGS` environment
variable.

## Configuration files
Blite reads two files, both plain text with `[section]` lines and `key = value` lines; `#` and `;` start comments. Blite never
creates them on its own.

- **The global file**, `~/.config/blite/blite.cfg` (on Windows `%USERPROFILE%\.config\blite\blite.cfg`; on Linux
  `$XDG_CONFIG_HOME/blite/blite.cfg` if that is set), holds your own settings. Blite only reads it.
- **A project file**, `.blite.cfg`, makes a folder a project: start `blite -s` in the project's top folder to create it, or create
  an empty one yourself. Blite uses the first one it finds in the folder it starts in or above, so the project is the same anywhere
  in it. It can override your settings, and it holds the project's session.

Paths in the files always use `/`, on Windows too, and `~` for your home folder. Blite writes them with LF line endings only, and
reads CRLF too. Settings are read when Blite starts.

## Settings
A `[settings]` section has the options, named with `_` instead of `-`. They are applied in this order, each overriding the ones
before: `BLITE_FLAGS`, the global file, the project file, and the command line. `on` and `off` mean `yes` and `no`, and the names
with `-` of Blite 2.0, such as `tab-width`, still work.

    [settings]
    tab_width = 4
    use_tabs = no            # insert spaces instead of tab characters
    line_ending = lf         # for new files and files without any; the others keep theirs
    auto_indent = yes        # indent a new line as the one above
    backups = yes            # .bak files (off by default)
    auto_reload = yes        # read files changed by other programs again
    clipboard = yes          # copy to and paste from the system's clipboard
    strip_trailing = yes     # remove trailing whitespace when saving
    strip_empty_lines = yes  # remove empty lines at the end of the file when saving
    show_tabs = yes          # tab characters as an arrow and dots
    highlight_line = yes     # a background of its own for the line with the cursor
    syntax_coloring = yes
    borders = yes            # on all sides of the windows; no: only the titles
    restore_session = yes    # no: neither restore nor save the project's session (--no-restore-session)
    ruler = 132              # off for none
    autosave = 30            # seconds without a key before changes go to recovery files; off for never
    theme = dark
    colors = 256

Leave out what you don't want to change.
An unknown setting or a bad value is reported on the status line when Blite starts, and the other settings still apply.
`syntax_folder` is read only from the global file, so that a project from somebody else cannot point Blite at other files.

## Files to open at every start
A `[startup]` section in the global file names files that Blite opens every time it starts, whatever else it opens, such as a to-do
list:

    [startup]
    open = "~/notes/TODO.md"

A path must start with `~/` or be a full path, and wildcards work. A file that doesn't exist is reported, not created.

## Sessions
In a project, Blite writes the session into `.blite.cfg` when you exit: the open buffers and which one was current, the windows and
where they were in their files, and the bookmarks. Start `blite` anywhere in the project to get it all back. Files you name on the
command line are added to the session's buffers, and the first one is shown.

Only files inside the project's folder are kept, and paths that lead outside it are ignored, so a project file that came with
someone else's project cannot open your other files. The paths are relative to the project's folder, so a project can be moved.

The session is one section for each item, such as a buffer:

    [buffer]
    path = "src/main.c"
    line = 120
    column = 5
    read-only = true
    wrap = ruler
    tab_stops = "5 9 20"

`read-only` is `true` when you made the buffer read-only and `disk` when its file could not be written; `wrap` is there when F10
`wrap` is on; `tab_stops` is there when F10 `tabs` or `tab_width` set the buffer's tab stops, as `tabs` takes them (`"5"` for
`tab_width 4`), and a buffer without it has those of `--tab-width`. A damaged section is skipped on its own, and a damaged window
layout gives one window.

`-n` (`--no-restore`), or `restore_session = no`, neither reads nor writes the session. Blite rewrites only the session's sections
of the file, and keeps the others and the comments before them as they are. If you delete `.blite.cfg`, Blite doesn't create it
again.
