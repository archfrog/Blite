#include "cursor_commands.h"

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "command_group.h"
#include "editing/bracket_matcher.h"
#include "editing/word_stops.h"
#include "foundation/memory.h"

CursorCommands *cursor_commands_new(Editor *editor)
{
    CursorCommands *self = mem_zalloc(sizeof(CursorCommands));
    self->editor = editor;
    return self;
}

void cursor_commands_free(CursorCommands *self)
{
    free(self);
}

void cursor_commands_register(CursorCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "Up", cursor_up, self);
    keymap_bind(keymap, "Down", cursor_down, self);
    keymap_bind(keymap, "Left", cursor_left, self);
    keymap_bind(keymap, "Right", cursor_right, self);
    keymap_bind(keymap, "Home", cursor_home, self);
    keymap_bind(keymap, "End", cursor_end, self);
    keymap_bind(keymap, "PgUp", cursor_page_up, self);
    keymap_bind(keymap, "PgDn", cursor_page_down, self);
    keymap_bind(keymap, "C-Home", cursor_top_of_window, self);
    keymap_bind(keymap, "C-End", cursor_end_of_window, self);
    keymap_bind(keymap, "C-PgUp", cursor_top_of_buffer, self);
    keymap_bind(keymap, "C-PgDn", cursor_end_of_buffer, self);
    keymap_bind(keymap, "S-Home", cursor_left_side_of_window, self);
    keymap_bind(keymap, "S-End", cursor_right_side_of_window, self);
    keymap_bind(keymap, "M-Home", cursor_left_side_of_window, self);
    keymap_bind(keymap, "M-End", cursor_right_side_of_window, self);
    keymap_bind(keymap, "C-Left", cursor_previous_word, self);
    keymap_bind(keymap, "C-Right", cursor_next_word, self);
    keymap_bind(keymap, "M-Left", cursor_previous_bracket, self);
    keymap_bind(keymap, "M-Right", cursor_next_bracket, self);
    keymap_bind(keymap, "C-d", cursor_scroll_buffer_down, self);
    keymap_bind(keymap, "C-e", cursor_scroll_buffer_up, self);
    keymap_bind(keymap, "C-t", cursor_line_to_top, self);
    keymap_bind(keymap, "C-b", cursor_line_to_bottom, self);
    keymap_bind(keymap, "C-c", cursor_center_line, self);
    keymap_bind(keymap, "M-g", cursor_go_to_line, self);
}

static Editor *editor_of(void *context)
{
    return ((CursorCommands *)context)->editor;
}

static int minimum(int a, int b)
{
    return a < b ? a : b;
}

static int maximum(int a, int b)
{
    return a > b ? a : b;
}

void cursor_up(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    if (window->cursor_line > 0)
    {
        window->cursor_line--;
    }
}

void cursor_down(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    /* As in BRIEF, also below the end of the document: the lines there are empty until something is typed on them. */
    if (window->cursor_line < editor_window_last_cursor_line(window))
    {
        window->cursor_line++;
    }
}

void cursor_left(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    if (window->cursor_column == 0)
    {
        return;
    }
    const RuneList *line = editor_window_current_line(window);
    int index = document_locate(window->document, window->cursor_line, window->cursor_column - 1).index;
    if (index < line->length && line->data[index] != '\t' && display_width_of(line->data[index]) == 2)
    {
        window->cursor_column = document_column_of(window->document, window->cursor_line, index);
        return;
    }
    window->cursor_column--;
}

void cursor_right(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    const RuneList *line = editor_window_current_line(window);
    ColumnLocation location = document_locate(window->document, window->cursor_line, window->cursor_column);
    if (location.index < line->length && line->data[location.index] != '\t' && display_width_of(line->data[location.index]) == 2)
    {
        window->cursor_column += 2 - location.offset;
        return;
    }
    window->cursor_column++;
}

void cursor_home(void *context)
{
    CursorCommands *self = context;
    EditorWindow *window = command_window(self->editor);
    self->home_presses = strcmp(self->editor->last_command, "Home") == 0 ? self->home_presses + 1 : 1;
    if (self->home_presses == 1)
    {
        window->cursor_column = 0;
    }
    else if (self->home_presses == 2)
    {
        window->cursor_line = window->top_line;
        window->cursor_column = 0;
    }
    else
    {
        cursor_top_of_buffer(context);
    }
}

void cursor_end(void *context)
{
    CursorCommands *self = context;
    EditorWindow *window = command_window(self->editor);
    self->end_presses = strcmp(self->editor->last_command, "End") == 0 ? self->end_presses + 1 : 1;
    if (self->end_presses == 2)
    {
        cursor_end_of_window(context);
    }
    else if (self->end_presses >= 3)
    {
        window->cursor_line = document_line_count(window->document) - 1;
    }
    window->cursor_column = document_line_width(window->document, window->cursor_line);
}

void cursor_top_of_window(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    window->cursor_line = window->top_line;
}

void cursor_end_of_window(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    window->cursor_line = minimum(window->top_line + command_text_rows(editor) - 1, document_line_count(window->document) - 1);
}

void cursor_top_of_buffer(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    window->cursor_line = 0;
    window->cursor_column = 0;
}

void cursor_end_of_buffer(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    window->cursor_line = document_line_count(window->document) - 1;
    window->cursor_column = document_line_width(window->document, window->cursor_line);
}

void cursor_left_side_of_window(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    window->cursor_column = window->left_column;
}

void cursor_right_side_of_window(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    window->cursor_column = window->left_column + window->width - 1;
}

