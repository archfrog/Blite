#include "paragraph_commands.h"

#include <stdbool.h>
#include <stdlib.h>

#include "command_group.h"
#include "documents/document_kind.h"
#include "editing/line_start.h"
#include "editing/marked_block.h"
#include "editing/paragraph_reader.h"
#include "foundation/memory.h"

/* A paragraph and the lines that replace it. */
typedef struct Reformed
{
    Paragraph paragraph;
    LineList lines;
} Reformed;

typedef struct ReformedList
{
    Reformed *data; /* in the order of the text, owned */
    int length;
    int capacity;
} ReformedList;

/*
 * A place in the text that is still right when the lines are broken elsewhere: before or after a character, counted from the start
 * of the paragraph without blanks and prefixes.
 */
typedef struct TextPlace
{
    int paragraph; /* an index into the ReformedList, or -1 */
    int count;     /* the characters before the place */
    bool is_after; /* It belongs to the character before it, not to the one after it. */
    TextPosition position; /* where it was */
} TextPlace;

static void reformed_list_add(ReformedList *self, Paragraph *paragraph, LineList *lines)
{
    if (self->length == self->capacity)
    {
        self->capacity = self->capacity == 0 ? 8 : self->capacity * 2;
        self->data = mem_realloc(self->data, (size_t)self->capacity * sizeof(Reformed));
    }
    self->data[self->length].paragraph = *paragraph;
    self->data[self->length].lines = *lines;
    self->length++;
}

static void reformed_list_free(ReformedList *self)
{
    for (int i = 0; i < self->length; i++)
    {
        paragraph_free(&self->data[i].paragraph);
        linelist_free(&self->data[i].lines);
    }
    free(self->data);
}

/* Finds and fills the paragraphs in first_line..last_line; with `only_line` >= 0, only the paragraph with that line. */
static void read_paragraphs(Document *document, int first_line, int last_line, int only_line, int margin, ReformedList *list)
{
    const RuneList *lines = document_lines(document);
    int count = only_line >= 0 ? document_line_count(document) : last_line + 1;
    ParagraphReader reader;
    paragraph_reader_init(&reader, lines, count, document_tab_width(document), document_kind_is_markdown(document), first_line);
    for (;;)
    {
        Paragraph paragraph;
        paragraph_init(&paragraph);
        bool is_found = paragraph_reader_next(&reader, &paragraph);
        bool is_past = is_found && only_line >= 0 && paragraph.first_line > only_line;
        if (!is_found || is_past)
        {
            paragraph_free(&paragraph);
            return;
        }
        if (only_line >= 0 ? paragraph.last_line < only_line : paragraph.first_line < first_line)
        {
            paragraph_free(&paragraph);
            continue;
        }
        LineList filled;
        linelist_init(&filled);
        paragraph_fill(&paragraph, lines, margin, document_tab_width(document), &filled);
        reformed_list_add(list, &paragraph, &filled);
    }
}

/* Counts the characters of line[start..end) that are not blank. */
static int count_characters(const RuneList *line, int start, int end)
{
    int count = 0;
    for (int i = start; i < end; i++)
    {
        count += !line_start_is_blank(line->data[i]);
    }
    return count;
}

static TextPlace place_of(const Document *document, const ReformedList *list, TextPosition position)
{
    TextPlace place = { -1, 0, false, position };
    for (int i = 0; i < list->length; i++)
    {
        const Paragraph *paragraph = &list->data[i].paragraph;
        if (position.line < paragraph->first_line || position.line > paragraph->last_line)
        {
            continue;
        }
        place.paragraph = i;
        for (int line = paragraph->first_line; line <= position.line; line++)
        {
            const RuneList *text = document_line(document, line);
            int end = line < position.line ? text->length : position.index;
            place.count += count_characters(text, paragraph->text_starts.data[line - paragraph->first_line], end);
        }
        const RuneList *text = document_line(document, position.line);
        int start = paragraph->text_starts.data[position.line - paragraph->first_line];
        place.is_after = place.count > 0 && position.index > start &&
                         (position.index >= text->length || line_start_is_blank(text->data[position.index]));
        return place;
    }
    return place;
}

