#ifndef BLITE_MARKED_BLOCK_H
#define BLITE_MARKED_BLOCK_H

#include "documents/mark.h"
#include "documents/text_position.h"
#include "tiling/editor_window.h"

/*
 * The block between the mark and the cursor of a window, in document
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

/* Fills `block` from the window's mark; returns 0 if nothing is marked. */
int marked_block_of(const EditorWindow *window, MarkedBlock *block);
int marked_block_is_character_block(const MarkedBlock *block);
int marked_block_first_line(const MarkedBlock *block);
int marked_block_last_line(const MarkedBlock *block);
int marked_block_contains_character(const MarkedBlock *block, int line, int index);
/* The number of characters (code points) in a character or line block, counting each line ending in it as one. */
long long marked_block_character_count(const MarkedBlock *block, const Document *document);

#endif
