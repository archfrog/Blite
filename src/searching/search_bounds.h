#ifndef BLITE_SEARCH_BOUNDS_H
#define BLITE_SEARCH_BOUNDS_H

#include "documents/document.h"
#include "editing/marked_block.h"
#include "joined_text.h"

/* A range of joined-text offsets that matches must lie in (a marked block). */
typedef struct SearchBounds
{
    int start;
    int end;
} SearchBounds;

/*
 * The range of a marked block in `joined`, the document's text. A column block has one on each of its lines: the characters of
 * `line` that are wholly inside the columns (none, if the line is too short); `line` is not used for other blocks.
 */
SearchBounds search_bounds_of_block(const MarkedBlock *block, const Document *document, const JoinedText *joined, int line);

#endif
