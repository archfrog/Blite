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
/*
 * Appends an escape sequence that sets only the background, to draw over another color. Returns 0 (and appends nothing) when
 * the color has no background of its own: in 16 colors, or with the terminal's colors.
 */
int ui_color_append_background(const UiColor *color, ColorDepth depth, StringBuilder *output);

#endif
