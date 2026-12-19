#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "commands/block_commands.h"
#include "commands/bookmark_commands.h"
#include "commands/cursor_commands.h"
#include "commands/editing_commands.h"
#include "commands/extended_commands.h"
#include "commands/file_commands.h"
#include "commands/general_commands.h"
#include "commands/macro_commands.h"
#include "commands/navigation_commands.h"
#include "commands/search_commands.h"
#include "commands/window_commands.h"
#include "dialogs/popup_list.h"
#include "dialogs/prompter.h"
#include "document_list.h"
#include "editing/line_shift.h"
#include "file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/file_system.h"
#include "rendering/editor_renderer.h"
#include "rendering/themes.h"
#include "sessions/session.h"
#include "wildcards.h"

#define PASTE_COMMAND "paste"

/* ---- DocumentHost ---- */

static int host_command_sequence(void *context)
{
    return ((Editor *)context)->command_sequence;
}

static CursorPosition host_command_start_cursor(void *context)
{
    return ((Editor *)context)->command_start_cursor;
}

static void host_lines_changed(void *context, Document *document, int line, int delta)
{
    Editor *editor = context;
    if (editor->windows != NULL)
    {
        PointerList windows;
        ptrlist_init(&windows);
        window_manager_list_windows(editor->windows, &windows);
        for (int i = 0; i < windows.length; i++)
        {
            EditorWindow *window = windows.data[i];
            if (window->document == document && window != editor->windows->current)
            {
                window->cursor_line = line_shift_apply(window->cursor_line, line, delta);
                window->top_line = line_shift_apply(window->top_line, line, delta);
            }
        }
        ptrlist_free(&windows);
    }
    Mark *mark = document_mark(document);
    if (mark != NULL)
    {
        mark->line = line_shift_apply(mark->line, line, delta);
    }
    CursorPosition saved = document_saved_cursor(document);
    saved.line = line_shift_apply(saved.line, line, delta);
    document_set_saved_cursor(document, saved);
    bookmark_table_adjust_lines(&editor->bookmarks, document, line, delta);
}

/* ---- construction ---- */

Editor *editor_new(Terminal *terminal, EditorSettings *settings)
{
    Editor *editor = mem_zalloc(sizeof(Editor));
    editor->terminal = terminal;
    editor->settings = settings;
    editor->theme = themes_find(settings->theme_name);
    if (editor->theme == NULL)
    {
        editor->theme = &theme_brief;
    }
    editor->color_depth = settings->has_color_depth ? settings->color_depth : color_depth_detect();
    StringList sequences;
    strlist_init(&sequences);
    theme_sequences(editor->theme, editor->color_depth, &sequences);
    editor->screen = screen_new(&sequences);
    strlist_free(&sequences);
    screen_set_bright_cursor_cell(editor->screen, terminal->needs_bright_cursor_cell);
    screen_set_cursor_cell_codes(editor->screen, editor->theme->linux_console_cursor_codes);
    terminal_set_cursor_color(terminal, editor->theme->cursor_color);
    editor->highlighter = syntax_highlighter_new(syntax_library_load(), editor->screen,
                                                 syntax_color_mapper(editor->theme, editor->color_depth),
                                                 settings->syntax_coloring);
    editor->host.context = editor;
    editor->host.command_sequence = host_command_sequence;
    editor->host.command_start_cursor = host_command_start_cursor;
    editor->host.lines_changed = host_lines_changed;
    editor->documents = document_list_new(&editor->host, editor->highlighter, settings);
    input_queue_init(&editor->input, terminal);
    status_bar_init(&editor->status);
    editor->renderer = editor_renderer_new(editor);
    editor->prompter = prompter_new(editor);
    editor->popup = popup_list_new(editor);
    editor->keymap = keymap_new();
    bookmark_table_init(&editor->bookmarks);
    editor->searcher = document_searcher_new();
    editor->insert_mode = 1;

    editor->cursor = cursor_commands_new(editor);
    editor->editing = editing_commands_new(editor);
    editor->blocks = block_commands_new(editor);
    editor->search = search_commands_new(editor);
    editor->files = file_commands_new(editor);
    editor->window_commands = window_commands_new(editor);
    editor->macros = macro_commands_new(editor);
    editor->bookmark_commands = bookmark_commands_new(editor);
    editor->general = general_commands_new(editor);
    editor->extended = extended_commands_new(editor);
    editor->navigation = navigation_commands_new(editor);

    cursor_commands_register(editor->cursor, editor->keymap);
    editing_commands_register(editor->editing, editor->keymap);
    block_commands_register(editor->blocks, editor->keymap);
    search_commands_register(editor->search, editor->keymap);
    file_commands_register(editor->files, editor->keymap);
    window_commands_register(editor->window_commands, editor->keymap);
    macro_commands_register(editor->macros, editor->keymap);
    bookmark_commands_register(editor->bookmark_commands, editor->keymap);
    general_commands_register(editor->general, editor->keymap);
    extended_commands_register(editor->extended, editor->keymap);
    navigation_commands_register(editor->navigation, editor->keymap);
    return editor;
}

