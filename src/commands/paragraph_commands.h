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

/* The margin when none is given: the column before the ruler, or PARAGRAPHS_DEFAULT_MARGIN without a ruler. */
int paragraphs_margin(const Editor *editor);

/*
 * F10 wrap: after a character is typed, reformats the paragraph with the cursor as paragraphs_reform does, if wrapping is on in
 * the buffer and the cursor's line is wider than the margin. The cursor stays after the typed character; nothing is shown.
 */
void paragraphs_wrap(Editor *editor);

#endif
