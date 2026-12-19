#include "extended_commands.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block_commands.h"
#include "characters/character_class.h"
#include "command_group.h"
#include "core/file_names.h"
#include "file_commands.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "platform/file_system.h"
#include "rendering/themes.h"

ExtendedCommands *extended_commands_new(Editor *editor)
{
    ExtendedCommands *self = mem_zalloc(sizeof(ExtendedCommands));
    self->editor = editor;
    return self;
}

void extended_commands_free(ExtendedCommands *self)
{
    free(self);
}

void extended_commands_register(ExtendedCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "F10", extended_execute, self);
}

static void split_words(const char *line, StringList *words)
{
    const char *p = line;
    while (*p != '\0')
    {
        while (*p == ' ')
        {
            p++;
        }
        const char *end = p;
        while (*end != '\0' && *end != ' ')
        {
            end++;
        }
        if (end > p)
        {
            strlist_add_owned(words, mem_strndup(p, (size_t)(end - p)));
        }
        p = end;
    }
}

/* Copies `argument` in lowercase into `lowered`; returns 0 if it does not fit (no on/off word is that long). */
static int lowercase_word(const char *argument, char *lowered, size_t size)
{
    size_t i = 0;
    while (argument[i] != '\0' && i + 1 < size)
    {
        lowered[i] = (char)tolower((unsigned char)argument[i]);
        i++;
    }
    lowered[i] = '\0';
    return argument[i] == '\0';
}

/* True for "on", "yes", "y" and "1", in any case. */
static int is_on_word(const char *argument)
{
    char lowered[8];
    if (!lowercase_word(argument, lowered, sizeof(lowered)))
    {
        return 0;
    }
    return strcmp(lowered, "on") == 0 || strcmp(lowered, "y") == 0 || strcmp(lowered, "yes") == 0 || strcmp(lowered, "1") == 0;
}

/* True for "off", "no", "n" and "0", in any case. */
static int is_off_word(const char *argument)
{
    char lowered[8];
    if (!lowercase_word(argument, lowered, sizeof(lowered)))
    {
        return 0;
    }
    return strcmp(lowered, "off") == 0 || strcmp(lowered, "n") == 0 || strcmp(lowered, "no") == 0 || strcmp(lowered, "0") == 0;
}

/* The new state of an on/off setting: on or off as `argument` says, toggled for anything else (such as nothing). */
static int on_off(const char *argument, int current)
{
    if (is_on_word(argument))
    {
        return 1;
    }
    if (is_off_word(argument))
    {
        return 0;
    }
    return !current;
}

static int parse_int(const char *text, int *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX)
    {
        return 0;
    }
    *value = (int)parsed;
    return 1;
}

static void set_tabs(Editor *editor, const char *argument)
{
    char *asked = NULL;
    if (argument[0] == '\0')
    {
        asked = prompter_ask(editor->prompter, "Enter tab stop (return terminates): ", "", "tabs", 0);
        if (asked == NULL)
        {
            return;
        }
        argument = asked;
    }
    StringList words;
    strlist_init(&words);
    split_words(argument, &words);
    free(asked);
    IntList stops;
    intlist_init(&stops);
    for (int i = 0; i < words.length; i++)
    {
        int stop;
        if (parse_int(words.data[i], &stop) && stop > 0)
        {
            intlist_add(&stops, stop);
        }
    }
    strlist_free(&words);
    if (stops.length == 0)
    {
        intlist_free(&stops);
        return;
    }
    int width = stops.length == 1 ? stops.data[0] - 1 : stops.data[stops.length - 1] - stops.data[stops.length - 2];
    intlist_free(&stops);
    if (width < 1 || width > 32)
    {
        status_bar_show_error(&editor->status, "Invalid tab stop.");
        return;
    }
    document_set_tab_width(command_document(editor), width);
    char message[96];
    snprintf(message, sizeof(message), "Tab width %d (stops at %d, %d, %d...).", width, width + 1, 2 * width + 1, 3 * width + 1);
    status_bar_show(&editor->status, message);
}

