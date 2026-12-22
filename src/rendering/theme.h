#ifndef BLITE_THEME_H
#define BLITE_THEME_H

#include <stdbool.h>

#include "color_depth.h"
#include "foundation/string_list.h"
#include "ui_color.h"

/*
 * The colors of a theme's editing area, which syntax colors are drawn on.
 * In 256 colors, syntax colors that would be hard to read on the background
 * are lightened or darkened until they reach minimum_contrast.
 */
typedef struct ThemeBackground
{
    int background256;            /* -1: the terminal's own background */
    int foreground256;            /* -1: the terminal's own text color */
    const char *basic_background; /* 16-color code, e.g. "44" */
    const char *basic_foreground; /* 16-color code, e.g. "37" */
    double minimum_contrast;
    const int *basic_shades;      /* 256-color shades for nano's 16 basic names */
} ThemeBackground;

/* A nano color name and the 16-color SGR code a theme shows it with. */
typedef struct BasicForeground
{
    const char *name;
    const char *code;
} BasicForeground;

/* A color theme (the themes themselves are in themes.h). */
typedef struct Theme
{
    const char *name;
    const char *description;
    const UiColor *ui_colors; /* COLOR_ATTRIBUTE_COUNT entries, in color_attributes.h order */
    ThemeBackground background;
    const BasicForeground *basic_foregrounds;
    int basic_foreground_count;
    const char *cursor_color;                /* for OSC 12, e.g. "#ffffff" */
    const char *linux_console_cursor_codes;  /* "1;37", or "" to leave the cursor cell alone */
} Theme;

/* The escape sequences of the screen parts, in color_attributes.h order. */
void theme_sequences(const Theme *self, ColorDepth depth, StringList *sequences);
/*
 * The cursor's color on each screen part, in the same order. On a marked block, a search match and the status line (the prompts),
 * it is black or white, whichever is closer to the text there, as the cursor of a DOS screen had the color of the text; elsewhere
 * it is cursor_color.
 */
void theme_cursor_colors(const Theme *self, ColorDepth depth, StringList *colors);
/* The 16-color code for a nano color name used as a foreground; NULL if unknown. */
const char *theme_basic_foreground_code(const Theme *self, const char *name);
/* True if the theme leaves text and background to the terminal (mono). */
bool theme_uses_terminal_colors(const Theme *self);

#endif
