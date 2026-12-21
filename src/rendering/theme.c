#include "theme.h"

#include <string.h>

#include "color_attributes.h"

void theme_sequences(const Theme *self, ColorDepth depth, StringList *sequences)
{
    for (int i = 0; i < COLOR_ATTRIBUTE_COUNT; i++)
    {
        StringBuilder sequence;
        sb_init(&sequence);
        ui_color_append_sequence(&self->ui_colors[i], depth, &sequence);
        strlist_add_owned(sequences, sb_take(&sequence));
    }
}

const char *theme_basic_foreground_code(const Theme *self, const char *name)
{
    for (int i = 0; i < self->basic_foreground_count; i++)
    {
        if (strcmp(self->basic_foregrounds[i].name, name) == 0)
        {
            return self->basic_foregrounds[i].code;
        }
    }
    return NULL;
}

int theme_uses_terminal_colors(const Theme *self)
{
    return self->background.background256 < 0;
}
