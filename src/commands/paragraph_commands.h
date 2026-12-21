#ifndef BLITE_PARAGRAPH_COMMANDS_H
#define BLITE_PARAGRAPH_COMMANDS_H

#include "core/editor.h"

/* BRIEF's right margin, used when there is no ruler. */
#define PARAGRAPHS_DEFAULT_MARGIN 70

/*
 * Breaks the lines of the marked paragraphs, or of the one with the cursor if nothing is marked, so that they are at most `margin`
 * columns wide. The block keeps its text, and the cursor stays at the same character.
 */
void paragraphs_reform(Editor *editor, int margin);

#endif
