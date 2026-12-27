#include "editor.h"

#include <stdbool.h>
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
#include "commands/file_reloader.h"
#include "commands/general_commands.h"
#include "commands/macro_commands.h"
#include "commands/navigation_commands.h"
#include "commands/search_commands.h"
#include "commands/window_commands.h"
#include "configuration/user_folder.h"
#include "dialogs/error_popup.h"
#include "dialogs/help_browser.h"
#include "dialogs/popup_list.h"
#include "dialogs/prompter.h"
#include "document_list.h"
#include "editing/line_shift.h"
#include "file_names.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/file_system.h"
#include "platform/system_errors.h"
#include "rendering/editor_renderer.h"
#include "rendering/themes.h"
#include "sessions/recovery_store.h"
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
    Editor *self = context;
    if (self->windows != NULL)
    {
        PointerList windows;
        ptrlist_init(&windows);
        window_manager_list_windows(self->windows, &windows);
        for (int i = 0; i < windows.length; i++)
        {
            EditorWindow *window = windows.data[i];
            if (window->document == document && window != self->windows->current)
            {
                window->cursor_line = line_shift_apply(window->cursor_line, line, delta);
                window->top_line = line_shift_apply(window->top_line, line, delta);
            }
        }
        ptrlist_free(&windows);
    }
    Mark *mark = document_mark(document);
    if (mark != NULL)
        mark->line = line_shift_apply(mark->line, line, delta);
    CursorPosition saved = document_saved_cursor(document);
    saved.line = line_shift_apply(saved.line, line, delta);
    document_set_saved_cursor(document, saved);
    bookmark_table_adjust_lines(&self->bookmarks, document, line, delta);
}

/* ---- construction ---- */

/* Where the recovery files go: "recovery" in the user's state folder; NULL if there is no home folder. */
static char *recovery_folder(void)
{
    char *state = user_folder_state_path();
    if (state == NULL)
        return NULL;
    char *folder = fs_join(state, "recovery");
    free(state);
    return folder;
}

/* Autosave: wait for input only so long when a modified buffer has changes that no recovery file has yet. */
static int host_idle_timeout(void *context)
{
    Editor *self = context;
    if (self->settings->autosave_seconds <= 0 || !recovery_store_is_behind(self->recovery, &self->documents->documents))
        return -1;
    return self->settings->autosave_seconds * 1000;
}

static void host_on_idle(void *context)
{
    Editor *self = context;
    if (recovery_store_update(self->recovery, &self->documents->documents) == 0)
    {
        self->autosave_failed = false;
        return;
    }
    status_bar_show_error(&self->status, "Autosave failed: a recovery file could not be written.");
    if (!self->autosave_failed)
    {
        self->autosave_failed = true;
        self->shows_autosave_failure = true;
    }
}

/* The popup about a failed autosave, once until a recovery file can be written again, as the changes are at risk. */
static void show_autosave_failure(Editor *self)
{
    self->shows_autosave_failure = false;
    error_popup_show(self,
                     "Autosave failed: a recovery file could not be written, so your changes are safe only once you save them. "
                     "Blite keeps trying, and says so only on the status line until it has succeeded.",
                     "Enter/Esc=close");
}

/*
 * The files named at the start (command line, [startup], session) that could not be opened, each in a popup (Mikael's choice),
 * as no buffer shows them: a missing folder, a folder in place of a file, a file that can't be read.
 */
static void show_open_errors(Editor *self)
{
    for (int i = 0; i < self->open_errors.length; i++)
        error_popup_show(self, self->open_errors.data[i], "Enter/Esc=close");
    strlist_clear(&self->open_errors);
}

/* The failed system calls that could not be reported where they happened, each in a popup, so that the user can report them. */
static void show_system_errors(Editor *self)
{
    char *failure;
    while ((failure = system_errors_take()) != NULL)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, failure);
        /* No period after the address, so that it can't be copied along with it. */
        sb_append(&message, " This is likely a bug in Blite or a problem with the system; please report it at "
                  EDITOR_ISSUES_PAGE);
        error_popup_show(self, sb_text(&message), "Enter/Esc=close");
        sb_free(&message);
        free(failure);
    }
}

