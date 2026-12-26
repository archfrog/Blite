#include "extended_commands.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block_commands.h"
#include "characters/character_class.h"
#include "characters/tab_stops.h"
#include "command_group.h"
#include "core/file_names.h"
#include "cursor_commands.h"
#include "dialogs/file_name_completer.h"
#include "file_commands.h"
#include "file_reloader.h"
#include "foundation/int_list.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "general_commands.h"
#include "highlighting/syntax_title.h"
#include "paragraph_commands.h"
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
            p++;
        const char *end = p;
        while (*end != '\0' && *end != ' ')
            end++;
        if (end > p)
            strlist_add_owned(words, mem_strndup(p, (size_t)(end - p)));
        p = end;
    }
}

/* Copies `argument` in lowercase into `lowered`; returns false if it does not fit (no on/off word is that long). */
static bool lowercase_word(const char *argument, char *lowered, size_t size)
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
static bool is_on_word(const char *argument)
{
    char lowered[8];
    if (!lowercase_word(argument, lowered, sizeof(lowered)))
        return false;
    return strcmp(lowered, "on") == 0 || strcmp(lowered, "y") == 0 || strcmp(lowered, "yes") == 0 || strcmp(lowered, "1") == 0;
}

/* True for "off", "no", "n" and "0", in any case. */
static bool is_off_word(const char *argument)
{
    char lowered[8];
    if (!lowercase_word(argument, lowered, sizeof(lowered)))
        return false;
    return strcmp(lowered, "off") == 0 || strcmp(lowered, "n") == 0 || strcmp(lowered, "no") == 0 || strcmp(lowered, "0") == 0;
}

/* The new state of an on/off setting: on or off as `argument` says, toggled for anything else (such as nothing). */
static bool on_off(const char *argument, bool current)
{
    if (is_on_word(argument))
        return true;
    if (is_off_word(argument))
        return false;
    return !current;
}

static bool parse_int(const char *text, int *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0' || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX)
        return false;
    *value = (int)parsed;
    return true;
}

/* Shows the current buffer's tab stops: "Tab stops at 5, 9, 20, 31, 42 ... (then every 11)." */
static void show_tab_stops(Editor *editor)
{
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, "Tab stops at ");
    tab_stops_describe(document_tab_stops(command_document(editor)), &message);
    sb_append(&message, ".");
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

/*
 * Adds the columns in `text` to `columns`: numbers between spaces or commas ("5 9 20", "5,9,20", "5, 9, 20"), as users try both.
 * Returns false if something else is there.
 */
static bool read_tab_columns(const char *text, IntList *columns)
{
    char *copy = mem_strdup(text);
    for (char *p = copy; *p != '\0'; p++)
    {
        if (*p == ',')
            *p = ' ';
    }
    StringList words;
    strlist_init(&words);
    split_words(copy, &words);
    free(copy);
    bool valid = true;
    for (int i = 0; i < words.length && valid; i++)
    {
        int column;
        valid = parse_int(words.data[i], &column);
        if (valid)
            intlist_add(columns, column);
    }
    strlist_free(&words);
    return valid;
}

/* Why F10 tabs can't use the columns given, for the status line. */
static void show_tab_stops_problem(Editor *editor, TabStopsProblem problem)
{
    StringBuilder message;
    sb_init(&message);
    if (problem == TAB_STOPS_TOO_MANY)
        sb_append_format(&message, "At most %d tab stops.", TAB_STOPS_MAX);
    else if (problem == TAB_STOPS_TOO_FAR_APART)
        sb_append_format(&message, "The tab stops can repeat at most %d apart.", TAB_STOPS_MAX_WIDTH);
    else
        sb_append_format(&message, "Tab stops must increase, from column 2 to %d.", TAB_STOPS_MAX_COLUMN);
    status_bar_show_error(&editor->status, sb_text(&message));
    sb_free(&message);
}

