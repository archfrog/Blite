#ifndef BLITE_WINDOW_COMMANDS_H
#define BLITE_WINDOW_COMMANDS_H

#include "core/editor.h"

/* Windows: change (F1, Shift/Alt+arrow), resize (F2), create (F3), delete (F4), zoom and borders. */
typedef struct WindowCommands
{
    Editor *editor;
} WindowCommands;

WindowCommands *window_commands_new(Editor *editor);
void window_commands_free(WindowCommands *commands);
void window_commands_register(WindowCommands *commands, Keymap *keymap);

void windows_change_window(void *context);
void windows_switch_to(WindowCommands *commands, Direction direction);
void windows_create_window(void *context);
void windows_delete_window(void *context);
void windows_resize_window(void *context);
void windows_toggle_zoom(void *context);
void windows_toggle_borders(void *context);

#endif