/*
 * Blite is being stopped from outside (the terminal was closed, the system shuts down): the changes of modified buffers go to
 * recovery files, the session is saved as at a normal exit, and Blite ends at once. Nothing is asked, and no file is saved.
 */
static void host_on_stop(void *context)
{
    Editor *self = context;
    recovery_store_update(self->recovery, &self->documents->documents);
    if (self->windows != NULL)
    {
        char *error = NULL;
        if (editor_save_session(self, &error) != 0)
            free(error);
    }
    terminal_close(self->terminal);
    exit(EXIT_FAILURE);
}

static void set_cursor_colors(Editor *self)
{
    StringList colors;
    strlist_init(&colors);
    theme_cursor_colors(self->theme, self->color_depth, &colors);
    screen_set_cursor_colors(self->screen, &colors);
    strlist_free(&colors);
}

/* Binds the keys of every command group. Without an editor (NULL), the commands get no object: only to list the keys. */
static void bind_keys(Editor *self, Keymap *keymap)
{
    cursor_commands_register(self != NULL ? self->cursor : NULL, keymap);
    editing_commands_register(self != NULL ? self->editing : NULL, keymap);
    block_commands_register(self != NULL ? self->blocks : NULL, keymap);
    search_commands_register(self != NULL ? self->search : NULL, keymap);
    file_commands_register(self != NULL ? self->files : NULL, keymap);
    window_commands_register(self != NULL ? self->window_commands : NULL, keymap);
    macro_commands_register(self != NULL ? self->macros : NULL, keymap);
    bookmark_commands_register(self != NULL ? self->bookmark_commands : NULL, keymap);
    general_commands_register(self != NULL ? self->general : NULL, keymap);
    extended_commands_register(self != NULL ? self->extended : NULL, keymap);
    navigation_commands_register(self != NULL ? self->navigation : NULL, keymap);
}

Editor *editor_new(Terminal *terminal, EditorSettings *settings)
{
    Editor *self = mem_zalloc(sizeof(Editor));
    self->terminal = terminal;
    self->settings = settings;
    self->theme = themes_find(settings->theme_name);
    if (self->theme == NULL)
        self->theme = &theme_brief;
    self->color_depth = settings->has_color_depth ? settings->color_depth : color_depth_detect();
    StringList sequences;
    strlist_init(&sequences);
    theme_sequences(self->theme, self->color_depth, &sequences);
    self->screen = screen_new(&sequences);
    strlist_free(&sequences);
    screen_set_bright_cursor_cell(self->screen, terminal->needs_bright_cursor_cell);
    screen_set_cursor_cell_codes(self->screen, self->theme->linux_console_cursor_codes);
    set_cursor_colors(self);
    self->highlighter = syntax_highlighter_new(syntax_library_load(settings->syntax_folder), self->screen,
                                               syntax_color_mapper(self->theme, self->color_depth),
                                               settings->syntax_coloring);
    self->host.context = self;
    self->host.command_sequence = host_command_sequence;
    self->host.command_start_cursor = host_command_start_cursor;
    self->host.lines_changed = host_lines_changed;
    self->documents = document_list_new(&self->host, self->highlighter, settings);
    input_queue_init(&self->input, terminal);
    char *folder = recovery_folder();
    self->recovery = recovery_store_new(folder);
    free(folder);
    InputQueueHost input_host;
    input_host.context = self;
    input_host.idle_timeout = host_idle_timeout;
    input_host.on_idle = host_on_idle;
    input_host.on_stop = host_on_stop;
    input_queue_set_host(&self->input, &input_host);
    status_bar_init(&self->status);
    strlist_init(&self->open_errors);
    self->renderer = editor_renderer_new(self);
    self->prompter = prompter_new(self);
    self->popup = popup_list_new(self);
    self->help = help_browser_new(self);
    self->keymap = keymap_new();
    bookmark_table_init(&self->bookmarks);
    self->searcher = document_searcher_new();
    self->insert_mode = true;
    shared_clipboard_init(&self->clipboard, terminal);

    self->cursor = cursor_commands_new(self);
    self->editing = editing_commands_new(self);
    self->blocks = block_commands_new(self);
    self->search = search_commands_new(self);
    self->files = file_commands_new(self);
    self->reloader = file_reloader_new(self);
    self->window_commands = window_commands_new(self);
    self->macros = macro_commands_new(self);
    self->bookmark_commands = bookmark_commands_new(self);
    self->general = general_commands_new(self);
    self->extended = extended_commands_new(self);
    self->navigation = navigation_commands_new(self);

    bind_keys(self, self->keymap);
    return self;
}

