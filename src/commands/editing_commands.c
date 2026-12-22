#include "editing_commands.h"

#include <stdbool.h>
#include <stdlib.h>

#include "block_commands.h"
#include "characters/character_class.h"
#include "characters/display_width.h"
#include "command_group.h"
#include "editing/line_start.h"
#include "editing/word_stops.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "indentation.h"
#include "paragraph_commands.h"
#include "rendering/editor_renderer.h"

#define NO_ASCII_EQUIVALENT (-1)
#define IGNORED (-2)

EditingCommands *editing_commands_new(Editor *editor)
{
    EditingCommands *self = mem_zalloc(sizeof(EditingCommands));
    self->editor = editor;
    return self;
}

void editing_commands_free(EditingCommands *self)
{
    free(self);
}

void editing_commands_register(EditingCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "Enter", editing_enter, self);
    keymap_bind(keymap, "S-Enter", editing_enter, self);
    keymap_bind(keymap, "C-m", editing_split_line, self);
    keymap_bind(keymap, "C-Enter", editing_open_line, self);
    keymap_bind(keymap, "Tab", editing_tab, self);
    keymap_bind(keymap, "S-Tab", editing_back_tab, self);
    keymap_bind(keymap, "Bksp", editing_backspace, self);
    keymap_bind(keymap, "S-Bksp", editing_backspace, self);
    keymap_bind(keymap, "Del", editing_delete, self);
    keymap_bind(keymap, "M-d", editing_delete_line, self);
    keymap_bind(keymap, "M-k", editing_delete_to_end_of_line, self);
    keymap_bind(keymap, "C-k", editing_delete_to_start_of_line, self);
    keymap_bind(keymap, "C-Bksp", editing_delete_previous_word, self);
    keymap_bind(keymap, "M-Bksp", editing_delete_next_word, self);
    keymap_bind(keymap, "M-i", editing_toggle_insert_mode, self);
    keymap_bind(keymap, "M-u", editing_undo, self);
    keymap_bind(keymap, "Pad*", editing_undo, self);
    keymap_bind(keymap, "C-u", editing_redo, self);
    keymap_bind(keymap, "M-q", editing_quote, self);
}

static Editor *editor_of(void *context)
{
    return ((EditingCommands *)context)->editor;
}

void editing_self_insert(EditingCommands *self, rune character)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    Editor *editor = self->editor;
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (character == ' ' && editor->insert_mode && blocks_is_column_block(editor->blocks))
    {
        blocks_insert_space_in_columns(editor->blocks);
        return;
    }
    int line = window->cursor_line;
    int index = document_prepare_insert(document, line, window->cursor_column);
    if (display_width_of(character) == 0 && character != '\t')
    {
        /* A combining mark attaches to the character before it. */
        document_insert_at(document, line, index, &character, 1);
        return;
    }
    const RuneList *text = document_line(document, line);
    if (!editor->insert_mode && index < text->length)
    {
        if (text->data[index] == '\t')
        {
            document_expand_tab(document, line, index);
        }
        const RuneList *fresh = document_line(document, line);
        document_delete_range(document, line, index, line, display_width_cluster_end(fresh->data, fresh->length, index), NULL);
    }
    document_insert_at(document, line, index, &character, 1);
    window->cursor_column = document_column_of(document, line, index + 1);
    if (!line_start_is_blank(character))
    {
        paragraphs_wrap(editor); /* Only for a word: a blank past the margin waits for the next one. */
    }
}

void editing_insert_text(EditingCommands *self, const rune *text, int length)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    EditorWindow *window = command_window(self->editor);
    int index = document_prepare_insert(window->document, window->cursor_line, window->cursor_column);
    TextPosition start = text_position(window->cursor_line, index);
    document_insert(window->document, start, text, length);
    editor_window_move_to(window, text_position_after_insertion(start, text, length));
}

/*
 * Below the end of the document, Enter and the other keys that would add a line only move the cursor to the start of the next
 * line, as in BRIEF, so that the document doesn't change. Returns whether the cursor was below the end.
 */
static bool move_down_below_end(EditorWindow *window)
{
    if (!editor_window_is_below_end(window))
    {
        return false;
    }
    if (window->cursor_line < editor_window_last_cursor_line(window))
    {
        window->cursor_line++;
    }
    window->cursor_column = 0;
    return true;
}

