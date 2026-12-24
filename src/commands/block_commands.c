#include "block_commands.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "characters/unicode.h"
#include "command_group.h"
#include "editing/marked_block.h"
#include "editing_commands.h"
#include "foundation/memory.h"
#include "foundation/rune.h"

BlockCommands *block_commands_new(Editor *editor)
{
    BlockCommands *self = mem_zalloc(sizeof(BlockCommands));
    self->editor = editor;
    return self;
}

void block_commands_free(BlockCommands *self)
{
    free(self);
}

void block_commands_register(BlockCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "M-m", blocks_mark_inclusive, self);
    keymap_bind(keymap, "M-a", blocks_mark_non_inclusive, self);
    keymap_bind(keymap, "M-c", blocks_mark_columns, self);
    keymap_bind(keymap, "M-l", blocks_mark_lines, self);
    keymap_bind(keymap, "Esc", blocks_remove_mark, self);
    keymap_bind(keymap, "Pad+", blocks_copy, self);
    keymap_bind(keymap, "C-Ins", blocks_copy, self);
    keymap_bind(keymap, "Pad-", blocks_cut, self);
    keymap_bind(keymap, "S-Del", blocks_cut, self);
    keymap_bind(keymap, "Ins", blocks_paste, self);
    keymap_bind(keymap, "S-Ins", blocks_paste, self);
}