void editor_key_names(StringList *names)
{
    Keymap *keymap = keymap_new();
    bind_keys(NULL, keymap);
    keymap_names(keymap, names);
    keymap_free(keymap);
}

void editor_free(Editor *self)
{
    if (self == NULL)
        return;
    strlist_free(&self->open_errors);
    cursor_commands_free(self->cursor);
    editing_commands_free(self->editing);
    block_commands_free(self->blocks);
    search_commands_free(self->search);
    file_commands_free(self->files);
    file_reloader_free(self->reloader);
    window_commands_free(self->window_commands);
    macro_commands_free(self->macros);
    bookmark_commands_free(self->bookmark_commands);
    general_commands_free(self->general);
    extended_commands_free(self->extended);
    navigation_commands_free(self->navigation);
    window_manager_free(self->windows);
    document_list_free(self->documents);
    SyntaxLibrary *library = syntax_highlighter_library(self->highlighter);
    syntax_highlighter_free(self->highlighter);
    syntax_library_free(library);
    document_searcher_free(self->searcher);
    keymap_free(self->keymap);
    help_browser_free(self->help);
    popup_list_free(self->popup);
    prompter_free(self->prompter);
    editor_renderer_free(self->renderer);
    status_bar_free(&self->status);
    input_queue_free(&self->input);
    scrap_free(self->scrap);
    shared_clipboard_free(&self->clipboard);
    session_free(self->session);
    recovery_store_free(self->recovery);
    screen_free(self->screen);
    free(self);
}

/* ---- start, run ---- */

