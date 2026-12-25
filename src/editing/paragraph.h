#ifndef BLITE_PARAGRAPH_H
#define BLITE_PARAGRAPH_H

#include <stdbool.h>

#include "characters/tab_stops.h"
#include "foundation/int_list.h"
#include "foundation/line_list.h"
#include "foundation/rune_list.h"

/*
 * A paragraph found by a ParagraphReader: whole lines of text that can be joined and broken elsewhere. Every line has a prefix
 * (its indentation, a comment sign, a list marker) that is not part of the text.
 */
typedef struct Paragraph
{
    int first_line;
    int last_line;
    IntList text_starts;  /* for each line, the index where its text starts, after the prefix */
    RuneList first_prefix; /* the prefix of the first line */
    RuneList rest_prefix; /* the prefix of all other lines */
    bool is_markdown;
    bool has_hard_break;  /* Markdown: ends with two spaces, which mean a line break */
} Paragraph;

void paragraph_init(Paragraph *self);
void paragraph_free(Paragraph *self);
/*
 * Adds the paragraph to `filled`, with lines that are at most `margin` columns wide. `lines` are those the paragraph was found in.
 * A word is never broken, so a line with one very long word can be wider. Spaces inside a line are kept as they are.
 */
void paragraph_fill(const Paragraph *self, const RuneList *lines, int margin, const TabStops *tabs, LineList *filled);

#endif
