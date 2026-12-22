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
 */
typedef struct MarkedBlock
{
    MarkKind kind;
    TextPosition start;
    TextPosition end;
    int first_column;
    int last_column;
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
/* True if a cursor at `position` is in the block (also at its end); for line and column blocks, if it is on one of the lines. */
bool marked_block_contains_position(const MarkedBlock *self, TextPosition position);
bool marked_block_contains_character(const MarkedBlock *self, int line, int index);
/* The number of characters (code points) in a character or line block, counting each line ending in it as one. */
long long marked_block_character_count(const MarkedBlock *self, const Document *document);

#endif
