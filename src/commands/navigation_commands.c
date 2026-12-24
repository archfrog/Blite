#include "navigation_commands.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "command_group.h"
#include "cursor_commands.h"
#include "dialogs/popup_list.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "navigation/routine_list_coloring.h"

NavigationCommands *navigation_commands_new(Editor *editor)
{
    NavigationCommands *self = mem_zalloc(sizeof(NavigationCommands));
    self->editor = editor;
    self->finder = routine_finder_new(editor->highlighter);
    ptrlist_init(&self->routines);
    return self;
}

static void free_routine(void *routine)
{
    routine_free(routine);
}

void navigation_commands_free(NavigationCommands *self)
{
    if (self == NULL)
    {
        return;
    }
    ptrlist_clear_with(&self->routines, free_routine);
    ptrlist_free(&self->routines);
    routine_finder_free(self->finder);
    free(self);
}

void navigation_commands_register(NavigationCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "C-g", navigation_go_to_routine, self);
}

/*
 * The width of the routine list's line-number column: the digits of the largest line number, the last one's, as
 * routine_finder_find gives the routines in line order.
 */
static int number_width_of(const PointerList *routines)
{
    if (routines->length == 0)
    {
        return 1;
    }
    const Routine *last = routines->data[routines->length - 1];
    int width = 1;
    for (int number = last->line + 1; number >= 10; number /= 10)
    {
        width++;
    }
    return width;
}

static void routine_items(void *context, StringList *items)
{
    NavigationCommands *self = context;
    int number_width = number_width_of(&self->routines);
    for (int i = 0; i < routine_filter_count(&self->filter); i++)
    {
        const Routine *routine = routine_filter_routine(&self->filter, i);
        StringBuilder item;
        sb_init(&item);
        sb_append_format(&item, "%*d  %s", number_width, routine->line + 1, routine->declaration);
        strlist_add_owned(items, sb_take(&item));
    }
}

static int routine_at_cursor(NavigationCommands *self)
{
    int cursor_line = command_window(self->editor)->cursor_line;
    int selection = 0;
    for (int i = 0; i < self->routines.length; i++)
    {
        const Routine *routine = self->routines.data[i];
        if (routine->line <= cursor_line)
        {
            selection = i;
        }
    }
    return selection;
}

/*
 * After the filter has changed: the frame shows its text, and the routine that was selected stays so if it is still shown, else
 * the first one is.
 */
static PopupResponse filter_changed(NavigationCommands *self, const Routine *selected)
{
    char *text = routine_filter_text(&self->filter);
    popup_list_set_filter(self->editor->popup, text);
    free(text);
    int selection = selected != NULL ? routine_filter_index_of(&self->filter, selected) : -1;
    return popup_response_other_items(selection >= 0 ? selection : 0);
}

static PopupResponse handle_key(void *context, const InputEvent *input, int selection)
{
    NavigationCommands *self = context;
    bool has_routines = routine_filter_count(&self->filter) > 0;
    const Routine *selected = has_routines ? routine_filter_routine(&self->filter, selection) : NULL;
    char name[48];
    input_event_name(input, name, sizeof(name));
    if (input->key == KEY_ENTER || strcmp(name, "C-g") == 0)
    {
        if (selected == NULL)
        {
            return popup_response(false, selection); /* nothing is left to go to: Backspace or Esc */
        }
        editor_window_move_to_index(command_window(self->editor), selected->line, selected->index);
        cursor_center_line(self->editor->cursor);
        return popup_response(true, selection);
    }
    if (input->key == KEY_BACKSPACE)
    {
        routine_filter_remove_last(&self->filter);
        return filter_changed(self, selected);
    }
    if (input_event_is_plain_character(input))
    {
        routine_filter_add(&self->filter, input->character);
        return filter_changed(self, selected);
    }
    return popup_response(false, selection);
}

void navigation_go_to_routine(void *context)
{
    NavigationCommands *self = context;
    Editor *editor = self->editor;
    Document *document = command_document(editor);
    ptrlist_clear_with(&self->routines, free_routine);
    routine_finder_find(self->finder, document, &self->routines);
    if (self->routines.length == 0)
    {
        status_bar_show_error(&editor->status, "No routines found.");
        return;
    }
    StringBuilder title;
    sb_init(&title);
    sb_append(&title, "Routines \xE2\x80\x94 ");
    sb_append(&title, document_display_name(document));
    routine_filter_init(&self->filter, &self->routines);
    RoutineListColoring coloring;
    routine_list_coloring_init(&coloring, &self->filter, number_width_of(&self->routines) + 2);
    PopupColoring popup_coloring = routine_list_coloring_as_popup_coloring(&coloring);
    popup_list_set_filter(editor->popup, "");
    popup_list_show(editor->popup, sb_text(&title), routine_items, routine_at_cursor(self),
                    "\xE2\x86\x91\xE2\x86\x93 select  Enter go to it  typing: only the names holding it  Esc cancel",
                    handle_key, self, &popup_coloring);
    routine_list_coloring_free(&coloring);
    routine_filter_free(&self->filter);
    sb_free(&title);
}
