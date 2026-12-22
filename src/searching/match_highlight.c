#include "match_highlight.h"

#include "editing/text_range.h"

bool match_highlight_covers(const MatchHighlight *self, const Document *document, int line, int index)
{
    return document == self->document && text_range_contains(self->start, self->end, line, index);
}
