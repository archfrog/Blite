#ifndef BLITE_MARKED_BLOCK_H
#define BLITE_MARKED_BLOCK_H

#include <stdbool.h>

#include "documents/mark.h"
#include "documents/text_position.h"
#include "tiling/editor_window.h"

/*
 * The block between the mark and the cursor of a window, or a locked block (see mark.h), in document
 * positions. Character blocks use start/end; line blocks cover whole lines;
 * column blocks cover first_column..last_column of each line.
 *
 * A line or column block can go on below the end of the document, as the cursor can (editor_window.h). start and end are then
 * the block's part of the text, and its lines below the end, empty lines that only the cursor uses, are counted apart: they are
 * copied, cut and written as empty lines, as in BRIEF, but there is nothing in them to change. A block that lies entirely
 * below the end (is_below_end) covers no text at all; start and end are then the end of the last line, and a command that
 * changes text must leave it alone. A character block below the end ends at the end of the last line, and has no lines below
 * the end.
 */
typedef struct MarkedBlock
{
    MarkKind kind;
    TextPosition start;
    TextPosition end;
    int first_column;
    int last_column;
    int first_line_below_end; /* the first of its lines below the end of the document; meaningful if lines_below_end > 0 */
    int lines_below_end;      /* how many of its lines are below the end of the document */
    bool is_below_end;        /* all of its lines are below the end: it covers no text */
} MarkedBlock;

/* Fills `block` from the window's mark; returns false if nothing is marked. */
bool marked_block_of(const EditorWindow *window, MarkedBlock *block);
/*
 * Locks the window's block, if it has one: it stays where it is when the cursor moves, until the mark is removed. Search and
 * translate do it, so that they can be repeated in the same block.
 */
void marked_block_lock(EditorWindow *window);
bool marked_block_is_character_block(const MarkedBlock *self);
int marked_block_first_line(const MarkedBlock *self);
int marked_block_last_line(const MarkedBlock *self);
/* The number of lines of a line or column block, also those below the end of the document. */
int marked_block_line_count(const MarkedBlock *self);
/* True if `line` is one of the lines of a line or column block, also below the end of the document; false for character blocks. */
bool marked_block_covers_line(const MarkedBlock *self, int line);
/* True if a cursor at `position` is in the block (also at its end); for line and column blocks, if it is on one of the lines. */
bool marked_block_contains_position(const MarkedBlock *self, TextPosition position);
bool marked_block_contains_character(const MarkedBlock *self, int line, int index);
/*
 * The number of characters (code points) in a character or line block, counting each line ending in it as one, and each of its
 * lines below the end of the document as one (its line ending).
 */
long long marked_block_character_count(const MarkedBlock *self, const Document *document);

#endif
