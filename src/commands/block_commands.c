#include "block_commands.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "characters/unicode.h"
#include "command_group.h"
#include "editing/marked_block.h"
#include "editing_commands.h"
#include "foundation/memory.h"

BlockCommands *block_commands_new(Editor *editor)
{
    BlockCommands *commands = mem_zalloc(sizeof(BlockCommands));
    commands->editor = editor;
    return commands;
}

void block_commands_free(BlockCommands *commands)
{
    free(commands);
}

void block_commands_register(BlockCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "M-m", blocks_mark_inclusive, commands);
    keymap_bind(keymap, "M-a", blocks_mark_non_inclusive, commands);
    keymap_bind(keymap, "M-c", blocks_mark_columns, commands);
    keymap_bind(keymap, "M-l", blocks_mark_lines, commands);
    keymap_bind(keymap, "Pad+", blocks_copy, commands);
    keymap_bind(keymap, "C-Ins", blocks_copy, commands);
    keymap_bind(keymap, "Pad-", blocks_cut, commands);
    keymap_bind(keymap, "S-Del", blocks_cut, commands);
    keymap_bind(keymap, "Ins", blocks_paste, commands);
    keymap_bind(keymap, "S-Ins", blocks_paste, commands);
}

static void toggle_mark(BlockCommands *commands, MarkKind kind, const char *message)
{
    Editor *editor = commands->editor;
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    Mark *mark = document_mark(document);
    if (mark == NULL)
    {
        document_set_mark(document, kind, window->cursor_line, window->cursor_column);
        status_bar_show(&editor->status, message);
        return;
    }
    if (mark->kind == kind)
    {
        document_clear_mark(document);
        status_bar_show(&editor->status, "Mark removed.");
        return;
    }
    mark->kind = kind;
    status_bar_show(&editor->status, message);
}

void blocks_mark_inclusive(void *context)
{
    toggle_mark(context, MARK_INCLUSIVE, "Mark set.");
}

void blocks_mark_non_inclusive(void *context)
{
    toggle_mark(context, MARK_NON_INCLUSIVE, "Non-inclusive mark set.");
}

void blocks_mark_columns(void *context)
{
    toggle_mark(context, MARK_COLUMN, "Column mark set.");
}

void blocks_mark_lines(void *context)
{
    toggle_mark(context, MARK_LINE, "Line mark set.");
}

static MarkedBlock current_block(BlockCommands *commands)
{
    MarkedBlock block;
    marked_block_of(command_window(commands->editor), &block);
    return block;
}

/* The part of a line that covers display columns first..last, padded with spaces to the full width. */
static void column_slice(const IntList *line, int first, int last, int tab_width, LineList *lines)
{
    IntList slice;
    intlist_init(&slice);
    int column = 0;
    for (int i = 0; i < line->length; i++)
    {
        int character = line->data[i];
        int width = display_width_at(character, column, tab_width);
        if (width == 0)
        {
            if (column - 1 >= first && column - 1 <= last && slice.length > 0)
            {
                intlist_add(&slice, character);
            }
            continue;
        }
        for (int k = 0; k < width; k++)
        {
            int cell = column + k;
            if (cell < first || cell > last)
            {
                continue;
            }
            if (character == '\t')
            {
                intlist_add(&slice, ' ');
            }
            else if (k == 0)
            {
                intlist_add(&slice, character);
            }
        }
        column += width;
        if (column > last)
        {
            break;
        }
    }
    while (display_width_of_line(slice.data, slice.length, tab_width) < last - first + 1)
    {
        intlist_add(&slice, ' ');
    }
    linelist_add_moved(lines, &slice);
}

static Scrap *scrap_of_current_line(BlockCommands *commands)
{
    const IntList *line = editor_window_current_line(command_window(commands->editor));
    LineList lines;
    linelist_init(&lines);
    linelist_add(&lines, line->data, line->length);
    return scrap_of_lines(&lines);
}

static Scrap *scrap_of(BlockCommands *commands, const MarkedBlock *block)
{
    Document *document = command_document(commands->editor);
    LineList lines;
    linelist_init(&lines);
    if (block->kind == MARK_LINE)
    {
        for (int line = marked_block_first_line(block); line <= marked_block_last_line(block); line++)
        {
            const IntList *text = document_line(document, line);
            linelist_add(&lines, text->data, text->length);
        }
        return scrap_of_lines(&lines);
    }
    if (block->kind == MARK_COLUMN)
    {
        for (int line = marked_block_first_line(block); line <= marked_block_last_line(block); line++)
        {
            column_slice(document_line(document, line), block->first_column, block->last_column,
                         document_tab_width(document), &lines);
        }
        return scrap_of_columns(&lines, block->last_column - block->first_column + 1);
    }
    IntList text;
    intlist_init(&text);
    document_text_between(document, block->start, block->end, &text);
    Scrap *scrap = scrap_of_characters(block->kind, text.data, text.length);
    intlist_free(&text);
    return scrap;
}

