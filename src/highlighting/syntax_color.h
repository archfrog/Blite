#ifndef BLITE_SYNTAX_COLOR_H
#define BLITE_SYNTAX_COLOR_H

#include <stdbool.h>

/* A nano color specification: "[bold,][italic,]foreground[,background]" (names lowercased). */
typedef struct SyntaxColor
{
    char foreground[24];
    char background[24];
    bool bold;
    bool italic;
} SyntaxColor;

SyntaxColor syntax_color_parse(const char *text);
/* True if the color names a background, other than "normal" (the theme's own). */
bool syntax_color_has_background(const SyntaxColor *self);

#endif