static Document *restore_session_buffers(Editor *self, StringList *messages)
{
    Session *session = self->session;
    Document *current = NULL;
    char *folder = fs_current_directory();
    const SessionEntryList *buffers = session_buffers(session);
    for (int i = 0; i < buffers->length; i++)
    {
        const SessionEntry *entry = &buffers->data[i];
        if (!fs_file_exists(entry->full_path))
            continue;
        char *relative = fs_relative_path(folder, entry->full_path);
        bool new_file;
        char *error = NULL;
        Document *document = document_list_open(self->documents, relative, NULL, &new_file, messages, &error);
        if (error != NULL)
            strlist_add_owned(&self->open_errors, error);
        free(relative);
        if (document != NULL)
        {
            document_set_saved_cursor(document, cursor_position(entry->line, entry->column));
            document_set_saved_top_line(document, entry->top_line);
            /* Opening it has found out whether the file itself is read-only now, whatever the session says. */
            if (entry->access == DOCUMENT_READ_ONLY)
                document_set_access(document, DOCUMENT_READ_ONLY);
            document_set_wrap(document, entry->wraps, entry->wrap_margin);
            if (entry->has_tab_stops)
                document_set_tab_stops(document, &entry->tab_stops);
        }
        if (document != NULL && (current == NULL || file_names_same_path(entry->full_path, session_current_path(session))))
            current = document;
    }
    free(folder);
    int count = document_list_count(self->documents);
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
static EditorWindow *restore_window(Editor *self, const SessionLayoutNode *node, Document *fallback)
{
    Document *document = node->full_path[0] != '\0' ? document_list_find(self->documents, node->full_path) : NULL;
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
static TileNode *restore_tiles(Editor *self, const SessionLayoutNode *node, Document *fallback, EditorWindow **current)
{
    if (!node->is_split)
    {
        EditorWindow *window = restore_window(self, node, fallback);
        if (node->is_current && *current == NULL)
            *current = window;
        return tile_node_new(window);
    }
    TileNode *first = restore_tiles(self, node->first, fallback, current);
    TileNode *second = restore_tiles(self, node->second, fallback, current);
    return tile_node_new_split(node->side_by_side, node->ratio, first, second);
}

/* The windows of the session's layout, or of a single window showing `first` if it has none. */
static WindowManager *restore_windows(Editor *self, Document *first)
{
    const SessionLayoutNode *layout = session_layout(self->session);
    if (layout == NULL)
    {
        EditorWindow *window = editor_window_new(first);
        editor_window_restore_position(window);
        return window_manager_new(window);
    }
    EditorWindow *current = NULL;
    TileNode *root = restore_tiles(self, layout, first, &current);
    if (current == NULL)
    {
        PointerList windows;
        ptrlist_init(&windows);
        tile_node_collect_windows(root, &windows);
        current = windows.data[0];
        ptrlist_free(&windows);
    }
    return window_manager_new_from_tree(root, current, session_is_zoomed(self->session));
}

/* Sets the remembered bookmarks whose files are open. */
static void restore_bookmarks(Editor *self)
{
    for (int number = 1; number <= BOOKMARK_COUNT; number++)
    {
        const SessionBookmark *bookmark = session_bookmark(self->session, number);
        Document *document = bookmark != NULL ? document_list_find(self->documents, bookmark->full_path) : NULL;
        if (document != NULL)
            bookmark_table_set(&self->bookmarks, number, document, bookmark->line, bookmark->column);
    }
}

/*
 * Opens the [startup] files (paths as written in the global file, with "~" and "/"); returns the first one opened, or NULL.
 * A file that does not exist is reported, not created, so a mistyped name does not give an empty buffer at every start.
 */
static Document *open_startup_files(Editor *self, const StringList *startup, StringList *messages)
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
        if (!document_list_open_matching(self->documents, name, NULL, &opened, messages, &error))
            strlist_add_owned(&self->open_errors, error);
        if (first == NULL && opened.length > 0)
            first = opened.data[0];
        ptrlist_free(&opened);
        free(name);
    }
    return first;
}

