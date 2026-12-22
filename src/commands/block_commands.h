#ifndef BLITE_BLOCK_COMMANDS_H
#define BLITE_BLOCK_COMMANDS_H

#include <stdbool.h>

#include "core/editor.h"
#include "editing/block_lines.h"
#include "editing/line_sorter.h"

/* Marking blocks (Alt+M, Alt+A, Alt+C, Alt+L), the scrap (copy, cut, paste), indenting and case changes. */
typedef struct BlockCommands
{
    Editor *editor;
} BlockCommands;

BlockCommands *block_commands_new(Editor *editor);
void block_commands_free(BlockCommands *self);
void block_commands_register(BlockCommands *self, Keymap *keymap);

void blocks_mark_inclusive(void *context);
void blocks_mark_non_inclusive(void *context);
void blocks_mark_columns(void *context);
void blocks_mark_lines(void *context);
/* Esc: removes the mark, if there is one. */
void blocks_remove_mark(void *context);
void blocks_copy(void *context);
void blocks_cut(void *context);
void blocks_paste(void *context);
void blocks_delete_block(BlockCommands *self);
/* The lines of the marked block (the caller frees lines with linelist_free). */
void blocks_lines_of_block(BlockCommands *self, BlockLines *block);
void blocks_indent_block(BlockCommands *self, int direction);
/* True if a column block is marked in the current window. */
bool blocks_is_column_block(const BlockCommands *self);
/*
 * Moves the text of the marked column block, and what follows it on those lines, one column to the right. The block moves along,
 * so that it can be moved again. Lines that end before the block are left alone.
 */
void blocks_insert_space_in_columns(BlockCommands *self);
/*
 * Sorts the marked lines, or all lines of the buffer if nothing is marked: whole lines, by the text in the marked columns of a
 * column block. The block, the cursor and the bookmarks stay where they are.
 */
void blocks_sort(BlockCommands *self, SortOrder order);
void blocks_change_case(BlockCommands *self, int to_upper);

#endif
