#ifndef BLITE_MARK_H
#define BLITE_MARK_H

#include "text_position.h"

/* The kinds of BRIEF marks: Alt+M, Alt+C, Alt+L and Alt+A. */
typedef enum MarkKind
{
    MARK_INCLUSIVE,
    MARK_COLUMN,
    MARK_LINE,
    MARK_NON_INCLUSIVE,
} MarkKind;

/*
 * Where a block was started. The other end is the cursor, until a search or translate locks the block: then both ends stay where
 * they are when the cursor moves, and follow the changes to the text.
 */
typedef struct Mark
{
    MarkKind kind;
    int line;
    int column;
    int is_locked;
    TextPosition locked_start; /* line and column blocks only use the lines of these two */
    TextPosition locked_end;
    int locked_first_column;   /* column blocks */
    int locked_last_column;
} Mark;

int mark_equals(const Mark *self, const Mark *other);
/* Moves a column block to the right. */
void mark_move_columns(Mark *self, int columns);
/* Keep a locked block at its text when text is inserted or deleted between two positions. */
void mark_adjust_for_insertion(Mark *self, TextPosition start, TextPosition end);
/* Returns 0 if the block is gone, as all its lines were deleted. */
int mark_adjust_for_deletion(Mark *self, TextPosition start, TextPosition end);

#endif
