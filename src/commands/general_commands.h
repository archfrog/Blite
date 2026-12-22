#ifndef BLITE_GENERAL_COMMANDS_H
#define BLITE_GENERAL_COMMANDS_H

#include <stdbool.h>

#include "core/editor.h"

/* Help (Alt+H), version (Alt+V), shell (Alt+Z), F10 run, backups (Ctrl+W) and BRIEF keys that are not supported. */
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
/*
 * F10 run: runs `command` with the system's shell in Blite's current folder, with the terminal given to it as for Alt+Z, and
 * puts what it wrote into a read-only buffer without a file, called "(run: COMMAND)": the one of the run before, if it is still
 * read-only, else a new one. The status line tells how it ended.
 */
void general_run(Editor *editor, const char *command);
void general_toggle_backups(void *context);
/* Turns the .bak files of saving on or off, and says so on the status line (Ctrl+W and F10 backups). */
void general_set_backups(Editor *editor, bool on);

#endif