void editing_enter(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    if (move_down_below_end(window))
    {
        return;
    }
    if (!editor->insert_mode)
    {
        if (window->cursor_line == document_line_count(window->document) - 1)
        {
            rune newline = '\n';
            document_insert_at(window->document, window->cursor_line, editor_window_current_line(window)->length, &newline, 1);
        }
        window->cursor_line++;
        window->cursor_column = 0;
        return;
    }
    editing_split_line(context);
}

/* The indentation of text[0..length) (copied). */
static Indentation indentation_of(const Editor *editor, const Document *document, const rune *text, int length)
{
    Indentation indentation;
    runelist_init(&indentation.whitespace);
    indentation.column = 0;
    if (!editor->settings->auto_indent)
    {
        return indentation;
    }
    int blanks = character_leading_blanks(text, length);
    if (blanks == length)
    {
        indentation.column = -1;
        return indentation;
    }
    runelist_add_range(&indentation.whitespace, text, blanks);
    indentation.column = display_width_column_of(text, length, blanks, document_tab_width(document));
    return indentation;
}

void editing_split_line(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    if (move_down_below_end(window))
    {
        return;
    }
    Document *document = window->document;
    int line = window->cursor_line;
    ColumnLocation location = document_locate(document, line, window->cursor_column);
    const RuneList *text = document_line(document, line);
    int index = location.index < text->length ? location.index : text->length;
    if (index < text->length && text->data[index] == '\t' && location.offset > 0)
    {
        document_expand_tab(document, line, index);
        index = document_locate(document, line, window->cursor_column).index;
        text = document_line(document, line);
    }
    Indentation indentation = indentation_of(editor, document, text->data, index);
    int new_column = indentation.column;
    bool at_end = index == text->length;
    if (new_column < 0)
    {
        /* The text before the cursor is blank: keep the cursor column at the end of the line. */
        new_column = editor->settings->auto_indent && at_end ? window->cursor_column : 0;
    }
    rune newline = '\n';
    if (at_end)
    {
        document_insert_at(document, line, index, &newline, 1);
        window->cursor_line++;
        window->cursor_column = new_column;
        indentation_free(&indentation);
        return;
    }
    int blanks = character_leading_blanks(text->data + index, text->length - index);
    if (blanks > 0 && editor->settings->auto_indent)
    {
        document_delete_range(document, line, index, line, index + blanks, NULL);
    }
    RuneList inserted;
    runelist_init(&inserted);
    runelist_add(&inserted, '\n');
    runelist_add_range(&inserted, indentation.whitespace.data, indentation.whitespace.length);
    document_insert_at(document, line, index, inserted.data, inserted.length);
    runelist_free(&inserted);
    window->cursor_line++;
    window->cursor_column = editor->settings->auto_indent ? new_column : 0;
    indentation_free(&indentation);
}

void editing_open_line(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    if (move_down_below_end(window))
    {
        return;
    }
    Document *document = window->document;
    int line = window->cursor_line;
    rune newline = '\n';
    document_insert_at(document, line, document_line(document, line)->length, &newline, 1);
    const RuneList *text = document_line(document, line);
    Indentation indentation = indentation_of(editor, document, text->data, text->length);
    window->cursor_line++;
    window->cursor_column = indentation.column > 0 ? indentation.column : 0;
    indentation_free(&indentation);
}

void editing_tab(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (document_mark(document) != NULL && editor->settings->auto_indent)
    {
        blocks_indent_block(editor->blocks, 1);
        return;
    }
    int tab_width = document_tab_width(document);
    int next_stop = (window->cursor_column / tab_width + 1) * tab_width;
    if (!editor->insert_mode)
    {
        window->cursor_column = next_stop;
        return;
    }
    int index = document_prepare_insert(document, window->cursor_line, window->cursor_column);
    RuneList filler;
    runelist_init(&filler);
    if (document_use_tabs(document))
    {
        runelist_add(&filler, '\t');
    }
    else
    {
        runelist_add_repeat(&filler, ' ', next_stop - window->cursor_column);
    }
    document_insert_at(document, window->cursor_line, index, filler.data, filler.length);
    runelist_free(&filler);
    window->cursor_column = next_stop;
}

void editing_back_tab(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (document_mark(document) != NULL && editor->settings->auto_indent)
    {
        blocks_indent_block(editor->blocks, -1);
        return;
    }
    if (window->cursor_column > 0)
    {
        int tab_width = document_tab_width(document);
        window->cursor_column = (window->cursor_column - 1) / tab_width * tab_width;
    }
}