void blocks_copy(void *context)
{
    BlockCommands *commands = context;
    Editor *editor = commands->editor;
    Document *document = command_document(editor);
    if (document_mark(document) == NULL)
    {
        editor_set_scrap(editor, scrap_of_current_line(commands));
        status_bar_show(&editor->status, "Line copied to scrap.");
        return;
    }
    MarkedBlock block = current_block(commands);
    editor_set_scrap(editor, scrap_of(commands, &block));
    document_clear_mark(document);
    status_bar_show(&editor->status, "Block copied to scrap.");
}

void blocks_cut(void *context)
{
    if (!command_can_change(((BlockCommands *)context)->editor))
    {
        return;
    }
    BlockCommands *commands = context;
    Editor *editor = commands->editor;
    Document *document = command_document(editor);
    if (document_mark(document) == NULL)
    {
        editor_set_scrap(editor, scrap_of_current_line(commands));
        editing_delete_line(editor->editing);
        status_bar_show(&editor->status, "Line deleted to scrap.");
        return;
    }
    MarkedBlock block = current_block(commands);
    editor_set_scrap(editor, scrap_of(commands, &block));
    blocks_delete_block(commands);
    status_bar_show(&editor->status, "Block deleted to scrap.");
}

static void delete_lines(Document *document, int first, int last)
{
    if (last + 1 < document_line_count(document))
    {
        document_delete_range(document, first, 0, last + 1, 0, NULL);
    }
    else if (first > 0)
    {
        document_delete_range(document, first - 1, document_line(document, first - 1)->length, last,
                              document_line(document, last)->length, NULL);
    }
    else
    {
        document_delete_range(document, 0, 0, last, document_line(document, last)->length, NULL);
    }
}

static void delete_columns(Document *document, int line, int first, int last)
{
    document_split_tab_at(document, line, last + 1);
    document_split_tab_at(document, line, first);
    const IntList *text = document_line(document, line);
    int start = document_index_at(document, line, first);
    int end = document_index_at(document, line, last + 1);
    while (end < text->length && text->data[end] != '\t' && display_width_of(text->data[end]) == 0)
    {
        end++; /* keep combining marks with their character */
    }
    if (start < end)
    {
        document_delete_range(document, line, start, line, end, NULL);
    }
}

void blocks_delete_block(BlockCommands *commands)
{
    EditorWindow *window = command_window(commands->editor);
    Document *document = window->document;
    if (document_mark(document) == NULL)
    {
        return;
    }
    MarkedBlock block = current_block(commands);
    if (block.kind == MARK_LINE)
    {
        delete_lines(document, marked_block_first_line(&block), marked_block_last_line(&block));
        int first = marked_block_first_line(&block);
        int last_line = document_line_count(document) - 1;
        window->cursor_line = first < last_line ? first : last_line;
    }
    else if (block.kind == MARK_COLUMN)
    {
        for (int line = marked_block_first_line(&block); line <= marked_block_last_line(&block); line++)
        {
            delete_columns(document, line, block.first_column, block.last_column);
        }
        window->cursor_line = marked_block_first_line(&block);
        window->cursor_column = block.first_column;
    }
    else
    {
        document_delete(document, block.start, block.end, NULL);
        editor_window_move_to(window, block.start);
    }
    document_clear_mark(document);
}

static void paste_lines(Editor *editor, const Scrap *scrap)
{
    EditorWindow *window = command_window(editor);
    IntList text;
    intlist_init(&text);
    for (int i = 0; i < scrap->lines.length; i++)
    {
        intlist_add_range(&text, scrap->lines.data[i].data, scrap->lines.data[i].length);
        intlist_add(&text, '\n');
    }
    document_insert_at(window->document, window->cursor_line, 0, text.data, text.length);
    intlist_free(&text);
    window->cursor_line += scrap->lines.length;
}

static void paste_columns(Editor *editor, const Scrap *scrap)
{
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    int column = window->cursor_column;
    for (int k = 0; k < scrap->lines.length; k++)
    {
        int line = window->cursor_line + k;
        if (line >= document_line_count(document))
        {
            int last = document_line_count(document) - 1;
            int newline = '\n';
            document_insert_at(document, last, document_line(document, last)->length, &newline, 1);
        }
        const IntList *piece = &scrap->lines.data[k];
        if (column >= document_line_width(document, line))
        {
            /* Beyond the end of the line: trailing spaces are not needed. */
            int length = piece->length;
            while (length > 0 && piece->data[length - 1] == ' ')
            {
                length--;
            }
            if (length == 0)
            {
                continue;
            }
            document_pad_to(document, line, column);
            document_insert_at(document, line, document_line(document, line)->length, piece->data, length);
            continue;
        }
        int index = document_prepare_insert(document, line, column);
        document_insert_at(document, line, index, piece->data, piece->length);
    }
    window->cursor_column = column + scrap->width;
}