/*
 * F10 tabs: the tab stops by their columns, as in BRIEF: tabs 5 9 20 gives 5, 9, 20, 31, 42 ..., the distance between the last
 * two again and again. Without columns it asks for them as BRIEF does, a stop at a time (or several, as on the F10 line) until an
 * empty answer; Esc forgets them all. For the current buffer.
 */
static void set_tabs(Editor *editor, const char *argument)
{
    IntList columns;
    intlist_init(&columns);
    bool valid = true;
    if (argument[0] != '\0')
    {
        valid = read_tab_columns(argument, &columns);
    }
    else
    {
        for (;;)
        {
            char *asked = prompter_ask(editor->prompter, "Enter tab stop (return terminates): ", "", "tabs", NULL);
            if (asked == NULL)
            {
                intlist_free(&columns);
                return;
            }
            bool done = asked[0] == '\0';
            if (!done)
                valid = read_tab_columns(asked, &columns);
            free(asked);
            if (done || !valid || columns.length > TAB_STOPS_MAX)
                break;
        }
    }
    if (columns.length == 0 && valid)
    {
        intlist_free(&columns);
        return;
    }
    TabStops stops = *document_tab_stops(command_document(editor));
    TabStopsProblem problem = valid ? tab_stops_set_columns(&stops, columns.data, columns.length) : TAB_STOPS_OUT_OF_RANGE;
    intlist_free(&columns);
    if (problem != TAB_STOPS_VALID)
    {
        show_tab_stops_problem(editor, problem);
        return;
    }
    document_set_tab_stops(command_document(editor), &stops);
    show_tab_stops(editor);
}

/* F10 tab_width N: even stops N apart, as --tab-width gives them; alone, shows the stops. For the current buffer. */
static void set_tab_width(Editor *editor, const char *argument)
{
    if (argument[0] != '\0')
    {
        int width;
        if (!parse_int(argument, &width) || width < 1 || width > EDITOR_SETTINGS_MAX_TAB_WIDTH)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "Use tab_width N (1 to %d), or tabs with the columns of the stops.",
                             EDITOR_SETTINGS_MAX_TAB_WIDTH);
            status_bar_show_error(&editor->status, sb_text(&message));
            sb_free(&message);
            return;
        }
        TabStops stops;
        tab_stops_init_width(&stops, width);
        document_set_tab_stops(command_document(editor), &stops);
    }
    show_tab_stops(editor);
}

/* Moves the cursor to the beginning of a locked block, or to its end if it is at the beginning. */
static void go_to_other_end(EditorWindow *window)
{
    MarkedBlock block;
    if (!marked_block_of(window, &block))
        return;
    if (block.kind == MARK_COLUMN)
    {
        bool is_at_start = window->cursor_line == block.start.line && window->cursor_column == block.first_column;
        window->cursor_line = is_at_start ? block.end.line : block.start.line;
        window->cursor_column = is_at_start ? block.last_column : block.first_column;
        return;
    }
    TextPosition cursor = editor_window_cursor_in_text(window);
    editor_window_move_to(window, text_position_compare(cursor, block.start) == 0 ? block.end : block.start);
}