void editor_free(Editor *editor)
{
    if (editor == NULL)
    {
        return;
    }
    cursor_commands_free(editor->cursor);
    editing_commands_free(editor->editing);
    block_commands_free(editor->blocks);
    search_commands_free(editor->search);
    file_commands_free(editor->files);
    window_commands_free(editor->window_commands);
    macro_commands_free(editor->macros);
    bookmark_commands_free(editor->bookmark_commands);
    general_commands_free(editor->general);
    extended_commands_free(editor->extended);
    navigation_commands_free(editor->navigation);
    window_manager_free(editor->windows);
    document_list_free(editor->documents);
    SyntaxLibrary *library = syntax_highlighter_library(editor->highlighter);
    syntax_highlighter_free(editor->highlighter);
    syntax_library_free(library);
    document_searcher_free(editor->searcher);
    keymap_free(editor->keymap);
    popup_list_free(editor->popup);
    prompter_free(editor->prompter);
    editor_renderer_free(editor->renderer);
    status_bar_free(&editor->status);
    input_queue_free(&editor->input);
    scrap_free(editor->scrap);
    session_free(editor->session);
    screen_free(editor->screen);
    free(editor);
}

/* ---- start, run ---- */

static Document *restore_session_buffers(Editor *editor, StringList *messages)
{
    Session *session = editor->session;
    Document *current = NULL;
    char *folder = fs_current_directory();
    const SessionEntryList *buffers = session_buffers(session);
    for (int i = 0; i < buffers->length; i++)
    {
        const SessionEntry *entry = &buffers->data[i];
        if (!fs_file_exists(entry->full_path))
        {
            continue;
        }
        char *relative = fs_relative_path(folder, entry->full_path);
        int new_file;
        char *error = NULL;
        Document *document = document_list_open(editor->documents, relative, &new_file, &error);
        if (error != NULL)
        {
            strlist_add_owned(messages, error);
        }
        free(relative);
        if (document != NULL)
        {
            document_set_saved_cursor(document, cursor_position(entry->line, entry->column));
            document_set_saved_top_line(document, entry->top_line);
            /* Opening it has found out whether the file itself is read-only now, whatever the session says. */
            if (entry->access == DOCUMENT_READ_ONLY)
            {
                document_set_access(document, DOCUMENT_READ_ONLY);
            }
        }
        if (document != NULL && (current == NULL || file_names_same_path(entry->full_path, session_current_path(session))))
        {
            current = document;
        }
    }
    free(folder);
    int count = document_list_count(editor->documents);
    if (count > 0)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "Session restored: %d %s", count, count == 1 ? "buffer." : "buffers.");
        strlist_add_owned(messages, sb_take(&message));
    }
    return current;
}

/* A window for a remembered one: its file at its position if that file is open, otherwise `fallback` where it was left. */
static EditorWindow *restore_window(Editor *editor, const SessionLayoutNode *node, Document *fallback)
{
    Document *document = node->full_path[0] != '\0' ? document_list_find(editor->documents, node->full_path) : NULL;
    if (document == NULL)
    {
        EditorWindow *window = editor_window_new(fallback);
        editor_window_restore_position(window);
        return window;
    }
    EditorWindow *window = editor_window_new(document);
    window->cursor_line = node->line;
    window->cursor_column = node->column;
    window->top_line = node->top_line;
    window->left_column = node->left_column;
    return window;
}

/* The tiles and windows of a remembered layout; *current is set to the first window marked current. */
static TileNode *restore_tiles(Editor *editor, const SessionLayoutNode *node, Document *fallback, EditorWindow **current)
{
    if (!node->is_split)
    {
        EditorWindow *window = restore_window(editor, node, fallback);
        if (node->is_current && *current == NULL)
        {
            *current = window;
        }
        return tile_node_new(window);
    }
    TileNode *first = restore_tiles(editor, node->first, fallback, current);
    TileNode *second = restore_tiles(editor, node->second, fallback, current);
    return tile_node_new_split(node->side_by_side, node->ratio, first, second);
}