void blocks_paste(void *context)
{
    if (!command_can_change(((BlockCommands *)context)->editor))
    {
        return;
    }
    BlockCommands *commands = context;
    Editor *editor = commands->editor;
    Scrap *scrap = editor->scrap;
    if (scrap == NULL)
    {
        status_bar_show_error(&editor->status, "Scrap is empty.");
        return;
    }
    if (scrap->kind == MARK_LINE)
    {
        paste_lines(editor, scrap);
    }
    else if (scrap->kind == MARK_COLUMN)
    {
        paste_columns(editor, scrap);
    }
    else
    {
        EditorWindow *window = command_window(editor);
        int index = document_prepare_insert(window->document, window->cursor_line, window->cursor_column);
        TextPosition start = text_position(window->cursor_line, index);
        document_insert(window->document, start, scrap->text.data, scrap->text.length);
        editor_window_move_to(window, text_position_after_insertion(start, scrap->text.data, scrap->text.length));
    }
    status_bar_show(&editor->status, "Scrap inserted.");
}

void blocks_lines_of_block(BlockCommands *commands, BlockLines *block)
{
    MarkedBlock marked = current_block(commands);
    Scrap *scrap = scrap_of(commands, &marked);
    linelist_init(&block->lines);
    if (!scrap_is_character_scrap(scrap))
    {
        linelist_copy(&block->lines, &scrap->lines);
        block->ends_with_line_ending = 1;
        scrap_free(scrap);
        return;
    }
    linelist_split(&block->lines, scrap->text.data, scrap->text.length);
    scrap_free(scrap);
    if (block->lines.length > 1 && block->lines.data[block->lines.length - 1].length == 0)
    {
        intlist_free(&block->lines.data[block->lines.length - 1]);
        block->lines.length--;
        block->ends_with_line_ending = 1;
        return;
    }
    block->ends_with_line_ending = 0;
}

void blocks_indent_block(BlockCommands *commands, int direction)
{
    if (!command_can_change(commands->editor))
    {
        return;
    }
    Document *document = command_document(commands->editor);
    MarkedBlock block = current_block(commands);
    int first = marked_block_first_line(&block);
    int last = marked_block_last_line(&block);
    if (marked_block_is_character_block(&block) && block.end.index == 0 && last > first)
    {
        last--; /* the block ends at the start of a line: that line is not included */
    }
    int tab = document_tab_width(document);
    for (int line = first; line <= last; line++)
    {
        const IntList *text = document_line(document, line);
        if (text->length == 0)
        {
            continue;
        }
        int blanks = character_leading_blanks(text->data, text->length);
        int indent = display_width_column_of(text->data, text->length, blanks, tab);
        int target;
        if (direction > 0)
        {
            target = (indent / tab + 1) * tab;
        }
        else
        {
            if (indent == 0)
            {
                continue;
            }
            target = (indent - 1) / tab * tab;
        }
        document_delete_range(document, line, 0, line, blanks, NULL);
        IntList whitespace;
        intlist_init(&whitespace);
        document_whitespace_between(document, 0, target, &whitespace);
        document_insert_at(document, line, 0, whitespace.data, whitespace.length);
        intlist_free(&whitespace);
    }
}

static void change_case_of_range(Document *document, int line, int start, int end, int to_upper)
{
    const IntList *text = document_line(document, line);
    if (end > text->length)
    {
        end = text->length;
    }
    if (start >= end)
    {
        return;
    }
    IntList converted;
    intlist_init(&converted);
    int changed = 0;
    for (int i = start; i < end; i++)
    {
        int c = text->data[i];
        int mapped = to_upper ? unicode_to_upper(c) : unicode_to_lower(c);
        if (mapped != c)
        {
            changed = 1;
        }
        intlist_add(&converted, mapped);
    }
    if (changed)
    {
        document_delete_range(document, line, start, line, end, NULL);
        document_insert_at(document, line, start, converted.data, converted.length);
    }
    intlist_free(&converted);
}

void blocks_change_case(BlockCommands *commands, int to_upper)
{
    if (!command_can_change(commands->editor))
    {
        return;
    }
    EditorWindow *window = command_window(commands->editor);
    Document *document = window->document;
    if (document_mark(document) == NULL)
    {
        change_case_of_range(document, window->cursor_line, 0, editor_window_current_line(window)->length, to_upper);
        return;
    }
    MarkedBlock block = current_block(commands);
    for (int line = marked_block_first_line(&block); line <= marked_block_last_line(&block) && line < document_line_count(document); line++)
    {
        if (block.kind == MARK_LINE)
        {
            change_case_of_range(document, line, 0, document_line(document, line)->length, to_upper);
        }
        else if (block.kind == MARK_COLUMN)
        {
            const IntList *text = document_line(document, line);
            int tab = document_tab_width(document);
            int start = display_width_locate(text->data, text->length, block.first_column, tab).index;
            int end = display_width_locate(text->data, text->length, block.last_column + 1, tab).index;
            change_case_of_range(document, line, start, end, to_upper);
        }
        else
        {
            int start = line == marked_block_first_line(&block) ? block.start.index : 0;
            int end = line == marked_block_last_line(&block) ? block.end.index : document_line(document, line)->length;
            change_case_of_range(document, line, start, end, to_upper);
        }
    }
    document_clear_mark(document);
}