void editor_start(Editor *self, const CommandLine *command_line, const ConfigFile *project)
{
    const StringList *file_specifications = &command_line->files;
    int start_line = command_line->start_line;
    StringList messages;
    strlist_init(&messages);
    for (int i = 0; i < command_line->messages.length; i++)
        strlist_add(&messages, command_line->messages.data[i]);
    if (self->settings->syntax_folder != NULL &&
        syntax_library_folder_file_count(syntax_highlighter_library(self->highlighter)) == 0)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "No .nanorc files in the syntax folder %s.", self->settings->syntax_folder);
        strlist_add_owned(&messages, sb_take(&message));
    }
    if (self->settings->use_session)
        self->session = session_new(project);
    Document *first = self->session != NULL ? restore_session_buffers(self, &messages) : NULL;
    Document *first_named = NULL; /* the first file of the command line */
    for (int i = 0; i < file_specifications->length; i++)
    {
        PointerList opened;
        ptrlist_init(&opened);
        char *error = NULL;
        if (!document_list_open_matching(self->documents, file_specifications->data[i], NULL, &opened, &messages,
                                         &error))
            strlist_add_owned(&self->open_errors, error);
        AccessRequest access = command_line_file_access(command_line, i);
        for (int j = 0; j < opened.length; j++)
        {
            if (access == ACCESS_READ_ONLY && !document_is_new(opened.data[j]))
            {
                document_set_access(opened.data[j], DOCUMENT_READ_ONLY);
            }
            else if (access == ACCESS_WRITABLE && document_access(opened.data[j]) == DOCUMENT_READ_ONLY_DISK)
            {
                StringBuilder message;
                sb_init(&message);
                sb_append_format(&message, "%s is read-only on disk, so -w can't make it writable.",
                                 document_file_name(opened.data[j]));
                strlist_add_owned(&messages, sb_take(&message));
            }
        }
        if (first_named == NULL && opened.length > 0)
            first_named = opened.data[0];
        ptrlist_free(&opened);
    }
    if (first == NULL)
        first = first_named;
    Document *first_startup = open_startup_files(self, &command_line->startup, &messages);
    if (first == NULL)
        first = first_startup;
    if (first == NULL)
    {
        first = document_list_count(self->documents) > 0 ? document_list_get(self->documents, 0)
                : document_list_create_empty(self->documents);
    }
    if (self->session != NULL)
    {
        self->windows = restore_windows(self, first);
        restore_bookmarks(self);
    }
    else
    {
        EditorWindow *first_window = editor_window_new(first);
        editor_window_restore_position(first_window);
        self->windows = window_manager_new(first_window);
    }
    EditorWindow *window = self->windows->current;
    if (first_named != NULL && window->document != first_named)
        editor_window_show(window, first_named);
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
                sb_append(&text, "  ");
            sb_append(&text, messages.data[i]);
        }
        status_bar_show(&self->status, sb_text(&text));
        sb_free(&text);
    }
    else
    {
        status_bar_show(&self->status, "Blite " EDITOR_VERSION ".  Alt+H for help.");
    }
    strlist_free(&messages);
}

void editor_change_colors(Editor *self, const Theme *theme, ColorDepth depth)
{
    self->theme = theme;
    self->color_depth = depth;
    StringList sequences;
    strlist_init(&sequences);
    theme_sequences(theme, depth, &sequences);
    screen_set_colors(self->screen, &sequences);
    strlist_free(&sequences);
    screen_set_cursor_cell_codes(self->screen, theme->linux_console_cursor_codes);
    set_cursor_colors(self);
    syntax_highlighter_recolor(self->highlighter, syntax_color_mapper(theme, depth));
}

int editor_save_session(Editor *self, char **error)
{
    *error = NULL;
    if (self->session == NULL)
        return 0;
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(self->windows, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        if (windows.data[i] != editor_current_window(self))
            editor_window_remember_position(windows.data[i]);
    }
    ptrlist_free(&windows);
    editor_window_remember_position(editor_current_window(self));
    session_update(self->session, &self->documents->documents, editor_current_document(self), self->windows,
                   &self->bookmarks);
    return session_save(self->session, error);
}

void editor_run(Editor *self)
{
    editor_renderer_render(self->renderer);
    show_open_errors(self);
    files_offer_all_recovery(self->files);
    while (!self->quit_requested)
    {
        editor_renderer_render(self->renderer);
        /* Before waiting for input, so that failures while starting (reading the files) are shown at once too. */
        if (system_errors_any())
        {
            show_system_errors(self);
            editor_renderer_render(self->renderer);
        }
        file_reloader_watch(self->reloader);
        InputEvent input = input_queue_next(&self->input);
        editor_dispatch(self, &input);
        input_event_dispose(&input);
        if (self->quit_requested)
            return;
        if (self->input.focus_gained)
        {
            self->input.focus_gained = false;
            self->input.files_changed = false;
            file_reloader_check_all(self->reloader);
        }
        else if (self->input.files_changed)
        {
            self->input.files_changed = false;
            file_reloader_check_watched(self->reloader);
        }
        if (self->shows_autosave_failure)
            show_autosave_failure(self);
    }
}

void editor_request_quit(Editor *self)
{
    self->quit_requested = true;
}

