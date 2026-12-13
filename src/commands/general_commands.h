#ifndef BLITE_GENERAL_COMMANDS_H
#define BLITE_GENERAL_COMMANDS_H

#include "core/editor.h"

/* Help (Alt+H), version (Alt+V), shell (Alt+Z), backups (Ctrl+W) and BRIEF keys that are not supported. */
typedef struct GeneralCommands
{
    Editor *editor;
} GeneralCommands;

GeneralCommands *general_commands_new(Editor *editor);
void general_commands_free(GeneralCommands *commands);
void general_commands_register(GeneralCommands *commands, Keymap *keymap);

void general_help(void *context);
void general_show_version(void *context);
void general_shell(void *context);
void general_toggle_backups(void *context);

#endif
