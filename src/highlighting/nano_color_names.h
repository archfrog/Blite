#ifndef BLITE_NANO_COLOR_NAMES_H
#define BLITE_NANO_COLOR_NAMES_H

/*
 * The color names nano understands: the 8 basic colors (with "bright" or
 * "light" in front for the bright versions), 23 named shades of the
 * 256-color palette (the numbers nano 7 uses), and "#rgb" hex values.
 */

/* 0-15 for a basic color name ("red" = 1, "brightred" = 9, "grey" = 8); -1 otherwise. */
int nano_color_basic_index(const char *name);
/* The name of a basic color (0-15), such as "brightred". */
const char *nano_color_basic_name(int index);
/* The palette number (16-255) of a named shade or a "#rgb" value; -1 otherwise. */
int nano_color_palette_index(const char *name);

#endif
