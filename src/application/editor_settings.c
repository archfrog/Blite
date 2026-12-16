#include "editor_settings.h"

#include <string.h>

#include "rendering/themes.h"

void editor_settings_init(EditorSettings *settings)
{
    settings->tab_width = 8;
    settings->use_tabs = 1;
    settings->auto_indent = 1;
    settings->create_backups = 1;
    strcpy(settings->theme_name, THEMES_DEFAULT_NAME);
    settings->has_color_depth = 0;
    settings->color_depth = COLOR_DEPTH_16;
    settings->syntax_coloring = 1;
    settings->use_session = 1;
    settings->show_borders = 1;
    settings->ruler_column = 0;
}