static void swap_anchor(Editor *editor, const char *argument)
{
    (void)argument;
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
        bool failed = fs_change_directory(path) != 0;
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

/*
 * Why `path` (as the user typed it: `given`) can't be deleted when it doesn't exist (malloc'd): its folder is missing too, or only
 * the file is; NULL if it exists after all, and the system's reason says more. The names are shown as typed, `~` included.
 */
static char *missing_file_error(const char *given, const char *path)
{
    if (fs_file_exists(path) || fs_directory_exists(path))
        return NULL;
    char *full_path = fs_full_path(path);
    char *folder = fs_folder_of(full_path);
    char *shown_file = file_names_for_display(given);
    StringBuilder message;
    sb_init(&message);
    if (!fs_is_root(full_path) && !fs_directory_exists(folder))
    {
        char *given_folder = fs_folder_of(given);
        char *shown_folder = file_names_for_display(given_folder[0] != '\0' ? given_folder : folder);
        sb_append_format(&message, "%s can't be deleted: the folder %s doesn't exist.", shown_file, shown_folder);
        free(shown_folder);
        free(given_folder);
    }
    else
    {
        sb_append_format(&message, "%s doesn't exist.", shown_file);
    }
    free(shown_file);
    free(folder);
    free(full_path);
    return sb_take(&message);
}

static void delete_file(Editor *editor, const char *argument)
{
    if (argument[0] == '\0')
        return;
    char *path = file_names_expand_home(argument);
    if (fs_delete_file(path) == 0)
    {
        status_bar_show(&editor->status, "File deleted.");
    }
    else
    {
        char *missing = missing_file_error(argument, path);
        status_bar_show_error(&editor->status, missing != NULL ? missing : fs_last_error());
        free(missing);
    }
    free(path);
}

/*
 * Makes the current buffer read-only ("on"), writable ("off") or the other one (no argument). A read-only buffer cannot be
 * saved, so a modified one must be saved first.
 */
static void set_read_only(Editor *editor, const char *argument)
{
    Document *document = editor_current_document(editor);
    bool read_only = on_off(argument, document_is_read_only(document));
    if (read_only && document_is_modified(document))
    {
        status_bar_show_error(&editor->status, "Save the buffer before making it read-only.");
        return;
    }
    if (read_only != document_is_read_only(document))
        document_set_access(document, read_only ? DOCUMENT_READ_ONLY : DOCUMENT_READ_WRITE);
    status_bar_show(&editor->status, read_only ? "Buffer is read-only." : "Buffer can be changed.");
}

/* Changes the current buffer's line endings ("lf", "crlf" or "cr"); without an argument, only shows them. */
static void set_line_ending(Editor *editor, const char *argument)
{
    Document *document = editor_current_document(editor);
    if (argument[0] != '\0')
    {
        if (!command_can_change(editor))
            return;
        LineEnding line_ending;
        if (!line_ending_parse(argument, &line_ending))
        {
            status_bar_show_error(&editor->status, "Line endings are lf, crlf or cr.");
            return;
        }
        document_set_line_ending(document, line_ending); /* every line, as one change with undo */
    }
    char message[32];
    snprintf(message, sizeof(message), "Line endings: %s.", document_line_ending_name(document));
    status_bar_show(&editor->status, message);
}

/* "Syntax coloring on (C)." with the current buffer's syntax. */
static void show_syntax_coloring(Editor *editor)
{
    SyntaxHighlighter *highlighter = editor->highlighter;
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Syntax coloring %s (%s).", syntax_highlighter_enabled(highlighter) ? "on" : "off",
                     syntax_highlighter_name_for(highlighter, command_document(editor)));
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

/* F10 syntax_coloring [on|off]: as the setting of that name; F10 syntax does the same, and can also choose the language. */
static void set_syntax_coloring(Editor *editor, const char *argument)
{
    SyntaxHighlighter *highlighter = editor->highlighter;
    syntax_highlighter_set_enabled(highlighter, on_off(argument, syntax_highlighter_enabled(highlighter)));
    show_syntax_coloring(editor);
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
        syntax_highlighter_set_enabled(highlighter, true);
    }
    show_syntax_coloring(editor);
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
        status_bar_show(&editor->status, "The current line is not highlighted.");
    else if (editor->color_depth == COLOR_DEPTH_16 || theme_uses_terminal_colors(editor->theme))
        status_bar_show(&editor->status, "Needs 256 colors, and a theme other than mono.");
    else
        status_bar_show(&editor->status, "The current line is highlighted.");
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
    SortOrder order = { false, false };
    bool is_valid = true;
    StringList words;
    strlist_init(&words);
    split_words(argument, &words);
    for (int i = 0; i < words.length; i++)
    {
        if (strcmp(words.data[i], "nocase") == 0)
            order.ignore_case = true;
        else if (strcmp(words.data[i], "reverse") == 0)
            order.is_reversed = true;
        else
            is_valid = false;
    }
    strlist_free(&words);
    if (!is_valid)
    {
        status_bar_show_error(&editor->status, "Use sort, sort nocase, sort reverse or sort nocase reverse.");
        return;
    }
    blocks_sort(editor->blocks, order);
}

