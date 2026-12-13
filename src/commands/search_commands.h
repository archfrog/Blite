#ifndef BLITE_SEARCH_COMMANDS_H
#define BLITE_SEARCH_COMMANDS_H

#include "core/editor.h"
#include "searching/search_settings.h"

/* Search (F5, Alt+F5, Shift+F5) and translate (F6, Alt+F6, Shift+F6) with BRIEF patterns. */
typedef struct SearchCommands
{
    Editor *editor;
    SearchSettings options;
} SearchCommands;

SearchCommands *search_commands_new(Editor *editor);
void search_commands_free(SearchCommands *commands);
void search_commands_register(SearchCommands *commands, Keymap *keymap);

void search_forward(void *context);
void search_backward(void *context);
void search_again(void *context);
void search_translate_forward(void *context);
void search_translate_backward(void *context);
void search_translate_again(void *context);
void search_toggle_case_sensitivity(void *context);
void search_toggle_regular_expressions(void *context);

#endif