static TextPosition position_in(const Reformed *reformed, const TextPlace *place)
{
    int count = 0;
    const LineList *lines = &reformed->lines;
    for (int line = 0; line < lines->length; line++)
    {
        const RuneList *text = &lines->data[line];
        int start = line == 0 ? reformed->paragraph.first_prefix.length : reformed->paragraph.rest_prefix.length;
        for (int i = start; i < text->length; i++)
        {
            if (line_start_is_blank(text->data[i]))
            {
                continue;
            }
            if (count == place->count && !place->is_after)
            {
                return text_position(line, i);
            }
            count++;
            if (count == place->count && place->is_after)
            {
                return text_position(line, i + 1);
            }
        }
    }
    return text_position(lines->length - 1, lines->data[lines->length - 1].length);
}

/* Where a place is after all paragraphs are replaced. */
static TextPosition position_of(const ReformedList *list, const TextPlace *place)
{
    int added = 0;
    for (int i = 0; i < list->length; i++)
    {
        const Paragraph *paragraph = &list->data[i].paragraph;
        if (i == place->paragraph)
        {
            TextPosition position = position_in(&list->data[i], place);
            position.line += paragraph->first_line + added;
            return position;
        }
        if (paragraph->first_line > place->position.line)
        {
            break;
        }
        added += list->data[i].lines.length - (paragraph->last_line - paragraph->first_line + 1);
    }
    return text_position(place->position.line + added, place->position.index);
}

/* Replaces the paragraph's lines, only where they differ, so that bookmarks and the cursors of other windows stay near. */
static bool replace_lines(Document *document, const Reformed *reformed)
{
    int first = reformed->paragraph.first_line;
    int old_count = reformed->paragraph.last_line - first + 1;
    const LineList *lines = &reformed->lines;
    bool changed = false;
    for (int i = 0; i < lines->length; i++)
    {
        const RuneList *new_line = &lines->data[i];
        if (i >= old_count)
        {
            RuneList text;
            runelist_init(&text);
            runelist_add(&text, '\n');
            runelist_add_range(&text, new_line->data, new_line->length);
            document_insert_at(document, first + i - 1, document_line(document, first + i - 1)->length, text.data, text.length);
            runelist_free(&text);
            changed = true;
        }
        else if (!runelist_equals(document_line(document, first + i), new_line))
        {
            document_delete_range(document, first + i, 0, first + i, document_line(document, first + i)->length, NULL);
            document_insert_at(document, first + i, 0, new_line->data, new_line->length);
            changed = true;
        }
    }
    if (lines->length < old_count)
    {
        int last = first + lines->length - 1;
        document_delete_range(document, last, document_line(document, last)->length, first + old_count - 1,
                              document_line(document, first + old_count - 1)->length, NULL);
        changed = true;
    }
    return changed;
}

/* The last line for a command that works on whole lines: not one that a block of characters only ends at the start of. */
static int last_line_of(const MarkedBlock *block)
{
    int last = marked_block_last_line(block);
    bool is_at_start = marked_block_is_character_block(block) && block->end.index == 0;
    return is_at_start && last > marked_block_first_line(block) ? last - 1 : last;
}

/* The mark and the cursor before the paragraphs are replaced, to put them back at the same text. */
typedef struct KeptView
{
    bool has_mark;
    Mark mark;
    TextPlace anchor;
    TextPlace locked_start;
    TextPlace locked_end;
    CursorPosition cursor_position;
    TextPlace cursor;
    bool is_cursor_below_end;
} KeptView;

static KeptView keep_view(const EditorWindow *window, const ReformedList *list)
{
    static const KeptView empty;
    KeptView view = empty;
    Document *document = window->document;
    const Mark *mark = document_mark(document);
    view.cursor_position = editor_window_cursor(window);
    view.is_cursor_below_end = editor_window_is_below_end(window);
    view.cursor = place_of(document, list, editor_window_cursor_in_text(window));
    view.has_mark = mark != NULL;
    if (mark != NULL)
    {
        view.mark = *mark;
        view.anchor = place_of(document, list, text_position(mark->line, document_index_at(document, mark->line, mark->column)));
        view.locked_start = place_of(document, list, mark->locked_start);
        view.locked_end = place_of(document, list, mark->locked_end);
    }
    return view;
}