/* The ruler is in the first column that is too far to the right, so the text ends in the one before it. */
static void reform_paragraphs(Editor *editor, const char *argument)
{
    int margin = PARAGRAPHS_DEFAULT_MARGIN;
    if (argument[0] != '\0')
    {
        if (!parse_int(argument, &margin) || margin < 1 || margin > EDITOR_SETTINGS_MAX_RULER_COLUMN)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "Use reform, or reform N (the last column, from 1 to %d).",
                             EDITOR_SETTINGS_MAX_RULER_COLUMN);
            status_bar_show_error(&editor->status, sb_text(&message));
            sb_free(&message);
            return;
        }
    }
    else
    {
        margin = paragraphs_margin(editor);
    }
    paragraphs_reform(editor, margin);
}

/* F10 wrap [on|off|N]: nothing toggles it, N turns it on at column N, on and nothing follow the ruler. */
static void set_wrap(Editor *editor, const char *argument)
{
    Document *document = command_document(editor);
    int margin = 0;
    if (argument[0] != '\0' && !is_on_word(argument) && !is_off_word(argument))
    {
        if (!parse_int(argument, &margin) || margin < 1 || margin > EDITOR_SETTINGS_MAX_RULER_COLUMN)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "Use wrap on, wrap off, or wrap N (the last column, from 1 to %d).",
                             EDITOR_SETTINGS_MAX_RULER_COLUMN);
            status_bar_show_error(&editor->status, sb_text(&message));
            sb_free(&message);
            return;
        }
    }
    bool wraps = margin > 0 || on_off(argument, document_wraps(document));
    document_set_wrap(document, wraps, margin);
    StringBuilder message;
    sb_init(&message);
    if (!wraps)
        sb_append(&message, "Typing doesn't wrap the lines.");
    else if (margin > 0)
        sb_append_format(&message, "Typing wraps the lines at column %d.", margin);
    else if (editor->settings->ruler_column > 1)
        sb_append(&message, "Typing wraps the lines before the ruler.");
    else
        sb_append_format(&message, "Typing wraps the lines at column %d (there is no ruler).", paragraphs_margin(editor));
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

static void set_use_tabs(Editor *editor, const char *argument)
{
    Document *document = command_document(editor);
    document_set_use_tabs(document, on_off(argument, document_use_tabs(document)));
    status_bar_show(&editor->status,
                    document_use_tabs(document) ? "Tab characters will be used." : "Spaces will be used instead of tabs.");
}

static void set_auto_reload(Editor *editor, const char *argument)
{
    editor->settings->auto_reload = on_off(argument, editor->settings->auto_reload);
    status_bar_show(&editor->status, editor->settings->auto_reload ? "Files changed by other programs are reloaded."
                    : "Files changed by other programs are not reloaded.");
    file_reloader_check_watched(editor->reloader); /* What has changed while it was off; a message replaces the one above. */
}

static void set_backups(Editor *editor, const char *argument)
{
    general_set_backups(editor, on_off(argument, editor->settings->create_backups));
}

static void set_strip_trailing(Editor *editor, const char *argument)
{
    editor->settings->strip_trailing = on_off(argument, editor->settings->strip_trailing);
    status_bar_show(&editor->status, editor->settings->strip_trailing
                    ? "Saving removes trailing spaces and tabs (not in Markdown, diff or patch files)."
                    : "Saving keeps trailing spaces and tabs.");
}

