#ifndef BLITE_UI_COLOR_H
#define BLITE_UI_COLOR_H

#include <stdbool.h>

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
    bool bold;
    const char *basic_codes;
} UiColor;

void ui_color_append_sequence(const UiColor *self, ColorDepth depth, StringBuilder *output);
/*
 * Appends an escape sequence that sets only the background, to draw over another color. Returns false (and appends nothing) when
 * the color has no background of its own: in 16 colors, or with the terminal's colors.
 */
bool ui_color_append_background(const UiColor *self, ColorDepth depth, StringBuilder *output);

#endif
