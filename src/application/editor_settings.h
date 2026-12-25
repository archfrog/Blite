#ifndef BLITE_EDITOR_SETTINGS_H
#define BLITE_EDITOR_SETTINGS_H

#include <stdbool.h>

#include "characters/tab_stops.h"
#include "configuration/key_value_section.h"
#include "documents/line_ending.h"
#include "foundation/string_list.h"
#include "rendering/color_depth.h"

/* The largest column --ruler and F10 ruler accept. */
#define EDITOR_SETTINGS_MAX_RULER_COLUMN 9999
#define EDITOR_SETTINGS_DEFAULT_AUTOSAVE_SECONDS 30
#define EDITOR_SETTINGS_MAX_AUTOSAVE_SECONDS 86400 /* a day */
/* The largest tab width --tab-width accepts: as wide as tab stops can be apart. */
#define EDITOR_SETTINGS_MAX_TAB_WIDTH TAB_STOPS_MAX_WIDTH

/* The options: from BLITE_FLAGS, then the global and the project file's [settings], then the command line. */
typedef struct EditorSettings
{
    int tab_width;
    bool use_tabs;
    LineEnding line_ending;  /* --line-ending: what new files get, and files without any line ending */
    bool auto_indent;
    bool create_backups;
    bool auto_reload;        /* read files changed by other programs again (see FileReloader) */
    bool use_clipboard;      /* --clipboard: the scrap is also the system's clipboard (see SharedClipboard) */
    bool strip_trailing;     /* remove trailing spaces and tabs when saving (not Markdown, diff or patch files) */
    bool strip_empty_lines;  /* remove empty lines at the end of the file when saving (not diff or patch files) */
    bool show_tabs;          /* --show-tabs: draw tab characters as an arrow and dots */
    bool highlight_line;     /* --highlight-line: a background for the line with the cursor, in 256 colors */
    char theme_name[16];     /* --theme: brief, dark, light or mono */
    bool has_color_depth;    /* --colors given */
    ColorDepth color_depth;
    bool syntax_coloring;
    bool use_session;        /* --restore-session (--restore): restore and save the project's session */
    bool show_borders;       /* --borders: borders on all sides of the windows, not only titles */
    int ruler_column;        /* --ruler: the 1-based column drawn as a vertical ruler; 0 for none */
    int autosave_seconds;    /* --autosave: write recovery files after this many seconds without input; 0 for never */
    char *syntax_folder;     /* --syntax-folder: a tree of syntax files that replace the embedded ones; owned, NULL for none */
} EditorSettings;

void editor_settings_init(EditorSettings *self);
void editor_settings_free(EditorSettings *self);
/*
 * Sets the syntax folder to a native path, or to none for "off"; returns false, with no change, if there is no such folder. "~" is
 * the home folder.
 */
bool editor_settings_set_syntax_folder(EditorSettings *self, const char *path);
/*
 * Applies a configuration file's [settings] section (`file_name` names the file in messages):
 *
 *     tab_width = 1..32
 *     use_tabs = yes | no          no: insert spaces instead of tab characters
 *     line_ending = lf | crlf | cr for new files and files without any line ending; others keep theirs
 *     auto_indent = yes | no
 *     backups = yes | no           .bak files
 *     auto_reload = yes | no       read files changed by other programs again
 *     clipboard = yes | no         copy to and paste from the system's clipboard
 *     strip_trailing = yes | no    remove trailing whitespace when saving
 *     strip_empty_lines = yes | no remove empty lines at the end of the file when saving
 *     show_tabs = yes | no         draw tab characters as an arrow and dots
 *     highlight_line = yes | no    a background of its own for the line with the cursor
 *     syntax_coloring = yes | no
 *     borders = yes | no           borders on all sides of the windows
 *     restore_session = yes | no   restore and save the project's session (--restore-session)
 *     ruler = 1..9999 | off
 *     autosave = 1..86400 | off    seconds without input before modified buffers go to recovery files
 *     theme = brief | dark | light | mono
 *     colors = 16 | 256
 *     syntax_folder = PATH | off   only in the global file (`is_global`): a project that came from somebody else must not make
 *                                  Blite read files elsewhere. The path starts with "~" or is a full one.
 *
 * The options have the same names with '-' for '_', unless noted. The names with '-', as Blite 2.0 had them, are still read, and
 * "on" and "off" mean yes and no. A setting that is not given keeps its value. An unknown key or a bad value is
 * skipped and described in `problems` (short phrases such as "unknown setting tab-size", for the caller to put together); the
 * other settings still apply.
 */
void editor_settings_read_section(EditorSettings *self, const KeyValueSection *file_section, bool is_global, StringList *problems);

#endif
