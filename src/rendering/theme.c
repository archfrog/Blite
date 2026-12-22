#include "theme.h"

#include <string.h>

#include "color_attributes.h"
#include "xterm256_palette.h"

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

bool theme_uses_terminal_colors(const Theme *self)
{
    return self->background.background256 < 0;
}

static bool has_dark_text(const Theme *self, ColorDepth depth, int attribute)
{
    const UiColor *color = &self->ui_colors[attribute];
    if (theme_uses_terminal_colors(self))
    {
        return true; /* these parts are in reverse, and cursor_color is for a dark terminal */
    }
    if (depth == COLOR_DEPTH_16)
    {
        return strstr(color->basic_codes, ";30;") != NULL;
    }
    return rgb_is_dark(xterm256_to_rgb(color->foreground));
}

void theme_cursor_colors(const Theme *self, ColorDepth depth, StringList *colors)
{
    for (int i = 0; i < COLOR_ATTRIBUTE_COUNT; i++)
    {
        const char *color = self->cursor_color;
        if (i == COLOR_BLOCK || i == COLOR_SEARCH_MATCH || i == COLOR_STATUS)
        {
            color = has_dark_text(self, depth, i) ? "#000000" : "#ffffff";
        }
        strlist_add(colors, color);
    }
}
