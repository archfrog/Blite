#ifndef BLITE_NAVIGATION_COMMANDS_H
#define BLITE_NAVIGATION_COMMANDS_H

#include "core/editor.h"
#include "dialogs/list_filter.h"
#include "navigation/routine_finder.h"

/* Go to routine (Ctrl+G): lists the routines of the buffer and jumps to the chosen one. */
typedef struct NavigationCommands
{
    Editor *editor;
    RoutineFinder *finder;
    PointerList routines; /* Routine*, owned */
    ListFilter filter;    /* of the routine list, which searches the names; while it is shown */
} NavigationCommands;

NavigationCommands *navigation_commands_new(Editor *editor);
void navigation_commands_free(NavigationCommands *self);
void navigation_commands_register(NavigationCommands *self, Keymap *keymap);

void navigation_go_to_routine(void *context);

#endif