/* The windows of the session's layout, or of a single window showing `first` if it has none. */
static WindowManager *restore_windows(Editor *editor, Document *first)
{
    const SessionLayoutNode *layout = session_layout(editor->session);
    if (layout == NULL)
    {
        EditorWindow *window = editor_window_new(first);
        editor_window_restore_position(window);
        return window_manager_new(window);
    }
    EditorWindow *current = NULL;
    TileNode *root = restore_tiles(editor, layout, first, &current);
    if (current == NULL)
    {
        PointerList windows;
        ptrlist_init(&windows);
        tile_node_collect_windows(root, &windows);
        current = windows.data[0];
        ptrlist_free(&windows);
    }
    return window_manager_new_from_tree(root, current, session_is_zoomed(editor->session));
}

/* Sets the remembered bookmarks whose files are open. */
static void restore_bookmarks(Editor *editor)
{
    for (int number = 1; number <= BOOKMARK_COUNT; number++)
    {
        const SessionBookmark *bookmark = session_bookmark(editor->session, number);
        Document *document = bookmark != NULL ? document_list_find(editor->documents, bookmark->full_path) : NULL;
        if (document != NULL)
        {
            bookmark_table_set(&editor->bookmarks, number, document, bookmark->line, bookmark->column);
        }
    }
}

/*
 * Opens the [startup] files (paths as written in the global file, with "~" and "/"); returns the first one opened, or NULL.
 * A file that does not exist is reported, not created, so a mistyped name does not give an empty buffer at every start.
 */
static Document *open_startup_files(Editor *editor, const StringList *startup, StringList *messages)
{
    Document *first = NULL;
    for (int i = 0; i < startup->length; i++)
    {
        char *name = file_names_from_portable(startup->data[i]);
        if (!wildcards_has_wildcards(name) && !fs_file_exists(name))
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "Startup file %s not found.", startup->data[i]);
            strlist_add_owned(messages, sb_take(&message));
            free(name);
            continue;
        }
        PointerList opened;
        ptrlist_init(&opened);
        char *error = NULL;
        if (!document_list_open_matching(editor->documents, name, &opened, messages, &error))
        {
            strlist_add_owned(messages, error);
        }
        if (first == NULL && opened.length > 0)
        {
            first = opened.data[0];
        }
        ptrlist_free(&opened);
        free(name);
    }
    return first;
}

void editor_start(Editor *editor, const CommandLine *command_line, const ConfigFile *project)
{
    const StringList *file_specifications = &command_line->files;
    int start_line = command_line->start_line;
    StringList messages;
    strlist_init(&messages);
    for (int i = 0; i < command_line->messages.length; i++)
    {
        strlist_add(&messages, command_line->messages.data[i]);
    }
    if (editor->settings->use_session)
    {
        editor->session = session_new(project);
    }
    Document *first = editor->session != NULL ? restore_session_buffers(editor, &messages) : NULL;
    Document *first_named = NULL; /* the first file of the command line */
    for (int i = 0; i < file_specifications->length; i++)
    {
        PointerList opened;
        ptrlist_init(&opened);
        char *error = NULL;
        if (!document_list_open_matching(editor->documents, file_specifications->data[i], &opened, &messages, &error))
        {
            strlist_add_owned(&messages, error);
        }
        for (int j = 0; command_line->read_only && j < opened.length; j++)
        {
            if (!document_is_new(opened.data[j]))
            {
                document_set_access(opened.data[j], DOCUMENT_READ_ONLY);
            }
        }
        if (first_named == NULL && opened.length > 0)
        {
            first_named = opened.data[0];
        }
        ptrlist_free(&opened);
    }
    if (first == NULL)
    {
        first = first_named;
    }
    Document *first_startup = open_startup_files(editor, &command_line->startup, &messages);
    if (first == NULL)
    {
        first = first_startup;
    }
    if (first == NULL)
    {
        first = document_list_count(editor->documents) > 0 ? document_list_get(editor->documents, 0)
                                                           : document_list_create_empty(editor->documents);
    }
    if (editor->session != NULL)
    {
        editor->windows = restore_windows(editor, first);
        restore_bookmarks(editor);
    }
    else
    {
        EditorWindow *first_window = editor_window_new(first);
        editor_window_restore_position(first_window);
        editor->windows = window_manager_new(first_window);
    }
    EditorWindow *window = editor->windows->current;
    if (first_named != NULL && window->document != first_named)
    {
        editor_window_show(window, first_named);
    }
    if (start_line > 0)
    {
        window->cursor_line = clamp(start_line - 1, 0, document_line_count(window->document) - 1);
        window->cursor_column = 0;
    }
    if (messages.length > 0)
    {
        StringBuilder text;
        sb_init(&text);
        for (int i = 0; i < messages.length; i++)
        {
            if (i > 0)
            {
                sb_append(&text, "  ");
            }
            sb_append(&text, messages.data[i]);
        }
        status_bar_show(&editor->status, sb_text(&text));
        sb_free(&text);
    }
    else
    {
        status_bar_show(&editor->status, "Blite " EDITOR_VERSION " \xE2\x80\x94 BRIEF Lite.  Alt+H for help.");
    }
    strlist_free(&messages);
}

