#include "navigation_commands.h"

#include <stdlib.h>
#include <string.h>

#include "characters/unicode.h"
#include "command_group.h"
#include "cursor_commands.h"
#include "dialogs/popup_list.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "navigation/routine_list_coloring.h"

/* The width of the line-number column of the routine list. */
#define NUMBER_WIDTH 6

NavigationCommands *navigation_commands_new(Editor *editor)
{
    NavigationCommands *commands = mem_zalloc(sizeof(NavigationCommands));
    commands->editor = editor;
    commands->finder = routine_finder_new(editor->highlighter);
    ptrlist_init(&commands->routines);
    return commands;
}

static void free_routine(void *routine)
{
    routine_free(routine);
}

void navigation_commands_free(NavigationCommands *commands)
{
    if (commands == NULL)
    {
        return;
    }
    ptrlist_clear_with(&commands->routines, free_routine);
    ptrlist_free(&commands->routines);
    routine_finder_free(commands->finder);
    free(commands);
}

void navigation_commands_register(NavigationCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "C-g", navigation_go_to_routine, commands);
}

static void routine_items(void *context, StringList *items)
{
    NavigationCommands *commands = context;
    for (int i = 0; i < commands->routines.length; i++)
    {
        const Routine *routine = commands->routines.data[i];
        StringBuilder item;
        sb_init(&item);
        sb_append_format(&item, "%*d  %s", NUMBER_WIDTH, routine->line + 1, routine->declaration);
        strlist_add_owned(items, sb_take(&item));
    }
}

static int routine_at_cursor(NavigationCommands *commands)
{
    int cursor_line = command_window(commands->editor)->cursor_line;
    int selection = 0;
    for (int i = 0; i < commands->routines.length; i++)
    {
        const Routine *routine = commands->routines.data[i];
        if (routine->line <= cursor_line)
        {
            selection = i;
        }
    }
    return selection;
}

static int starts_with_ignoring_case(const char *name, int character)
{
    int first;
    utf8_decode(name, strlen(name), &first, NULL);
    return name[0] != '\0' && unicode_to_lower(first) == unicode_to_lower(character);
}

static int next_starting_with(NavigationCommands *commands, int character, int selection)
{
    int count = commands->routines.length;
    for (int step = 1; step <= count; step++)
    {
        int candidate = (selection + step) % count;
        const Routine *routine = commands->routines.data[candidate];
        if (starts_with_ignoring_case(routine->name, character))
        {
            return candidate;
        }
    }
    return selection;
}

static PopupResponse handle_key(void *context, const InputEvent *input, int selection)
{
    NavigationCommands *commands = context;
    char name[48];
    input_event_name(input, name, sizeof(name));
    if (input->key == KEY_ENTER || strcmp(name, "C-g") == 0)
    {
        const Routine *routine = commands->routines.data[selection];
        editor_window_move_to_index(command_window(commands->editor), routine->line, routine->index);
        cursor_center_line(commands->editor->cursor);
        return popup_response(1, selection);
    }
    if (input_event_is_plain_character(input))
    {
        return popup_response(0, next_starting_with(commands, input->character, selection));
    }
    return popup_response(0, selection);
}

void navigation_go_to_routine(void *context)
{
    NavigationCommands *commands = context;
    Editor *editor = commands->editor;
    Document *document = command_document(editor);
    ptrlist_clear_with(&commands->routines, free_routine);
    routine_finder_find(commands->finder, document, &commands->routines);
    if (commands->routines.length == 0)
    {
        status_bar_show_error(&editor->status, "No routines found.");
        return;
    }
    StringBuilder title;
    sb_init(&title);
    sb_append(&title, "Routines \xE2\x80\x94 ");
    sb_append(&title, document_display_name(document));
    RoutineListColoring coloring;
    routine_list_coloring_init(&coloring, &commands->routines, NUMBER_WIDTH + 2);
    PopupColoring popup_coloring = routine_list_coloring_as_popup_coloring(&coloring);
    popup_list_show(editor->popup, sb_text(&title), routine_items, routine_at_cursor(commands),
                    "\xE2\x86\x91\xE2\x86\x93 select  Enter go to routine  letter: next routine starting with it  Esc cancel",
                    handle_key, commands, &popup_coloring);
    routine_list_coloring_free(&coloring);
    sb_free(&title);
}
