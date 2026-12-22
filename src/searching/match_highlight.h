#ifndef BLITE_MATCH_HIGHLIGHT_H
#define BLITE_MATCH_HIGHLIGHT_H

#include <stdbool.h>

#include "documents/document.h"
#include "documents/text_position.h"

/* The match being shown highlighted (during translate, or after a search). */
typedef struct MatchHighlight
{
    Document *document;
    TextPosition start;
    TextPosition end;
} MatchHighlight;

bool match_highlight_covers(const MatchHighlight *self, const Document *document, int line, int index);

#endif