static void backspace_at_line_start(Editor *editor)
{
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (window->cursor_line == 0 || window->cursor_line == window->top_line)
    {
        return; /* BRIEF: no backspace from the upper left corner of the window */
    }
    int previous = window->cursor_line - 1;
    int width = document_line_width(document, previous);
    /* Below the end there is no line to join with the one above: the cursor only goes to the end of that line. */
    if (editor->insert_mode && !editor_window_is_below_end(window))
    {
        document_delete_range(document, previous, document_line(document, previous)->length, window->cursor_line, 0, NULL);
    }
    window->cursor_line = previous;
    window->cursor_column = width;
}

void editing_backspace(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (window->cursor_column == 0)
    {
        backspace_at_line_start(editor);
        return;
    }
    int line = window->cursor_line;
    const RuneList *text = document_line(document, line);
    if (window->cursor_column > document_line_width(document, line))
    {
        window->cursor_column--; /* in virtual space */
        return;
    }
    ColumnLocation previous = document_locate(document, line, window->cursor_column - 1);
    int index = previous.index;
    int tab_width = document_tab_width(document);
    if (text->data[index] == '\t' &&
        previous.offset + 1 < display_width_at('\t', document_column_of(document, line, index), tab_width))
    {
        /* Inside a tab. */
        if (!editor->insert_mode)
        {
            window->cursor_column--;
            return;
        }
        document_expand_tab(document, line, index);
        text = document_line(document, line);
        index = document_locate(document, line, window->cursor_column - 1).index;
    }
    if (!editor->insert_mode)
    {
        if (text->data[index] == '\t')
        {
            window->cursor_column--;
            return;
        }
        document_delete_range(document, line, index, line, display_width_cluster_end(text->data, text->length, index), NULL);
        rune space = ' ';
        document_insert_at(document, line, index, &space, 1);
        window->cursor_column = document_column_of(document, line, index);
        return;
    }
    document_delete_range(document, line, index, line, display_width_cluster_end(text->data, text->length, index), NULL);
    window->cursor_column = document_column_of(document, line, index);
}

void editing_delete(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (document_mark(document) != NULL)
    {
        blocks_delete_block(editor->blocks);
        status_bar_show(&editor->status, "Block deleted.");
        return;
    }
    int line = window->cursor_line;
    ColumnLocation location = document_locate(document, line, window->cursor_column);
    const RuneList *text = document_line(document, line);
    if (location.index >= text->length)
    {
        if (line + 1 >= document_line_count(document))
        {
            return;
        }
        if (location.offset > 0)
        {
            document_pad_to(document, line, window->cursor_column);
        }
        document_delete_range(document, line, document_line(document, line)->length, line + 1, 0, NULL);
        return;
    }
    int index = location.index;
    if (location.offset > 0 && text->data[index] == '\t')
    {
        document_expand_tab(document, line, index);
        index = document_locate(document, line, window->cursor_column).index;
    }
    const RuneList *fresh = document_line(document, line);
    document_delete_range(document, line, index, line, display_width_cluster_end(fresh->data, fresh->length, index), NULL);
}

void editing_delete_line(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int line = window->cursor_line;
    if (editor_window_is_below_end(window))
    {
        return; /* The lines below the end are not in the document. */
    }
    if (document_line_count(document) == 1)
    {
        document_delete_range(document, 0, 0, 0, document_line(document, 0)->length, NULL);
    }
    else if (line < document_line_count(document) - 1)
    {
        document_delete_range(document, line, 0, line + 1, 0, NULL);
    }
    else
    {
        document_delete_range(document, line - 1, document_line(document, line - 1)->length, line,
                              document_line(document, line)->length, NULL);
        window->cursor_line--;
    }
}

void editing_delete_to_end_of_line(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int line = window->cursor_line;
    ColumnLocation location = document_locate(document, line, window->cursor_column);
    if (location.index >= document_line(document, line)->length)
    {
        return;
    }
    document_split_tab_at(document, line, window->cursor_column);
    int index = document_locate(document, line, window->cursor_column).index;
    document_delete_range(document, line, index, line, document_line(document, line)->length, NULL);
}