void editor_change_colors(Editor *editor, const Theme *theme, ColorDepth depth)
{
    editor->theme = theme;
    editor->color_depth = depth;
    StringList sequences;
    strlist_init(&sequences);
    theme_sequences(theme, depth, &sequences);
    screen_set_colors(editor->screen, &sequences);
    strlist_free(&sequences);
    screen_set_cursor_cell_codes(editor->screen, theme->linux_console_cursor_codes);
    terminal_set_cursor_color(editor->terminal, theme->cursor_color);
    syntax_highlighter_recolor(editor->highlighter, syntax_color_mapper(theme, depth));
}

int editor_save_session(Editor *editor, char **error)
{
    *error = NULL;
    if (editor->session == NULL)
    {
        return 0;
    }
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(editor->windows, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        if (windows.data[i] != editor_current_window(editor))
        {
            editor_window_remember_position(windows.data[i]);
        }
    }
    ptrlist_free(&windows);
    editor_window_remember_position(editor_current_window(editor));
    session_update(editor->session, &editor->documents->documents, editor_current_document(editor), editor->windows,
                   &editor->bookmarks);
    return session_save(editor->session, error);
}

void editor_run(Editor *editor)
{
    while (!editor->quit_requested)
    {
        editor_renderer_render(editor->renderer);
        InputEvent input = input_queue_next(&editor->input);
        editor_dispatch(editor, &input);
        input_event_dispose(&input);
    }
}

void editor_request_quit(Editor *editor)
{
    editor->quit_requested = 1;
}

static int continues_typing(const Editor *editor, const InputEvent *input)
{
    return input_event_is_plain_character(input) && strcmp(editor->last_command, SELF_INSERT_COMMAND) == 0 &&
           !character_is_white_space(input->character);
}

void editor_dispatch(Editor *editor, InputEvent *input)
{
    if (input->kind == INPUT_REDRAW)
    {
        return;
    }
    status_bar_clear(&editor->status);
    editor_clear_highlight(editor);
    if (!continues_typing(editor, input))
    {
        editor->command_sequence++;
        editor->command_start_cursor = editor_window_cursor(editor_current_window(editor));
    }
    if (input->kind == INPUT_PASTE)
    {
        snprintf(editor->current_command, COMMAND_NAME_SIZE, "%s", PASTE_COMMAND);
        int length;
        int *text = utf8_code_points(input->pasted_text != NULL ? input->pasted_text : "", &length);
        editing_insert_text(editor->editing, text, length);
        free(text);
        snprintf(editor->last_command, COMMAND_NAME_SIZE, "%s", editor->current_command);
        return;
    }
    input_event_name(input, editor->current_command, COMMAND_NAME_SIZE);
    Command command;
    if (keymap_find(editor->keymap, editor->current_command, &command))
    {
        command.function(command.context);
    }
    else if (input_event_is_plain_character(input))
    {
        snprintf(editor->current_command, COMMAND_NAME_SIZE, "%s", SELF_INSERT_COMMAND);
        editing_self_insert(editor->editing, input->character);
    }
    /* A repeated command (Ctrl+R) dispatches again, so the innermost name is remembered. */
    snprintf(editor->last_command, COMMAND_NAME_SIZE, "%s", editor->current_command);
}

/* ---- accessors ---- */

EditorWindow *editor_current_window(const Editor *editor)
{
    return editor->windows->current;
}

Document *editor_current_document(const Editor *editor)
{
    return editor->windows->current->document;
}

void editor_set_scrap(Editor *editor, Scrap *scrap)
{
    scrap_free(editor->scrap);
    editor->scrap = scrap;
}

void editor_set_highlight(Editor *editor, Document *document, TextPosition start, TextPosition end)
{
    editor->has_highlight = 1;
    editor->highlight.document = document;
    editor->highlight.start = start;
    editor->highlight.end = end;
}

void editor_clear_highlight(Editor *editor)
{
    editor->has_highlight = 0;
}
