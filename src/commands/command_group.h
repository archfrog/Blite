#ifndef BLITE_COMMAND_GROUP_H
#define BLITE_COMMAND_GROUP_H

#include <stdbool.h>

#include "core/editor.h"
#include "dialogs/prompter.h"

/*
 * Helpers shared by the command groups (the CommandGroup base class). Each
 * group is a struct whose first field is the editor; its commands are
 * functions taking the group as `void *context`, bound to keys with keymap_bind.
 */
EditorWindow *command_window(const Editor *editor);
Document *command_document(const Editor *editor);
/* The number of text rows in the current window. */
int command_text_rows(const Editor *editor);
/* True if the current buffer may be changed; otherwise says on the status line that it is read-only. */
bool command_can_change(Editor *editor);

#endif
