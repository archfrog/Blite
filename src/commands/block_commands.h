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
void block_commands_free(BlockCommands *commands);
void block_commands_register(BlockCommands *commands, Keymap *keymap);

void blocks_mark_inclusive(void *context);
void blocks_mark_non_inclusive(void *context);
void blocks_mark_columns(void *context);
void blocks_mark_lines(void *context);
void blocks_copy(void *context);
void blocks_cut(void *context);
void blocks_paste(void *context);
void blocks_delete_block(BlockCommands *commands);
/* The lines of the marked block (the caller frees lines with linelist_free). */
void blocks_lines_of_block(BlockCommands *commands, BlockLines *block);
void blocks_indent_block(BlockCommands *commands, int direction);
void blocks_change_case(BlockCommands *commands, int to_upper);

#endif
