#ifndef BLITE_EDITING_COMMANDS_H
#define BLITE_EDITING_COMMANDS_H

#include "core/editor.h"

/* Typing, Enter (with auto-indent), Tab, deleting, insert/overstrike, undo/redo and quoting. */
typedef struct EditingCommands
{
    Editor *editor;
} EditingCommands;

EditingCommands *editing_commands_new(Editor *editor);
void editing_commands_free(EditingCommands *commands);
void editing_commands_register(EditingCommands *commands, Keymap *keymap);

void editing_self_insert(EditingCommands *commands, int character);
void editing_insert_text(EditingCommands *commands, const int *text, int length);
void editing_enter(void *context);
void editing_split_line(void *context);
void editing_open_line(void *context);
void editing_tab(void *context);
void editing_back_tab(void *context);
void editing_backspace(void *context);
void editing_delete(void *context);
void editing_delete_line(void *context);
void editing_delete_to_end_of_line(void *context);
void editing_delete_to_start_of_line(void *context);
void editing_delete_previous_word(void *context);
void editing_delete_next_word(void *context);
void editing_toggle_insert_mode(void *context);
void editing_undo(void *context);
void editing_redo(void *context);
void editing_quote(void *context);

#endif
