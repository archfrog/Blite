#include "ui_color.h"

void ui_color_append_sequence(const UiColor *self, ColorDepth depth, StringBuilder *output)
{
    if (depth == COLOR_DEPTH_16 || self->foreground < 0)
    {
        sb_append_format(output, "\x1b[%sm", self->basic_codes);
        return;
    }
    sb_append_format(output, "\x1b[0;%s38;5;%d;48;5;%dm", self->bold ? "1;" : "", self->foreground, self->background);
}

bool ui_color_append_background(const UiColor *self, ColorDepth depth, StringBuilder *output)
{
    if (depth == COLOR_DEPTH_16 || self->foreground < 0 || self->background < 0)
    {
        return false;
    }
    sb_append_format(output, "\x1b[48;5;%dm", self->background);
    return true;
}