static bool continues_typing(const Editor *self, const InputEvent *input)
{
    return input_event_is_plain_character(input) && strcmp(self->last_command, SELF_INSERT_COMMAND) == 0 &&
           !character_is_white_space(input->character);
}

static ViewState current_view(const Editor *self)
{
    const EditorWindow *window = editor_current_window(self);
    return view_state(editor_window_cursor(window), document_mark(window->document));
}

static void remember_view(Editor *self)
{
    self->view_window = editor_current_window(self);
    self->view_document_id = document_id(self->view_window->document);
    self->view_before = current_view(self);
}

/*
 * Records what the command did to the cursor and the mark, unless it went to another window or buffer. A command that dispatched
 * others (Ctrl+R) has nothing left to record: they have done it.
 */
static void record_view(Editor *self)
{
    const EditorWindow *window = editor_current_window(self);
    if (!self->is_view_recorded && window == self->view_window && document_id(window->document) == self->view_document_id)
    {
        ViewState after = current_view(self);
        document_record_view(window->document, &self->view_before, &after);
    }
    self->is_view_recorded = true;
}

void editor_dispatch(Editor *self, InputEvent *input)
{
    if (input->kind == INPUT_REDRAW)
        return;
    status_bar_clear(&self->status);
    editor_clear_highlight(self);
    if (!continues_typing(self, input))
    {
        self->command_sequence++;
        self->command_start_cursor = editor_window_cursor(editor_current_window(self));
        remember_view(self);
    }
    self->is_view_recorded = false;
    if (input->kind == INPUT_PASTE)
    {
        snprintf(self->current_command, COMMAND_NAME_SIZE, "%s", PASTE_COMMAND);
        int length;
        rune *text = utf8_code_points(input->pasted_text != NULL ? input->pasted_text : "", &length);
        editing_insert_text(self->editing, text, length);
        free(text);
        record_view(self);
        snprintf(self->last_command, COMMAND_NAME_SIZE, "%s", self->current_command);
        return;
    }
    input_event_name(input, self->current_command, COMMAND_NAME_SIZE);
    Command command;
    if (keymap_find(self->keymap, self->current_command, &command))
    {
        command.function(command.context);
    }
    else if (input_event_is_plain_character(input))
    {
        snprintf(self->current_command, COMMAND_NAME_SIZE, "%s", SELF_INSERT_COMMAND);
        editing_self_insert(self->editing, input->character);
    }
    record_view(self);
    /* A repeated command (Ctrl+R) dispatches again, so the innermost name is remembered. */
    snprintf(self->last_command, COMMAND_NAME_SIZE, "%s", self->current_command);
}

/* ---- accessors ---- */

EditorWindow *editor_current_window(const Editor *self)
{
    return self->windows->current;
}

Document *editor_current_document(const Editor *self)
{
    return self->windows->current->document;
}

void editor_begin_undo_step(Editor *self, CursorPosition cursor)
{
    self->command_sequence++;
    self->command_start_cursor = cursor;
    self->last_command[0] = '\0';
    remember_view(self);
}

void editor_set_scrap(Editor *self, Scrap *scrap)
{
    scrap_free(self->scrap);
    self->scrap = scrap;
    if (self->settings->use_clipboard)
        shared_clipboard_put(&self->clipboard, scrap);
}

void editor_refresh_scrap(Editor *self)
{
    Scrap *newer = self->settings->use_clipboard ? shared_clipboard_take_newer(&self->clipboard) : NULL;
    if (newer != NULL)
    {
        scrap_free(self->scrap);
        self->scrap = newer;
    }
}

void editor_set_highlight(Editor *self, Document *document, TextPosition start, TextPosition end)
{
    self->has_highlight = true;
    self->highlight.document = document;
    self->highlight.start = start;
    self->highlight.end = end;
}

void editor_clear_highlight(Editor *self)
{
    self->has_highlight = false;
}
