#ifndef BLITE_GENERAL_COMMANDS_H
#define BLITE_GENERAL_COMMANDS_H

#include <stdbool.h>

#include "core/editor.h"

/* Help (Alt+H), version (Alt+V), shell (Alt+Z), backups (Ctrl+W) and BRIEF keys that are not supported. */
typedef struct GeneralCommands
{
    Editor *editor;
} GeneralCommands;

GeneralCommands *general_commands_new(Editor *editor);
void general_commands_free(GeneralCommands *self);
void general_commands_register(GeneralCommands *self, Keymap *keymap);

void general_help(void *context);
void general_show_version(void *context);
void general_shell(void *context);
void general_toggle_backups(void *context);
/* Turns the .bak files of saving on or off, and says so on the status line (Ctrl+W and F10 backups). */
void general_set_backups(Editor *editor, bool on);

#endif
