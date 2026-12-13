#ifndef BLITE_UI_COLOR_H
#define BLITE_UI_COLOR_H

#include "color_depth.h"
#include "foundation/string_builder.h"

/*
 * The color of one part of the screen (text, status line, ...) in both
 * color depths: palette numbers for 256 colors, and hand-picked SGR codes
 * for 16 colors. A foreground of -1 uses the 16-color codes in both depths.
 */
typedef struct UiColor
{
    int foreground;
    int background;
    int bold;
    const char *basic_codes;
} UiColor;

void ui_color_append_sequence(const UiColor *color, ColorDepth depth, StringBuilder *output);

#endif