/* Puts back the mark and the cursor. `added` is the number of lines the text has more than before (or fewer, if negative). */
static void restore_view(EditorWindow *window, const ReformedList *list, const KeptView *view, int added)
{
    Document *document = window->document;
    TextPosition cursor = position_of(list, &view->cursor);
    bool has_whole_lines = view->has_mark && (view->mark.kind == MARK_LINE || view->mark.kind == MARK_COLUMN);
    bool is_moved = view->cursor.paragraph >= 0 && !(has_whole_lines && !view->mark.is_locked);
    if (view->has_mark)
    {
        document_set_mark(document, view->mark.kind, view->mark.line, view->mark.column);
        Mark *mark = document_mark(document);
        *mark = view->mark;
        TextPosition anchor = position_of(list, &view->anchor);
        if (!has_whole_lines)
        {
            mark->line = anchor.line;
            mark->column = view->anchor.paragraph >= 0 ? document_column_of(document, anchor.line, anchor.index) : mark->column;
            mark->locked_start = position_of(list, &view->locked_start);
            mark->locked_end = position_of(list, &view->locked_end);
        }
        else
        {
            /* The lines of the block: only its lower end moves. */
            mark->locked_end.line += added;
            if (mark->line > view->cursor_position.line)
            {
                mark->line += added;
            }
        }
    }
    if (is_moved)
    {
        editor_window_move_to(window, cursor);
        return;
    }
    CursorPosition position = view->cursor_position;
    if (has_whole_lines && !view->mark.is_locked)
    {
        position.line += position.line >= view->mark.line ? added : 0;
    }
    else
    {
        position.line = view->is_cursor_below_end ? position.line + added : cursor.line;
    }
    editor_window_move_cursor(window, position);
}

static void show_result(StatusBar *status, int paragraphs, int margin)
{
    StringBuilder message;
    sb_init(&message);
    if (paragraphs == 0)
    {
        sb_append_format(&message, "Nothing to reformat at %d column%s.", margin, margin == 1 ? "" : "s");
    }
    else
    {
        sb_append_format(&message, "Reformatted %d paragraph%s to %d column%s.", paragraphs, paragraphs == 1 ? "" : "s", margin,
                         margin == 1 ? "" : "s");
    }
    status_bar_show(status, sb_text(&message));
    sb_free(&message);
}

/* Replaces the paragraphs of the list with their new lines, keeping the mark and the cursor; returns how many changed. */
static int replace_paragraphs(EditorWindow *window, const ReformedList *list)
{
    Document *document = window->document;
    KeptView view = keep_view(window, list);
    int old_line_count = document_line_count(document);
    int changed = 0;
    for (int i = list->length - 1; i >= 0; i--)
    {
        changed += replace_lines(document, &list->data[i]); /* From the last one, so that the line numbers stay right. */
    }
    if (changed > 0)
    {
        restore_view(window, list, &view, document_line_count(document) - old_line_count);
    }
    return changed;
}

int paragraphs_margin(const Editor *editor)
{
    int ruler = editor->settings->ruler_column;
    return ruler > 1 ? ruler - 1 : PARAGRAPHS_DEFAULT_MARGIN;
}

void paragraphs_reform(Editor *editor, int margin)
{
    if (!command_can_change(editor))
    {
        return;
    }
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    ReformedList list = { NULL, 0, 0 };
    MarkedBlock block;
    if (marked_block_of(window, &block))
    {
        if (!block.is_below_end) /* A block below the end of the document has no paragraphs. */
        {
            read_paragraphs(document, marked_block_first_line(&block), last_line_of(&block), -1, margin, &list);
        }
    }
    else if (!editor_window_is_below_end(window))
    {
        read_paragraphs(document, 0, 0, window->cursor_line, margin, &list);
    }
    if (list.length == 0)
    {
        status_bar_show(&editor->status, "There is no paragraph here to reformat.");
        return;
    }
    show_result(&editor->status, replace_paragraphs(window, &list), margin);
    reformed_list_free(&list);
}

void paragraphs_wrap(Editor *editor)
{
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    if (!document_wraps(document) || document_is_read_only(document) || editor_window_is_below_end(window))
    {
        return;
    }
    int margin = document_wrap_margin(document) > 0 ? document_wrap_margin(document) : paragraphs_margin(editor);
    int line = window->cursor_line;
    const RuneList *text = document_line(document, line);
    int end = text->length;
    while (end > 0 && line_start_is_blank(text->data[end - 1]))
    {
        end--;
    }
    if (document_column_of(document, line, end) <= margin)
    {
        return;
    }
    ReformedList list = { NULL, 0, 0 };
    read_paragraphs(document, 0, 0, line, margin, &list);
    replace_paragraphs(window, &list);
    reformed_list_free(&list);
}
