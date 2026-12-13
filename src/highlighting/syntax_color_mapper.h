#ifndef BLITE_SYNTAX_COLOR_MAPPER_H
#define BLITE_SYNTAX_COLOR_MAPPER_H

#include "foundation/string_builder.h"
#include "rendering/color_depth.h"
#include "rendering/theme.h"
#include "syntax_color.h"

/*
 * Turns nano colors into escape sequences for a theme and color depth.
 * With 16 colors each theme has its own table; with 256 colors a color
 * that would be hard to read on its background is lightened or darkened.
 */
typedef struct SyntaxColorMapper
{
    const Theme *theme;
    ColorDepth depth;
} SyntaxColorMapper;

SyntaxColorMapper syntax_color_mapper(const Theme *theme, ColorDepth depth);
/* The escape sequence (malloc'd). */
char *syntax_color_mapper_sequence(const SyntaxColorMapper *mapper, const SyntaxColor *color);
/* `foreground` if readable on `background`; otherwise the nearest lighter or darker color that is. */
int syntax_color_mapper_readable(int foreground, int background, double minimum_contrast);

#endif
