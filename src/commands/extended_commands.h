#ifndef BLITE_EXTENDED_COMMANDS_H
#define BLITE_EXTENDED_COMMANDS_H

#include "core/editor.h"

/*
 * F10 "Execute command": tabs, use_tab_char, autoindent, goto_line,
 * edit_file, write_buffer, exit, toupper, tolower, swap_anchor, cd, del,
 * crlf, line_ending, read_only, syntax, theme and colors.
 */
typedef struct ExtendedCommands
{
    Editor *editor;
} ExtendedCommands;

ExtendedCommands *extended_commands_new(Editor *editor);
void extended_commands_free(ExtendedCommands *commands);
void extended_commands_register(ExtendedCommands *commands, Keymap *keymap);

void extended_execute(void *context);

#endif
