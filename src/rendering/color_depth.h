#ifndef BLITE_COLOR_DEPTH_H
#define BLITE_COLOR_DEPTH_H

#include <stdbool.h>

/* How many colors the terminal can show. */
typedef enum ColorDepth
{
    COLOR_DEPTH_16,  /* the 8 basic colors and their bright versions */
    COLOR_DEPTH_256, /* the xterm 256-color palette */
} ColorDepth;

/*
 * Guesses the color depth: the Windows console always has 256 colors;
 * elsewhere TERM decides ("xterm-256color" yes, "linux" and "xterm" no),
 * with COLORTERM=truecolor/24bit also meaning 256.
 */
ColorDepth color_depth_detect(void);
/* Reads "16" (or "8") or "256"; returns false if the text is neither. */
bool color_depth_parse(const char *text, ColorDepth *depth);
const char *color_depth_name(ColorDepth depth);

#endif