/* Moves the cursor to the beginning of a locked block, or to its end if it is at the beginning. */
static void go_to_other_end(EditorWindow *window)
{
    MarkedBlock block;
    if (!marked_block_of(window, &block))
    {
        return;
    }
    if (block.kind == MARK_COLUMN)
    {
        int is_at_start = window->cursor_line == block.start.line && window->cursor_column == block.first_column;
        window->cursor_line = is_at_start ? block.end.line : block.start.line;
        window->cursor_column = is_at_start ? block.last_column : block.first_column;
        return;
    }
    TextPosition cursor = text_position(window->cursor_line, editor_window_cursor_index(window));
    editor_window_move_to(window, text_position_compare(cursor, block.start) == 0 ? block.end : block.start);
}

static void swap_anchor(Editor *editor)
{
    EditorWindow *window = command_window(editor);
    Mark *mark = document_mark(window->document);
    if (mark == NULL)
    {
        status_bar_show_error(&editor->status, "No marked block.");
        return;
    }
    if (mark->is_locked)
    {
        go_to_other_end(window);
        return;
    }
    int line = mark->line;
    int column = mark->column;
    mark->line = window->cursor_line;
    mark->column = window->cursor_column;
    window->cursor_line = line;
    window->cursor_column = column;
}

static void change_directory(Editor *editor, const char *argument)
{
    if (argument[0] != '\0')
    {
        char *path = file_names_expand_home(argument);
        int failed = fs_change_directory(path) != 0;
        free(path);
        if (failed)
        {
            status_bar_show_error(&editor->status, fs_last_error());
            return;
        }
    }
    char *current = fs_current_directory();
    status_bar_show(&editor->status, current);
    free(current);
}

static void delete_file(Editor *editor, const char *argument)
{
    if (argument[0] == '\0')
    {
        return;
    }
    char *path = file_names_expand_home(argument);
    int failed = fs_delete_file(path) != 0;
    free(path);
    if (failed)
    {
        status_bar_show_error(&editor->status, fs_last_error());
        return;
    }
    status_bar_show(&editor->status, "File deleted.");
}

/*
 * Makes the current buffer read-only ("on"), writable ("off") or the other one (no argument). A read-only buffer cannot be
 * saved, so a modified one must be saved first.
 */
static void set_read_only(Editor *editor, const char *argument)
{
    Document *document = editor_current_document(editor);
    int read_only = on_off(argument, document_is_read_only(document));
    if (read_only && document_is_modified(document))
    {
        status_bar_show_error(&editor->status, "Save the buffer before making it read-only.");
        return;
    }
    if (read_only != document_is_read_only(document))
    {
        document_set_access(document, read_only ? DOCUMENT_READ_ONLY : DOCUMENT_READ_WRITE);
    }
    status_bar_show(&editor->status, read_only ? "Buffer is read-only." : "Buffer can be changed.");
}

/* Changes the current buffer's line endings ("lf", "crlf" or "cr"); without an argument, only shows them. */
static void set_line_ending(Editor *editor, const char *argument)
{
    Document *document = editor_current_document(editor);
    if (argument[0] != '\0')
    {
        if (!command_can_change(editor))
        {
            return;
        }
        LineEnding line_ending;
        if (!line_ending_parse(argument, &line_ending))
        {
            status_bar_show_error(&editor->status, "Line endings are lf, crlf or cr.");
            return;
        }
        document_set_line_ending(document, line_ending);
        document_mark_modified(document);
    }
    char message[32];
    snprintf(message, sizeof(message), "Line endings: %s.", line_ending_name(document_line_ending(document)));
    status_bar_show(&editor->status, message);
}

