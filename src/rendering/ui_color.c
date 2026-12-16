#include "ui_color.h"

void ui_color_append_sequence(const UiColor *color, ColorDepth depth, StringBuilder *output)
{
    if (depth == COLOR_DEPTH_16 || color->foreground < 0)
    {
        sb_append_format(output, "\x1b[%sm", color->basic_codes);
        return;
    }
    sb_append_format(output, "\x1b[0;%s38;5;%d;48;5;%dm", color->bold ? "1;" : "", color->foreground, color->background);
}

int ui_color_append_background(const UiColor *color, ColorDepth depth, StringBuilder *output)
{
    if (depth == COLOR_DEPTH_16 || color->foreground < 0 || color->background < 0)
    {
        return 0;
    }
    sb_append_format(output, "\x1b[48;5;%dm", color->background);
    return 1;
}
