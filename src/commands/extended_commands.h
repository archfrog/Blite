#ifndef BLITE_EXTENDED_COMMANDS_H
#define BLITE_EXTENDED_COMMANDS_H

#include "core/editor.h"

/*
 * F10 "Execute command". The table `commands` in the .c file has every command with its description and what can follow it; Tab at
 * the prompt completes from it.
 */
typedef struct ExtendedCommands
{
    Editor *editor;
} ExtendedCommands;

ExtendedCommands *extended_commands_new(Editor *editor);
void extended_commands_free(ExtendedCommands *self);
void extended_commands_register(ExtendedCommands *self, Keymap *keymap);

void extended_execute(void *context);

#endif