static void set_syntax(Editor *editor, const char *argument)
{
    SyntaxHighlighter *highlighter = editor->highlighter;
    Document *document = command_document(editor);
    if (argument[0] == '\0' || strcmp(argument, "on") == 0 || strcmp(argument, "off") == 0)
    {
        syntax_highlighter_set_enabled(highlighter, strcmp(argument, "on") == 0 ||
                                                    (argument[0] == '\0' && !syntax_highlighter_enabled(highlighter)));
    }
    else
    {
        SyntaxDefinition *syntax = syntax_library_find(syntax_highlighter_library(highlighter), argument);
        if (syntax == NULL)
        {
            StringList names;
            strlist_init(&names);
            syntax_library_names(syntax_highlighter_library(highlighter), &names);
            StringBuilder message;
            sb_init(&message);
            sb_append(&message, "Unknown syntax. Known:");
            for (int i = 0; i < names.length; i++)
            {
                sb_append_char(&message, ' ');
                sb_append(&message, names.data[i]);
            }
            status_bar_show_error(&editor->status, sb_text(&message));
            sb_free(&message);
            strlist_free(&names);
            return;
        }
        highlight_state_attach(document_highlight(document), syntax);
        syntax_highlighter_set_enabled(highlighter, 1);
    }
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Syntax coloring %s (%s).", syntax_highlighter_enabled(highlighter) ? "on" : "off",
                     syntax_highlighter_name_for(highlighter, document));
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

static void set_theme(Editor *editor, const char *argument)
{
    if (argument[0] != '\0')
    {
        const Theme *theme = themes_find(argument);
        if (theme == NULL)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append(&message, "Unknown theme. Known: ");
            themes_names(&message);
            status_bar_show_error(&editor->status, sb_text(&message));
            sb_free(&message);
            return;
        }
        editor_change_colors(editor, theme, editor->color_depth);
    }
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Theme %s (%s), %s colors.", editor->theme->name, editor->theme->description,
                     color_depth_name(editor->color_depth));
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

static void set_color_depth(Editor *editor, const char *argument)
{
    if (argument[0] != '\0')
    {
        ColorDepth depth;
        if (!color_depth_parse(argument, &depth))
        {
            status_bar_show_error(&editor->status, "Use colors 16 or colors 256.");
            return;
        }
        editor_change_colors(editor, editor->theme, depth);
    }
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "%s colors, theme %s.", color_depth_name(editor->color_depth), editor->theme->name);
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

static void set_highlight_line(Editor *editor, const char *argument)
{
    editor->settings->highlight_line = on_off(argument, editor->settings->highlight_line);
    if (!editor->settings->highlight_line)
    {
        status_bar_show(&editor->status, "The current line is not highlighted.");
    }
    else if (editor->color_depth == COLOR_DEPTH_16 || theme_uses_terminal_colors(editor->theme))
    {
        status_bar_show(&editor->status, "Needs 256 colors, and a theme other than mono.");
    }
    else
    {
        status_bar_show(&editor->status, "The current line is highlighted.");
    }
}

static void set_ruler(Editor *editor, const char *argument)
{
    if (argument[0] != '\0')
    {
        int column;
        if (is_off_word(argument))
        {
            column = 0;
        }
        else if (!parse_int(argument, &column) || column < 0 || column > EDITOR_SETTINGS_MAX_RULER_COLUMN)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "Use ruler N (a column from 1 to %d) or ruler off.", EDITOR_SETTINGS_MAX_RULER_COLUMN);
            status_bar_show_error(&editor->status, sb_text(&message));
            sb_free(&message);
            return;
        }
        editor->settings->ruler_column = column;
    }
    if (editor->settings->ruler_column == 0)
    {
        status_bar_show(&editor->status, "No ruler.");
        return;
    }
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Ruler at column %d.", editor->settings->ruler_column);
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

static void sort_lines(Editor *editor, const char *argument)
{
    SortOrder order = { 0, 0 };
    int is_valid = 1;
    StringList words;
    strlist_init(&words);
    split_words(argument, &words);
    for (int i = 0; i < words.length; i++)
    {
        if (strcmp(words.data[i], "nocase") == 0)
        {
            order.ignore_case = 1;
        }
        else if (strcmp(words.data[i], "reverse") == 0)
        {
            order.is_reversed = 1;
        }
        else
        {
            is_valid = 0;
        }
    }
    strlist_free(&words);
    if (!is_valid)
    {
        status_bar_show_error(&editor->status, "Use sort, sort nocase, sort reverse or sort nocase reverse.");
        return;
    }
    blocks_sort(editor->blocks, order);
}

