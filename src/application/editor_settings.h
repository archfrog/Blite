#ifndef BLITE_EDITOR_SETTINGS_H
#define BLITE_EDITOR_SETTINGS_H

#include "rendering/color_depth.h"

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
} EditorSettings;

void editor_settings_init(EditorSettings *settings);

#endif
