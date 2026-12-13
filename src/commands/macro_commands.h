#ifndef BLITE_MACRO_COMMANDS_H
#define BLITE_MACRO_COMMANDS_H

#include "core/editor.h"

/* Repeat (Ctrl+R) and keystroke macros: remember (F7), pause (Shift+F7), play back (F8). */
typedef struct MacroCommands
{
    Editor *editor;
} MacroCommands;

MacroCommands *macro_commands_new(Editor *editor);
void macro_commands_free(MacroCommands *commands);
void macro_commands_register(MacroCommands *commands, Keymap *keymap);

void macros_repeat(void *context);
void macros_remember(void *context);
void macros_pause_recording(void *context);
void macros_playback(void *context);

#endif