static void set_strip_empty_lines(Editor *editor, const char *argument)
{
    editor->settings->strip_empty_lines = on_off(argument, editor->settings->strip_empty_lines);
    status_bar_show(&editor->status, editor->settings->strip_empty_lines
                    ? "Saving removes empty lines at the end of the file (not in diff or patch files)."
                    : "Saving keeps empty lines at the end of the file.");
}

static void set_show_tabs(Editor *editor, const char *argument)
{
    editor->settings->show_tabs = on_off(argument, editor->settings->show_tabs);
    status_bar_show(&editor->status, editor->settings->show_tabs ? "Tabs are shown." : "Tabs are not shown.");
}

static void set_auto_indent(Editor *editor, const char *argument)
{
    editor->settings->auto_indent = on_off(argument, editor->settings->auto_indent);
    status_bar_show(&editor->status, editor->settings->auto_indent ? "Auto-indent on." : "Auto-indent off.");
}

static void go_to_line(Editor *editor, const char *argument)
{
    if (argument[0] == '\0')
    {
        cursor_go_to_line(editor->cursor); /* asks for the number, as Alt+G */
        return;
    }
    cursor_go_to_line_number(editor, argument);
}

static void edit_file(Editor *editor, const char *argument)
{
    if (argument[0] == '\0')
        files_edit_file(editor->files);
    else
        files_edit(editor->files, argument);
}

static void run_command(Editor *editor, const char *argument)
{
    general_run(editor, argument);
}

static void write_buffer(Editor *editor, const char *argument)
{
    (void)argument;
    files_write(editor->files);
}

static void exit_editor(Editor *editor, const char *argument)
{
    (void)argument;
    files_exit(editor->files);
}

static void change_to_upper_case(Editor *editor, const char *argument)
{
    (void)argument;
    blocks_change_case(editor->blocks, 1);
}

static void change_to_lower_case(Editor *editor, const char *argument)
{
    (void)argument;
    blocks_change_case(editor->blocks, 0);
}

static void set_crlf(Editor *editor, const char *argument)
{
    bool crlf = on_off(argument, document_line_ending(command_document(editor)) == LINE_ENDING_CRLF);
    set_line_ending(editor, line_ending_name(crlf ? LINE_ENDING_CRLF : LINE_ENDING_LF));
}

static void explain_block_search(Editor *editor, const char *argument)
{
    (void)argument;
    status_bar_show(&editor->status, "Search and translate always stay inside a marked block.");
}

/* ---- the commands, and completing them ---- */

/* A word that can follow a command. */
typedef struct CommandValue
{
    const char *name;
    const char *note;
} CommandValue;

static const CommandValue on_off_values[] = { { "on", "" }, { "off", "" }, { NULL, NULL } };
static const CommandValue ruler_values[] = { { "off", "no ruler; or type a column number" }, { NULL, NULL } };
static const CommandValue wrap_values[] =
{
    { "on", "before the ruler, or at column 70" }, { "off", "no wrapping; or type a column number" }, { NULL, NULL },
};
static const CommandValue color_values[] = { { "16", "" }, { "256", "" }, { NULL, NULL } };
static const CommandValue sort_values[] = { { "nocase", "ignore case" }, { "reverse", "sort backwards" }, { NULL, NULL } };
static const CommandValue line_ending_values[] =
{
    { "lf", "Linux" }, { "crlf", "Windows" }, { "cr", "old Macs" }, { NULL, NULL },
};
static const CommandValue theme_values[] =
{
    { "brief", "white and light gray on BRIEF blue" }, { "dark", "light gray on black" }, { "light", "black on white" },
    { "mono", "the terminal's own colors" }, { NULL, NULL },
};

