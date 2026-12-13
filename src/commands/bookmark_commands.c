#include "bookmark_commands.h"

#include <stdio.h>
#include <stdlib.h>

#include "command_group.h"
#include "core/document_list.h"
#include "foundation/memory.h"

BookmarkCommands *bookmark_commands_new(Editor *editor)
{
    BookmarkCommands *commands = mem_zalloc(sizeof(BookmarkCommands));
    commands->editor = editor;
    return commands;
}

void bookmark_commands_free(BookmarkCommands *commands)
{
    free(commands);
}

#define DROP_FUNCTION(number) \
    static void drop_##number(void *context) \
    { \
        bookmarks_drop(context, number); \
    }

DROP_FUNCTION(1)
DROP_FUNCTION(2)
DROP_FUNCTION(3)
DROP_FUNCTION(4)
DROP_FUNCTION(5)
DROP_FUNCTION(6)
DROP_FUNCTION(7)
DROP_FUNCTION(8)
DROP_FUNCTION(9)
DROP_FUNCTION(10)

void bookmark_commands_register(BookmarkCommands *commands, Keymap *keymap)
{
    static const CommandFunction drops[] = { drop_10, drop_1, drop_2, drop_3, drop_4, drop_5, drop_6, drop_7, drop_8, drop_9 };
    for (int digit = 0; digit <= 9; digit++)
    {
        char name[8];
        snprintf(name, sizeof(name), "M-%d", digit);
        keymap_bind(keymap, name, drops[digit], commands);
    }
    keymap_bind(keymap, "M-j", bookmarks_jump, commands);
}

void bookmarks_drop(BookmarkCommands *commands, int number)
{
    Editor *editor = commands->editor;
    EditorWindow *window = command_window(editor);
    bookmark_table_set(&editor->bookmarks, number, window->document, window->cursor_line, window->cursor_column);
    status_bar_show(&editor->status, "Bookmark dropped.");
}

static EditorWindow *find_window_showing(Editor *editor, const Bookmark *bookmark)
{
    if (editor->windows->is_zoomed)
    {
        return NULL;
    }
    EditorWindow *found = NULL;
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(editor->windows, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        EditorWindow *window = windows.data[i];
        if (window->document == bookmark->document)
        {
            found = window;
        }
    }
    ptrlist_free(&windows);
    return found;
}

void bookmarks_jump(void *context)
{
    Editor *editor = ((BookmarkCommands *)context)->editor;
    char *answer = prompter_ask(editor->prompter, "Go to bookmark [1-10]: ", "", "bookmark", 0);
    if (answer == NULL || answer[0] == '\0')
    {
        free(answer);
        return;
    }
    char *end;
    long parsed = strtol(answer, &end, 10);
    while (*end == ' ' || *end == '\t')
    {
        end++;
    }
    int number = end != answer && *end == '\0' ? (int)parsed : -1;
    free(answer);
    if (number == 0)
    {
        number = BOOKMARK_COUNT;
    }
    Bookmark *bookmark = bookmark_table_get(&editor->bookmarks, number);
    if (bookmark == NULL)
    {
        status_bar_show_error(&editor->status, "No such bookmark.");
        return;
    }
    if (document_list_index_of(editor->documents, bookmark->document) < 0)
    {
        status_bar_show_error(&editor->status, "That bookmark's buffer has been deleted.");
        return;
    }
    if (bookmark->document != command_document(editor))
    {
        EditorWindow *showing = find_window_showing(editor, bookmark);
        if (showing != NULL)
        {
            editor->windows->current = showing;
        }
        else
        {
            editor_window_show(command_window(editor), bookmark->document);
        }
    }
    EditorWindow *window = command_window(editor);
    window->cursor_line = bookmark->line;
    window->cursor_column = bookmark->column;
    editor_window_clamp_to_document(window);
}