static void toggle_mark(BlockCommands *self, MarkKind kind, const char *message)
{
    Editor *editor = self->editor;
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    Mark *mark = document_mark(document);
    if (mark == NULL || (mark->is_locked && mark->kind != kind))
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

void blocks_remove_mark(void *context)
{
    Editor *editor = ((BlockCommands *)context)->editor;
    Document *document = command_document(editor);
    if (document_mark(document) != NULL)
    {
        document_clear_mark(document);
        status_bar_show(&editor->status, "Mark removed.");
    }
}

static MarkedBlock current_block(BlockCommands *self)
{
    MarkedBlock block;
    marked_block_of(command_window(self->editor), &block);
    return block;
}

/* The part of a line that covers display columns first..last, padded with spaces to the full width. */
static void column_slice(const RuneList *line, int first, int last, int tab_width, LineList *lines)
{
    RuneList slice;
    runelist_init(&slice);
    int column = 0;
    for (int i = 0; i < line->length; i++)
    {
        rune character = line->data[i];
        int width = display_width_at(character, column, tab_width);
        if (width == 0)
        {
            if (column - 1 >= first && column - 1 <= last && slice.length > 0)
            {
                runelist_add(&slice, character);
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
                runelist_add(&slice, ' ');
            }
            else if (k == 0)
            {
                runelist_add(&slice, character);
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
        runelist_add(&slice, ' ');
    }
    linelist_add_moved(lines, &slice);
}

static Scrap *scrap_of_current_line(BlockCommands *self)
{
    const RuneList *line = editor_window_current_line(command_window(self->editor));
    LineList lines;
    linelist_init(&lines);
    linelist_add(&lines, line->data, line->length);
    return scrap_of_lines(&lines);
}

/* The text of a line or column block's lines, with an empty line for each of its lines below the end of the document. */
static Scrap *scrap_of(BlockCommands *self, const MarkedBlock *block)
{
    Document *document = command_document(self->editor);
    LineList lines;
    linelist_init(&lines);
    if (block->kind == MARK_LINE || block->kind == MARK_COLUMN)
    {
        int count = marked_block_line_count(block);
        int first = block->is_below_end ? block->first_line_below_end : marked_block_first_line(block);
        for (int line = first; line < first + count; line++)
        {
            /* document_line gives an empty line below the end. */
            const RuneList *text = document_line(document, line);
            if (block->kind == MARK_LINE)
            {
                linelist_add(&lines, text->data, text->length);
            }
            else
            {
                column_slice(text, block->first_column, block->last_column, document_tab_width(document), &lines);
            }
        }
        if (block->kind == MARK_LINE)
        {
            return scrap_of_lines(&lines);
        }
        return scrap_of_columns(&lines, block->last_column - block->first_column + 1);
    }
    RuneList text;
    runelist_init(&text);
    document_text_between(document, block->start, block->end, &text);
    Scrap *scrap = scrap_of_characters(block->kind, text.data, text.length);
    runelist_free(&text);
    return scrap;
}

void blocks_copy(void *context)
{
    BlockCommands *self = context;
    Editor *editor = self->editor;
    Document *document = command_document(editor);
    if (document_mark(document) == NULL)
    {
        editor_set_scrap(editor, scrap_of_current_line(self));
        status_bar_show(&editor->status, "Line copied to scrap.");
        return;
    }
    MarkedBlock block = current_block(self);
    editor_set_scrap(editor, scrap_of(self, &block));
    document_clear_mark(document);
    status_bar_show(&editor->status, "Block copied to scrap.");
}

void blocks_cut(void *context)
{
    if (!command_can_change(((BlockCommands *)context)->editor))
    {
        return;
    }
    BlockCommands *self = context;
    Editor *editor = self->editor;
    Document *document = command_document(editor);
    if (document_mark(document) == NULL)
    {
        editor_set_scrap(editor, scrap_of_current_line(self));
        editing_delete_line(editor->editing);
        status_bar_show(&editor->status, "Line deleted to scrap.");
        return;
    }
    MarkedBlock block = current_block(self);
    editor_set_scrap(editor, scrap_of(self, &block));
    blocks_delete_block(self);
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
    const RuneList *text = document_line(document, line);
    int start = document_index_at(document, line, first);
    int end = document_index_at(document, line, last + 1);
    while (end < text->length && text->data[end] != '\t' && display_width_of(text->data[end]) == 0)
    {
        end++; /* Keep combining marks with their character. */
    }
    if (start < end)
    {
        document_delete_range(document, line, start, line, end, NULL);
    }
}

void blocks_delete_block(BlockCommands *self)
{
    EditorWindow *window = command_window(self->editor);
    Document *document = window->document;
    if (document_mark(document) == NULL)
    {
        return;
    }
    MarkedBlock block = current_block(self);
    if (block.is_below_end)
    {
        document_clear_mark(document); /* Its lines are below the end of the document: there is no text to delete. */
        return;
    }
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
    RuneList text;
    runelist_init(&text);
    for (int i = 0; i < scrap->lines.length; i++)
    {
        runelist_add_range(&text, scrap->lines.data[i].data, scrap->lines.data[i].length);
        runelist_add(&text, '\n');
    }
    document_insert_at(window->document, window->cursor_line, 0, text.data, text.length);
    runelist_free(&text);
    window->cursor_line += scrap->lines.length;
}

static void paste_columns(Editor *editor, const Scrap *scrap)
{
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    int column = window->cursor_column;
    for (int k = 0; k < scrap->lines.length; k++)
    {
        int line = window->cursor_line + k; /* Below the end, inserting adds the lines up to it (see document_line). */
        const RuneList *piece = &scrap->lines.data[k];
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
    /*
     * As in BRIEF, the cursor goes below the pasted text, so that pasting again (or Ctrl+R) continues down the same column; below
     * the end of the document too, where that line is there for the cursor without being added.
     */
    window->cursor_line = clamp(window->cursor_line + scrap->lines.length, 0, editor_window_last_cursor_line(window));
}

void blocks_paste(void *context)
{
    if (!command_can_change(((BlockCommands *)context)->editor))
    {
        return;
    }
    BlockCommands *self = context;
    Editor *editor = self->editor;
    editor_refresh_scrap(editor);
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

void blocks_lines_of_block(BlockCommands *self, BlockLines *block)
{
    MarkedBlock marked = current_block(self);
    Scrap *scrap = scrap_of(self, &marked);
    linelist_init(&block->lines);
    block->first_line = marked.is_below_end ? marked.first_line_below_end : marked_block_first_line(&marked);
    if (!scrap_is_character_scrap(scrap))
    {
        linelist_copy(&block->lines, &scrap->lines);
        block->ends_with_line_ending = true;
        scrap_free(scrap);
        return;
    }
    linelist_split(&block->lines, scrap->text.data, scrap->text.length);
    scrap_free(scrap);
    if (block->lines.length > 1 && block->lines.data[block->lines.length - 1].length == 0)
    {
        runelist_free(&block->lines.data[block->lines.length - 1]);
        block->lines.length--;
        block->ends_with_line_ending = true;
        return;
    }
    block->ends_with_line_ending = false;
}

/* The last line for commands that work on whole lines. */
static int last_whole_line(const MarkedBlock *block)
{
    int last = marked_block_last_line(block);
    if (marked_block_is_character_block(block) && block->end.index == 0 && last > marked_block_first_line(block))
    {
        last--; /* The block ends at the start of a line: that line is not included. */
    }
    return last;
}

void blocks_indent_block(BlockCommands *self, int direction)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    Document *document = command_document(self->editor);
    MarkedBlock block = current_block(self);
    if (block.is_below_end)
    {
        return;
    }
    int first = marked_block_first_line(&block);
    int last = last_whole_line(&block);
    int tab = document_tab_width(document);
    for (int line = first; line <= last; line++)
    {
        const RuneList *text = document_line(document, line);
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
        RuneList whitespace;
        runelist_init(&whitespace);
        document_whitespace_between(document, 0, target, &whitespace);
        document_insert_at(document, line, 0, whitespace.data, whitespace.length);
        runelist_free(&whitespace);
    }
}

bool blocks_is_column_block(const BlockCommands *self)
{
    const Mark *mark = document_mark(command_document(self->editor));
    return mark != NULL && mark->kind == MARK_COLUMN;
}

void blocks_insert_space_in_columns(BlockCommands *self)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    EditorWindow *window = command_window(self->editor);
    Document *document = window->document;
    MarkedBlock block = current_block(self);
    if (block.is_below_end)
    {
        return;
    }
    int first = marked_block_first_line(&block);
    int last = marked_block_last_line(&block);
    bool changed = false;
    for (int line = first; line <= last; line++)
    {
        if (block.first_column < document_line_width(document, line))
        {
            rune space = ' ';
            int index = document_prepare_insert(document, line, block.first_column);
            document_insert_at(document, line, index, &space, 1);
            changed = true;
        }
    }
    if (!changed)
    {
        return;
    }
    document_move_mark_columns(document, 1);
    if (window->cursor_line >= first && window->cursor_line <= last && window->cursor_column >= block.first_column)
    {
        window->cursor_column++;
    }
}

/* The lines to sort, and the columns to sort them by. */
typedef struct SortRange
{
    int first_line;
    int last_line;
    bool has_columns;
    int first_column;
    int last_column;
} SortRange;

static SortRange sort_range_of(BlockCommands *self)
{
    Document *document = command_document(self->editor);
    SortRange range = { 0, document_line_count(document) - 1, false, 0, 0 };
    if (document_mark(document) == NULL)
    {
        while (range.last_line > 0 && document_line(document, range.last_line)->length == 0)
        {
            range.last_line--; /* Empty lines at the end of the file stay there, instead of coming first. */
        }
        return range;
    }
    MarkedBlock block = current_block(self);
    range.first_line = marked_block_first_line(&block);
    range.last_line = block.is_below_end ? range.first_line - 1 : last_whole_line(&block); /* nothing to sort below the end */
    range.has_columns = block.kind == MARK_COLUMN;
    range.first_column = block.first_column;
    range.last_column = block.last_column;
    return range;
}

static void add_line_to_sort(LineSorter *sorter, const Document *document, int line, const SortRange *range)
{
    const RuneList *text = document_line(document, line);
    if (!range->has_columns)
    {
        line_sorter_add(sorter, text, 0, text->length);
        return;
    }
    int start = document_locate(document, line, range->first_column).index;
    int end = document_locate(document, line, range->last_column).index;
    start = start < text->length ? start : text->length;
    end = end < text->length ? display_width_cluster_end(text->data, text->length, end) : text->length;
    line_sorter_add(sorter, text, start, end);
}

void blocks_sort(BlockCommands *self, SortOrder order)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    EditorWindow *window = command_window(self->editor);
    Document *document = window->document;
    StatusBar *status = &self->editor->status;
    SortRange range = sort_range_of(self);
    int count = range.last_line - range.first_line + 1;
    if (count < 2)
    {
        status_bar_show(status, "Nothing to sort.");
        return;
    }
    LineSorter sorter;
    line_sorter_init(&sorter, order);
    for (int line = range.first_line; line <= range.last_line; line++)
    {
        add_line_to_sort(&sorter, document, line, &range);
    }
    line_sorter_sort(&sorter);
    bool changed = false;
    for (int i = 0; i < sorter.length; i++)
    {
        int line = range.first_line + i;
        const RuneList *old = document_line(document, line);
        const RuneList *new = &sorter.lines[i].text;
        if (sorter.lines[i].position != i && !runelist_equals(old, new))
        {
            /* Line by line, so that bookmarks, the mark and the cursors of other windows are not moved. */
            document_delete_range(document, line, 0, line, old->length, NULL);
            document_insert_at(document, line, 0, new->data, new->length);
            changed = true;
        }
    }
    StringBuilder message;
    sb_init(&message);
    if (changed)
    {
        sb_append_format(&message, "Sorted %d lines%s.", count,
                         sorter.has_non_ascii_keys ? " (by Unicode, as some characters are not ASCII)" : "");
    }
    else
    {
        sb_append(&message, "The lines are already sorted.");
    }
    status_bar_show(status, sb_text(&message));
    sb_free(&message);
    line_sorter_free(&sorter);
}

static void change_case_of_range(Document *document, int line, int start, int end, int to_upper)
{
    const RuneList *text = document_line(document, line);
    if (end > text->length)
    {
        end = text->length;
    }
    if (start >= end)
    {
        return;
    }
    RuneList converted;
    runelist_init(&converted);
    bool changed = false;
    for (int i = start; i < end; i++)
    {
        rune c = text->data[i];
        rune mapped = to_upper ? unicode_to_upper(c) : unicode_to_lower(c);
        if (mapped != c)
        {
            changed = true;
        }
        runelist_add(&converted, mapped);
    }
    if (changed)
    {
        document_delete_range(document, line, start, line, end, NULL);
        document_insert_at(document, line, start, converted.data, converted.length);
    }
    runelist_free(&converted);
}

void blocks_change_case(BlockCommands *self, int to_upper)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    EditorWindow *window = command_window(self->editor);
    Document *document = window->document;
    if (document_mark(document) == NULL)
    {
        change_case_of_range(document, window->cursor_line, 0, editor_window_current_line(window)->length, to_upper);
        return;
    }
    MarkedBlock block = current_block(self);
    if (block.is_below_end)
    {
        return;
    }
    for (int line = marked_block_first_line(&block); line <= marked_block_last_line(&block) && line < document_line_count(document); line++)
    {
        if (block.kind == MARK_LINE)
        {
            change_case_of_range(document, line, 0, document_line(document, line)->length, to_upper);
        }
        else if (block.kind == MARK_COLUMN)
        {
            const RuneList *text = document_line(document, line);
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