typedef struct ExtendedCommand
{
    const char *name;
    const char *description;    /* NULL for one that still works, but is not offered */
    void (*run)(Editor *editor, const char *argument);
    const CommandValue *values; /* what can follow it, or NULL */
    void (*complete)(Editor *editor, const char *argument, CompletionList *list); /* or a function that knows, or NULL */
} ExtendedCommand;

static void complete_file(Editor *editor, const char *argument, CompletionList *list)
{
    (void)editor;
    file_name_complete(NULL, argument, list);
}

static void complete_folder(Editor *editor, const char *argument, CompletionList *list)
{
    (void)editor;
    folder_name_complete(NULL, argument, list);
}

static void complete_syntax(Editor *editor, const char *argument, CompletionList *list)
{
    completion_list_add(list, argument, "on", "color the text");
    completion_list_add(list, argument, "off", "no colors");
    StringList names;
    strlist_init(&names);
    syntax_library_names(syntax_highlighter_library(editor->highlighter), &names);
    strlist_sort(&names, strlist_compare_ordinal);
    for (int i = 0; i < names.length; i++)
    {
        char *title = syntax_title(names.data[i]);
        completion_list_add(list, argument, names.data[i], title);
        free(title);
    }
    strlist_free(&names);
}

/* In the order they are offered in. */
static const ExtendedCommand commands[] =
{
    { "auto_indent", "Indent a new line as the one above", set_auto_indent, on_off_values, NULL },
    { "auto_reload", "Read files changed by other programs again", set_auto_reload, on_off_values, NULL },
    { "backups", "Keep the old file as .bak when saving", set_backups, on_off_values, NULL },
    { "cd", "Show or change the current folder", change_directory, NULL, complete_folder },
    { "colors", "Use 16 or 256 colors", set_color_depth, color_values, NULL },
    { "crlf", "Windows line endings (off: Linux)", set_crlf, on_off_values, NULL },
    { "del", "Delete a file", delete_file, NULL, complete_file },
    { "edit_file", "Open a file", edit_file, NULL, complete_file },
    { "exit", "Leave Blite", exit_editor, NULL, NULL },
    { "goto_line", "Go to a line number", go_to_line, NULL, NULL },
    { "highlight_line", "Highlight the line with the cursor", set_highlight_line, on_off_values, NULL },
    { "line_ending", "Show or change the line endings", set_line_ending, line_ending_values, NULL },
    { "read_only", "Protect the buffer against changes", set_read_only, on_off_values, NULL },
    { "reform", "Reformat the marked paragraphs or the current one", reform_paragraphs, NULL, NULL },
    { "ruler", "A vertical ruler at a column", set_ruler, ruler_values, NULL },
    { "run", "Run a command and show its output in a buffer", run_command, NULL, NULL },
    { "show_tabs", "Show tabs as an arrow and dots", set_show_tabs, on_off_values, NULL },
    { "sort", "Sort the marked lines or the whole buffer", sort_lines, sort_values, NULL },
    { "strip_empty_lines", "Remove empty lines at the end when saving", set_strip_empty_lines, on_off_values, NULL },
    { "strip_trailing", "Remove trailing spaces and tabs when saving", set_strip_trailing, on_off_values, NULL },
    { "swap_anchor", "Go to the other end of the marked block", swap_anchor, NULL, NULL },
    { "syntax", "Syntax coloring on or off, or another language", set_syntax, NULL, complete_syntax },
    { "syntax_coloring", "Syntax coloring on or off", set_syntax_coloring, on_off_values, NULL },
    { "tab_width", "Show or set the distance between the tab stops", set_tab_width, NULL, NULL },
    { "tabs", "Set the tab stops by their columns, as in BRIEF", set_tabs, NULL, NULL },
    { "theme", "Show or change the color theme", set_theme, theme_values, NULL },
    { "tolower", "Change the marked block or the line to lowercase", change_to_lower_case, NULL, NULL },
    { "toupper", "Change the marked block or the line to uppercase", change_to_upper_case, NULL, NULL },
    { "use_tabs", "Insert tab characters, not spaces", set_use_tabs, on_off_values, NULL },
    { "wrap", "Wrap the lines while typing, as reform", set_wrap, wrap_values, NULL },
    { "write_buffer", "Save the buffer, or write the marked block", write_buffer, NULL, NULL },
    /* Not listed, nor offered by Tab, but understood: BRIEF's names, and Blite's before the commands had the settings' names. */
    { "autoindent", NULL, set_auto_indent, on_off_values, NULL },
    { "block_search", NULL, explain_block_search, NULL, NULL },
    { "indent", NULL, set_auto_indent, on_off_values, NULL },
    { "use_tab_char", NULL, set_use_tabs, on_off_values, NULL }, /* BRIEF's name */
};

