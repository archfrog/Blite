#include "cursor_commands.h"

#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "command_group.h"
#include "foundation/memory.h"

CursorCommands *cursor_commands_new(Editor *editor)
{
    CursorCommands *commands = mem_zalloc(sizeof(CursorCommands));
    commands->editor = editor;
    return commands;
}

void cursor_commands_free(CursorCommands *commands)
{
    free(commands);
}

void cursor_commands_register(CursorCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "Up", cursor_up, commands);
    keymap_bind(keymap, "Down", cursor_down, commands);
    keymap_bind(keymap, "Left", cursor_left, commands);
    keymap_bind(keymap, "Right", cursor_right, commands);
    keymap_bind(keymap, "Home", cursor_home, commands);
    keymap_bind(keymap, "End", cursor_end, commands);
    keymap_bind(keymap, "PgUp", cursor_page_up, commands);
    keymap_bind(keymap, "PgDn", cursor_page_down, commands);
    keymap_bind(keymap, "C-Home", cursor_top_of_window, commands);
    keymap_bind(keymap, "C-End", cursor_end_of_window, commands);
    keymap_bind(keymap, "C-PgUp", cursor_top_of_buffer, commands);
    keymap_bind(keymap, "C-PgDn", cursor_end_of_buffer, commands);
    keymap_bind(keymap, "S-Home", cursor_left_side_of_window, commands);
    keymap_bind(keymap, "S-End", cursor_right_side_of_window, commands);
    keymap_bind(keymap, "M-Home", cursor_left_side_of_window, commands);
    keymap_bind(keymap, "M-End", cursor_right_side_of_window, commands);
    keymap_bind(keymap, "C-Left", cursor_previous_word, commands);
    keymap_bind(keymap, "C-Right", cursor_next_word, commands);
    keymap_bind(keymap, "C-d", cursor_scroll_buffer_down, commands);
    keymap_bind(keymap, "C-e", cursor_scroll_buffer_up, commands);
    keymap_bind(keymap, "C-t", cursor_line_to_top, commands);
    keymap_bind(keymap, "C-b", cursor_line_to_bottom, commands);
    keymap_bind(keymap, "C-c", cursor_center_line, commands);
    keymap_bind(keymap, "M-g", cursor_go_to_line, commands);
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
    if (window->cursor_line < document_line_count(window->document) - 1)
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
    const IntList *line = editor_window_current_line(window);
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
    const IntList *line = editor_window_current_line(window);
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
    CursorCommands *commands = context;
    EditorWindow *window = command_window(commands->editor);
    commands->home_presses = strcmp(commands->editor->last_command, "Home") == 0 ? commands->home_presses + 1 : 1;
    if (commands->home_presses == 1)
    {
        window->cursor_column = 0;
    }
    else if (commands->home_presses == 2)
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
    CursorCommands *commands = context;
    EditorWindow *window = command_window(commands->editor);
    commands->end_presses = strcmp(commands->editor->last_command, "End") == 0 ? commands->end_presses + 1 : 1;
    if (commands->end_presses == 2)
    {
        cursor_end_of_window(context);
    }
    else if (commands->end_presses >= 3)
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
    if (window->top_line + rows < document_line_count(window->document))
    {
        window->top_line += rows;
    }
    window->cursor_line = minimum(window->cursor_line + rows, document_line_count(window->document) - 1);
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
    int line = window->cursor_line;
    int index = document_locate(document, line, window->cursor_column).index;
    const IntList *text = document_line(document, line);
    while (index < text->length && character_is_word(text->data[index]))
    {
        index++;
    }
    for (;;)
    {
        text = document_line(document, line);
        while (index < text->length && !character_is_word(text->data[index]))
        {
            index++;
        }
        if (index < text->length || line == document_line_count(document) - 1)
        {
            break;
        }
        line++;
        index = 0;
    }
    editor_window_move_to_index(window, line, index);
}

void cursor_previous_word(void *context)
{
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int line = window->cursor_line;
    int index = editor_window_cursor_index(window);
    for (;;)
    {
        const IntList *text = document_line(document, line);
        while (index > 0 && !character_is_word(text->data[index - 1]))
        {
            index--;
        }
        if (index > 0 || line == 0)
        {
            break;
        }
        line--;
        index = document_line(document, line)->length;
    }
    const IntList *word_line = document_line(document, line);
    while (index > 0 && character_is_word(word_line->data[index - 1]))
    {
        index--;
    }
    editor_window_move_to_index(window, line, index);
}

void cursor_go_to_line(void *context)
{
    Editor *editor = editor_of(context);
    char *answer = prompter_ask(editor->prompter, "Go to line: ", "", "line", 0);
    if (answer == NULL)
    {
        return;
    }
    char *end;
    long number = strtol(answer, &end, 10);
    while (*end == ' ' || *end == '\t')
    {
        end++;
    }
    int valid = end != answer && *end == '\0' && number >= 1;
    free(answer);
    if (!valid)
    {
        return;
    }
    EditorWindow *window = command_window(editor);
    window->cursor_line = clamp((int)number - 1, 0, document_line_count(window->document) - 1);
}
