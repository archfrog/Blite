#ifndef BLITE_MATCH_HIGHLIGHT_H
#define BLITE_MATCH_HIGHLIGHT_H

#include "documents/document.h"
#include "documents/text_position.h"

/* The match being shown highlighted (during translate, or after a search). */
typedef struct MatchHighlight
{
    Document *document;
    TextPosition start;
    TextPosition end;
} MatchHighlight;

int match_highlight_covers(const MatchHighlight *highlight, const Document *document, int line, int index);

#endif
