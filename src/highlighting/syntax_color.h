#ifndef BLITE_SYNTAX_COLOR_H
#define BLITE_SYNTAX_COLOR_H

/* A nano color specification: "[bold,][italic,]foreground[,background]" (names lowercased). */
typedef struct SyntaxColor
{
    char foreground[24];
    char background[24];
    int bold;
    int italic;
} SyntaxColor;

SyntaxColor syntax_color_parse(const char *text);

#endif
