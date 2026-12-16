#ifndef BLITE_EDITOR_SETTINGS_H
#define BLITE_EDITOR_SETTINGS_H

#include "rendering/color_depth.h"

/* The largest column -r and F10 ruler accept. */
#define EDITOR_SETTINGS_MAX_RULER_COLUMN 9999

/* The options from the command line (and BFLAGS). */
typedef struct EditorSettings
{
    int tab_width;
    int use_tabs;
    int auto_indent;
    int create_backups;
    char theme_name[16];     /* --theme: brief, dark, light or mono */
    int has_color_depth;     /* --colors given */
    ColorDepth color_depth;
    int syntax_coloring;
    int use_session;
    int show_borders;
    int ruler_column;        /* -r: the 1-based column drawn as a vertical ruler; 0 for none */
} EditorSettings;

void editor_settings_init(EditorSettings *settings);

#endif
