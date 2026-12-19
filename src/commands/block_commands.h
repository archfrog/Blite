#ifndef BLITE_BLOCK_COMMANDS_H
#define BLITE_BLOCK_COMMANDS_H

#include "core/editor.h"
#include "editing/block_lines.h"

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
void blocks_change_case(BlockCommands *self, int to_upper);

#endif
