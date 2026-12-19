#ifndef BLITE_EDITOR_SETTINGS_H
#define BLITE_EDITOR_SETTINGS_H

#include "configuration/key_value_section.h"
#include "foundation/string_list.h"
#include "rendering/color_depth.h"

/* The largest column --ruler and F10 ruler accept. */
#define EDITOR_SETTINGS_MAX_RULER_COLUMN 9999
/* The largest tab width --tab-width accepts. */
#define EDITOR_SETTINGS_MAX_TAB_WIDTH 32

/* The options: from BLITE_FLAGS, then the global and the project file's [settings], then the command line. */
typedef struct EditorSettings
{
    int tab_width;
    int use_tabs;
    int auto_indent;
    int create_backups;
    int auto_reload;         /* read files changed by other programs again (see FileReloader) */
    int use_clipboard;       /* --clipboard: the scrap is also the system's clipboard (see SharedClipboard) */
    int strip_trailing;      /* remove trailing spaces and tabs when saving (not Markdown, diff or patch files) */
    int strip_empty_lines;   /* remove empty lines at the end of the file when saving (not diff or patch files) */
    int show_tabs;           /* --show-tabs: draw tab characters as an arrow and dots */
    int highlight_line;      /* --highlight-line: a background for the line with the cursor, in 256 colors */
    char theme_name[16];     /* --theme: brief, dark, light or mono */
    int has_color_depth;     /* --colors given */
    ColorDepth color_depth;
    int syntax_coloring;
    int use_session;         /* --restore: restore and save the project's session */
    int show_borders;        /* --borders: borders on all sides of the windows, not only titles */
    int ruler_column;        /* --ruler: the 1-based column drawn as a vertical ruler; 0 for none */
    char *syntax_folder;     /* --syntax-folder: a tree of syntax files that replace the embedded ones; owned, NULL for none */
} EditorSettings;

void editor_settings_init(EditorSettings *self);
void editor_settings_free(EditorSettings *self);
/*
 * Sets the syntax folder to a native path, or to none for "off"; returns 0, with no change, if there is no such folder. "~" is the
 * home folder.
 */
int editor_settings_set_syntax_folder(EditorSettings *self, const char *path);
/*
 * Applies a configuration file's [settings] section (`file_name` names the file in messages):
 *
 *     tab-width = 1..32
 *     use-tabs = yes | no          no: insert spaces instead of tab characters
 *     auto-indent = yes | no
 *     backups = yes | no           .bak files
 *     auto-reload = yes | no       read files changed by other programs again
 *     clipboard = yes | no         copy to and paste from the system's clipboard
 *     strip-trailing = yes | no    remove trailing whitespace when saving
 *     strip-empty-lines = yes | no remove empty lines at the end of the file when saving
 *     show-tabs = yes | no         draw tab characters as an arrow and dots
 *     highlight-line = yes | no    a background of its own for the line with the cursor
 *     syntax-coloring = yes | no
 *     borders = yes | no           borders on all sides of the windows
 *     restore-session = yes | no   restore and save the project's session (--restore)
 *     ruler = 1..9999 | off
 *     theme = brief | dark | light | mono
 *     colors = 16 | 256
 *     syntax-folder = PATH | off   only in the global file (`is_global`): a project that came from somebody else must not make
 *                                  Blite read files elsewhere. The path starts with "~" or is a full one.
 *
 * The options have the same names, unless noted. A setting that is not given keeps its value. An unknown key or a bad value is
 * skipped and described in `problems` (short phrases such as "unknown setting tab-size", for the caller to put together); the
 * other settings still apply.
 */
void editor_settings_read_section(EditorSettings *self, const KeyValueSection *section, int is_global, StringList *problems);

#endif
