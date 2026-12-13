#include "match_highlight.h"

#include "editing/text_range.h"

int match_highlight_covers(const MatchHighlight *highlight, const Document *document, int line, int index)
{
    return document == highlight->document && text_range_contains(highlight->start, highlight->end, line, index);
}
