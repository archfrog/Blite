#ifndef BLITE_SYNTAX_HIGHLIGHTER_H
#define BLITE_SYNTAX_HIGHLIGHTER_H

#include <stdbool.h>

#include "documents/document.h"
#include "rendering/screen.h"
#include "syntax_color_mapper.h"
#include "syntax_library.h"

/*
 * Colors document lines with their language's rules. Single-line rules
 * color every match; multi-line rules (block comments, strings) keep a state
 * per line so that coloring line N does not need to scan the whole file again.
 * Trailing spaces and tabs get a green background always: in every language,
 * in files without one, and with syntax coloring turned off.
 */
typedef struct SyntaxHighlighter SyntaxHighlighter;

SyntaxHighlighter *syntax_highlighter_new(SyntaxLibrary *library, Screen *screen, SyntaxColorMapper mapper, bool enabled);
void syntax_highlighter_free(SyntaxHighlighter *self);
SyntaxLibrary *syntax_highlighter_library(SyntaxHighlighter *self);
bool syntax_highlighter_enabled(const SyntaxHighlighter *self);
void syntax_highlighter_set_enabled(SyntaxHighlighter *self, bool enabled);
/* Uses other colors from now on (after the screen's colors were replaced). */
void syntax_highlighter_recolor(SyntaxHighlighter *self, SyntaxColorMapper mapper);
/* Chooses the document's language from its file name or first line. */
void syntax_highlighter_attach(SyntaxHighlighter *self, Document *document);
/* The name of the document's language, or "none". */
const char *syntax_highlighter_name_for(const SyntaxHighlighter *self, Document *document);
/*
 * The color of each character of a line (0 = normal text), malloc'd with the
 * line's length (at least 1 element); NULL if nothing on the line is colored.
 */
unsigned char *syntax_highlighter_colors_of_line(SyntaxHighlighter *self, Document *document, int line);
/* True if a color from syntax_highlighter_colors_of_line has a background of its own, not the theme's. */
bool syntax_highlighter_has_background(const SyntaxHighlighter *self, unsigned char attribute);
/* True if the line starts inside a block comment, multi-line string or the like. */
bool syntax_highlighter_starts_inside_construct(SyntaxHighlighter *self, Document *document, int line);

#endif