void cursor_page_down(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    int rows = command_text_rows(editor);
    /* As in BRIEF, the cursor goes on below the end of the document, but the window only until the last line is on its top row. */
    window->top_line = minimum(window->top_line + rows, document_line_count(window->document) - 1);
    window->cursor_line = minimum(window->cursor_line + rows, editor_window_last_cursor_line(window));
}

void cursor_page_up(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    int rows = command_text_rows(editor);
    window->top_line = maximum(0, window->top_line - rows);
    window->cursor_line = maximum(0, window->cursor_line - rows);
}

void cursor_scroll_buffer_down(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    if (window->top_line > 0)
    {
        window->top_line--;
        if (window->cursor_line >= window->top_line + command_text_rows(editor))
        {
            window->cursor_line = window->top_line + command_text_rows(editor) - 1;
        }
    }
}

void cursor_scroll_buffer_up(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    if (window->top_line < document_line_count(window->document) - 1)
    {
        window->top_line++;
        if (window->cursor_line < window->top_line)
        {
            window->cursor_line = window->top_line;
        }
    }
}

void cursor_line_to_top(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    window->top_line = window->cursor_line;
}

void cursor_line_to_bottom(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    window->top_line = maximum(0, window->cursor_line - command_text_rows(editor) + 1);
}

void cursor_center_line(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    window->top_line = maximum(0, window->cursor_line - command_text_rows(editor) / 2);
}

void cursor_next_word(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int last_line = document_line_count(document) - 1;
    if (window->cursor_line > last_line)
    {
        return; /* Below the end there are no more words. */
    }
    int line = window->cursor_line;
    int index = word_stops_next(document_line(document, line), document_locate(document, line, window->cursor_column).index);
    while (index >= document_line(document, line)->length && line < last_line)
    {
        line++;
        index = word_stops_first(document_line(document, line), 0);
    }
    if (index >= document_line(document, line)->length)
    {
        return; /* As in BRIEF, the cursor stays when no word follows it, also on the last word of the last line. */
    }
    editor_window_move_to_index(window, line, index);
}

void cursor_previous_word(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int line = window->cursor_line;
    int index = word_stops_previous(document_line(document, line), editor_window_cursor_index(window));
    while (index < 0 && line > 0)
    {
        line--;
        const RuneList *text = document_line(document, line);
        index = word_stops_previous(text, text->length);
    }
    editor_window_move_to_index(window, line, maximum(0, index));
}

void cursor_go_to_line(void *context)
{
    Editor *editor = editor_of(context);
    char *answer = prompter_ask(editor->prompter, "Go to line: ", "", "line", NULL);
    if (answer == NULL)
    {
        return;
    }
    cursor_go_to_line_number(editor, answer);
    free(answer);
}

/* The longest number that a message repeats in full. */
#define GO_TO_LINE_SHOWN_DIGITS 20

void cursor_go_to_line_number(Editor *editor, const char *text)
{
    const char *digits = text;
    while (*digits == ' ' || *digits == '\t')
    {
        digits++;
    }
    if (*digits == '\0')
    {
        return; /* An empty answer ends the command, as Esc does. */
    }
    /*
     * Read here rather than with strtol, whose report of a number too large for a long differs between C libraries (musl, in
     * the static builds, differs from glibc): a number of any length is either a line or past the end.
     */
    const char *first_digit = *digits == '+' ? digits + 1 : digits;
    const char *number_end = first_digit;
    long number = 0;
    bool is_too_large = false;
    while (*number_end >= '0' && *number_end <= '9')
    {
        int digit = *number_end - '0';
        if (is_too_large || number > (LONG_MAX - digit) / 10)
        {
            is_too_large = true;
        }
        else
        {
            number = number * 10 + digit;
        }
        number_end++;
    }
    const char *end = number_end;
    while (*end == ' ' || *end == '\t')
    {
        end++;
    }
    if (number_end == first_digit || *end != '\0' || (!is_too_large && number < 1))
    {
        status_bar_show_error(&editor->status, "Invalid number specified.");
        return;
    }
    EditorWindow *window = command_window(editor);
    int line_count = document_line_count(window->document);
    if (!is_too_large && number <= line_count)
    {
        window->cursor_line = (int)number - 1;
        return;
    }
    window->cursor_line = line_count - 1;
    int length = (int)(number_end - digits);
    char message[128];
    snprintf(message, sizeof(message), "Line %.*s%s is past the end: moved to the last line, %d.",
             length < GO_TO_LINE_SHOWN_DIGITS ? length : GO_TO_LINE_SHOWN_DIGITS, digits,
             length > GO_TO_LINE_SHOWN_DIGITS ? "..." : "", line_count);
    status_bar_show(&editor->status, message);
}

/* Moves to the bracket that bracket_matcher finds forward or backward, or says that there is none. */
static void go_to_bracket(Editor *editor, bool is_forward)
{
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    TextPosition from = editor_window_cursor_in_text(window);
    TextPosition found;
    bool is_found = is_forward ? bracket_matcher_forward(document_lines(document), document_line_count(document), from, &found)
                               : bracket_matcher_backward(document_lines(document), document_line_count(document), from, &found);
    if (!is_found)
    {
        const RuneList *line = document_line(document, from.line);
        bool is_on_bracket = from.index < line->length && bracket_matcher_starts_pair(line->data[from.index], is_forward);
        status_bar_show(&editor->status, is_on_bracket ? "This bracket has no partner." : "The cursor is not between brackets.");
        return;
    }
    editor_window_move_to(window, found);
}

void cursor_next_bracket(void *context)
{
    go_to_bracket(editor_of(context), true);
}

void cursor_previous_bracket(void *context)
{
    go_to_bracket(editor_of(context), false);
}