void editing_delete_to_start_of_line(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int line = window->cursor_line;
    if (window->cursor_column > document_line_width(document, line))
    {
        editing_delete_line(context);
        window->cursor_column = 0;
        return;
    }
    document_split_tab_at(document, line, window->cursor_column);
    int index = document_locate(document, line, window->cursor_column).index;
    document_delete_range(document, line, 0, line, index, NULL);
    window->cursor_column = 0;
}

void editing_delete_previous_word(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    if (window->cursor_column == 0)
    {
        editing_backspace(context);
        return;
    }
    int line = window->cursor_line;
    const RuneList *text = document_line(document, line);
    int end = editor_window_cursor_index(window);
    int stop = word_stops_previous(text, end);
    int start = stop < 0 ? 0 : stop; /* only white space before the cursor: all of it */
    document_delete_range(document, line, start, line, end, NULL);
    window->cursor_column = document_column_of(document, line, start);
}

void editing_delete_next_word(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    EditorWindow *window = command_window(editor_of(context));
    Document *document = window->document;
    int line = window->cursor_line;
    const RuneList *text = document_line(document, line);
    int start = document_locate(document, line, window->cursor_column).index;
    if (start >= text->length)
    {
        editing_delete(context);
        return;
    }
    document_delete_range(document, line, start, line, word_stops_next(text, start), NULL);
}

void editing_toggle_insert_mode(void *context)
{
    Editor *editor = editor_of(context);
    editor->insert_mode = !editor->insert_mode;
    status_bar_show(&editor->status, editor->insert_mode ? "Insert mode." : "Overstrike mode.");
}

void editing_undo(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    if (document_undo_changes_text(window->document) && !command_can_change(editor))
    {
        return;
    }
    CursorPosition before;
    if (!document_undo(window->document, &before))
    {
        status_bar_show(&editor->status, "Nothing to undo.");
        return;
    }
    editor_window_move_cursor(window, before);
    editor_window_clamp_to_document(window);
    editor->is_view_recorded = true;
    status_bar_show(&editor->status, "Undone.");
}

void editing_redo(void *context)
{
    Editor *editor = editor_of(context);
    EditorWindow *window = command_window(editor);
    if (document_redo_changes_text(window->document) && !command_can_change(editor))
    {
        return;
    }
    CursorPosition after;
    if (!document_redo(window->document, &after))
    {
        status_bar_show(&editor->status, "Nothing to redo.");
        return;
    }
    editor_window_move_cursor(window, after);
    editor_window_clamp_to_document(window);
    editor->is_view_recorded = true;
    status_bar_show(&editor->status, "Redone.");
}

static rune quoted_character(const InputEvent *input)
{
    if (input->key == KEY_CHARACTER && input_event_has_ctrl(input))
    {
        if (input->character >= 'a' && input->character <= 'z')
        {
            return input->character - 'a' + 1;
        }
        switch (input->character)
        {
            case ' ':
                return 0;
            case '\\':
                return 0x1C;
            case ']':
                return 0x1D;
            case '^':
                return 0x1E;
            case '-':
                return 0x1F;
            default:
                return IGNORED;
        }
    }
    if (input->key == KEY_CHARACTER && !input_event_has_alt(input))
    {
        return input->character;
    }
    switch (input->key)
    {
        case KEY_TAB:
            return '\t';
        case KEY_ENTER:
            return '\r';
        case KEY_ESCAPE:
            return 0x1B;
        case KEY_BACKSPACE:
            return 0x08;
        default:
            return NO_ASCII_EQUIVALENT;
    }
}

void editing_quote(void *context)
{
    if (!command_can_change(editor_of(context)))
    {
        return;
    }
    EditingCommands *self = context;
    Editor *editor = self->editor;
    status_bar_show(&editor->status, "Quote:");
    editor_renderer_render(editor->renderer);
    InputEvent input = input_queue_next(&editor->input);
    while (input.kind == INPUT_REDRAW)
    {
        editor_renderer_render(editor->renderer);
        input = input_queue_next(&editor->input);
    }
    status_bar_clear(&editor->status);
    if (!input_event_is_key(&input))
    {
        input_event_dispose(&input);
        return;
    }
    rune character = quoted_character(&input);
    if (character >= 0)
    {
        editing_self_insert(self, character);
        return;
    }
    char name[48];
    Command command;
    if (character == NO_ASCII_EQUIVALENT && keymap_find(editor->keymap, input_event_name(&input, name, sizeof(name)), &command))
    {
        command.function(command.context);
    }
}
