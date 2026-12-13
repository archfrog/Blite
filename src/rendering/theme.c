#include "theme.h"

#include <string.h>

#include "color_attributes.h"

void theme_sequences(const Theme *theme, ColorDepth depth, StringList *sequences)
{
    for (int i = 0; i < COLOR_ATTRIBUTE_COUNT; i++)
    {
        StringBuilder sequence;
        sb_init(&sequence);
        ui_color_append_sequence(&theme->ui_colors[i], depth, &sequence);
        strlist_add_owned(sequences, sb_take(&sequence));
    }
}

const char *theme_basic_foreground_code(const Theme *theme, const char *name)
{
    for (int i = 0; i < theme->basic_foreground_count; i++)
    {
        if (strcmp(theme->basic_foregrounds[i].name, name) == 0)
        {
            return theme->basic_foregrounds[i].code;
        }
    }
    return NULL;
}

int theme_uses_terminal_colors(const Theme *theme)
{
    return theme->background.background256 < 0;
}