#define COMMAND_COUNT (sizeof commands / sizeof commands[0])

static const ExtendedCommand *find_command(const char *name)
{
    for (size_t i = 0; i < COMMAND_COUNT; i++)
    {
        if (strcmp(commands[i].name, name) == 0)
            return &commands[i];
    }
    return NULL;
}

/* Command names, with a space after those that something can follow. */
static void complete_command_name(const char *typed, CompletionList *list)
{
    for (size_t i = 0; i < COMMAND_COUNT; i++)
    {
        const ExtendedCommand *command = &commands[i];
        if (command->description != NULL)
        {
            char name[32];
            snprintf(name, sizeof name, "%s%s", command->name, command->values != NULL || command->complete != NULL ? " " : "");
            completion_list_add(list, typed, name, command->description);
        }
    }
}

/* The last word of the argument, as `sort` takes several; those already there are not offered again. */
static void complete_value(const CommandValue *values, const char *argument, CompletionList *list)
{
    const char *last_space = strrchr(argument, ' ');
    list->start = last_space == NULL ? 0 : (size_t)(last_space - argument) + 1;
    char *before = mem_strndup(argument, list->start);
    StringList used;
    strlist_init(&used);
    split_words(before, &used);
    free(before);
    for (const CommandValue *value = values; value->name != NULL; value++)
    {
        if (strlist_index_of(&used, value->name) < 0 && (used.length == 0 || values == sort_values))
            completion_list_add(list, argument + list->start, value->name, value->note);
    }
    strlist_free(&used);
}

static void complete_command(void *context, const char *answer, CompletionList *list)
{
    Editor *editor = context;
    size_t start = strspn(answer, " ");
    size_t length = strcspn(answer + start, " ");
    size_t argument = start + length + strspn(answer + start + length, " ");
    list->ignores_case = true;
    if (argument == start + length)
    {
        complete_command_name(answer + start, list);
        list->start = start;
        return;
    }
    char *name = mem_strndup(answer + start, length);
    const ExtendedCommand *command = find_command(name);
    free(name);
    if (command != NULL && command->values != NULL)
        complete_value(command->values, answer + argument, list);
    else if (command != NULL && command->complete != NULL)
        command->complete(editor, answer + argument, list);
    list->start += argument;
}

static void run(Editor *editor, const char *name, const char *argument)
{
    const ExtendedCommand *command = find_command(name);
    if (command != NULL)
    {
        command->run(editor, argument);
        return;
    }
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, "Unknown command: ");
    sb_append(&message, name);
    status_bar_show_error(&editor->status, sb_text(&message));
    sb_free(&message);
}

void extended_execute(void *context)
{
    Editor *editor = ((ExtendedCommands *)context)->editor;
    Completer completer = { editor, complete_command, false, false }; /* A command runs only on Enter. */
    char *line = prompter_ask(editor->prompter, "Command: ", "", "command", &completer);
    if (line == NULL)
        return;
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
                sb_append_char(&argument, ' ');
            sb_append(&argument, words.data[i]);
        }
        run(editor, words.data[0], sb_text(&argument));
        sb_free(&argument);
    }
    strlist_free(&words);
}