static void run(Editor *editor, const char *command, const char *argument)
{
    Document *document = command_document(editor);
    if (strcmp(command, "tabs") == 0)
    {
        set_tabs(editor, argument);
    }
    else if (strcmp(command, "use_tab_char") == 0)
    {
        document_set_use_tabs(document, on_off(argument, document_use_tabs(document)));
        status_bar_show(&editor->status, document_use_tabs(document) ? "Tab characters will be used." : "Spaces will be used instead of tabs.");
    }
    else if (strcmp(command, "show_tabs") == 0)
    {
        editor->settings->show_tabs = on_off(argument, editor->settings->show_tabs);
        status_bar_show(&editor->status, editor->settings->show_tabs ? "Tabs are shown." : "Tabs are not shown.");
    }
    else if (strcmp(command, "autoindent") == 0 || strcmp(command, "indent") == 0)
    {
        editor->settings->auto_indent = on_off(argument, editor->settings->auto_indent);
        status_bar_show(&editor->status, editor->settings->auto_indent ? "Autoindent on." : "Autoindent off.");
    }
    else if (strcmp(command, "goto_line") == 0)
    {
        int number;
        if (parse_int(argument, &number))
        {
            command_window(editor)->cursor_line = clamp(number - 1, 0, document_line_count(document) - 1);
        }
    }
    else if (strcmp(command, "edit_file") == 0)
    {
        if (argument[0] == '\0')
        {
            files_edit_file(editor->files);
        }
        else
        {
            files_edit(editor->files, argument);
        }
    }
    else if (strcmp(command, "write_buffer") == 0)
    {
        files_write(editor->files);
    }
    else if (strcmp(command, "exit") == 0)
    {
        files_exit(editor->files);
    }
    else if (strcmp(command, "toupper") == 0)
    {
        blocks_change_case(editor->blocks, 1);
    }
    else if (strcmp(command, "tolower") == 0)
    {
        blocks_change_case(editor->blocks, 0);
    }
    else if (strcmp(command, "sort") == 0)
    {
        sort_lines(editor, argument);
    }
    else if (strcmp(command, "swap_anchor") == 0)
    {
        swap_anchor(editor);
    }
    else if (strcmp(command, "cd") == 0)
    {
        change_directory(editor, argument);
    }
    else if (strcmp(command, "del") == 0)
    {
        delete_file(editor, argument);
    }
    else if (strcmp(command, "crlf") == 0)
    {
        int crlf = on_off(argument, document_line_ending(document) == LINE_ENDING_CRLF);
        set_line_ending(editor, line_ending_name(crlf ? LINE_ENDING_CRLF : LINE_ENDING_LF));
    }
    else if (strcmp(command, "read_only") == 0)
    {
        set_read_only(editor, argument);
    }
    else if (strcmp(command, "line_ending") == 0)
    {
        set_line_ending(editor, argument);
    }
    else if (strcmp(command, "syntax") == 0)
    {
        set_syntax(editor, argument);
    }
    else if (strcmp(command, "theme") == 0)
    {
        set_theme(editor, argument);
    }
    else if (strcmp(command, "colors") == 0)
    {
        set_color_depth(editor, argument);
    }
    else if (strcmp(command, "highlight_line") == 0)
    {
        set_highlight_line(editor, argument);
    }
    else if (strcmp(command, "ruler") == 0)
    {
        set_ruler(editor, argument);
    }
    else if (strcmp(command, "block_search") == 0)
    {
        status_bar_show(&editor->status, "Search and translate always stay inside a marked block.");
    }
    else
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, "Unknown command: ");
        sb_append(&message, command);
        status_bar_show_error(&editor->status, sb_text(&message));
        sb_free(&message);
    }
}

void extended_execute(void *context)
{
    Editor *editor = ((ExtendedCommands *)context)->editor;
    char *line = prompter_ask(editor->prompter, "Command: ", "", "command", 0);
    if (line == NULL)
    {
        return;
    }
    StringList words;
    strlist_init(&words);
    split_words(line, &words);
    free(line);
    if (words.length > 0)
    {
        StringBuilder argument;
        sb_init(&argument);
        for (int i = 1; i < words.length; i++)
        {
            if (i > 1)
            {
                sb_append_char(&argument, ' ');
            }
            sb_append(&argument, words.data[i]);
        }
        run(editor, words.data[0], sb_text(&argument));
        sb_free(&argument);
    }
    strlist_free(&words);
}
