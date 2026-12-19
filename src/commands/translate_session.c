#include "translate_session.h"

#include <stdio.h>
#include <stdlib.h>

#include "characters/display_width.h"
#include "dialogs/prompter.h"
#include "editing/marked_block.h"
#include "searching/replacement_builder.h"

typedef struct TranslateSession
{
    Editor *editor;
    const CompiledPattern *pattern;
    const SearchSettings *options;
    int backward;
    EditorWindow *window;
    Document *document;
    CursorPosition original_cursor;
    TextPosition position;
    int has_bounds;
    SearchBounds bounds;
    int has_columns;     /* a column block is translated: `bounds` is the part of it on one line at a time */
    MarkedBlock columns;
    int line;            /* the line that `bounds` is on */
    int lines_below;     /* the lines of the document below it when its turn came: a replacement may add lines above them */
    int lines_left;      /* the lines of the block still to come */
    int replace_all;
    int return_to_start;
    int found_any;
    int changes;
    int has_cursor_after_last_change;
    TextPosition cursor_after_last_change;
} TranslateSession;

/* Limits the search to the characters of a line that are wholly inside the column block (none, if the line is too short). */
static void limit_to_columns(TranslateSession *self, int line)
{
    Document *document = self->document;
    const IntList *text = document_line(document, line);
    ColumnLocation first = document_locate(document, line, self->columns.first_column);
    int start = first.offset > 0 ? first.index + 1 : first.index;
    int end = document_locate(document, line, self->columns.last_column + 1).index;
    start = start < text->length ? start : text->length;
    end = end < text->length ? end : text->length;
    while (end > start && end < text->length && text->data[end] != '\t' && display_width_of(text->data[end]) == 0)
    {
        end++; /* keep combining marks with their character */
    }
    end = end > start ? end : start;
    JoinedText *joined = document_searcher_text_of(self->editor->searcher, document);
    self->bounds.start = joined_text_offset_of(joined, text_position(line, start));
    self->bounds.end = joined_text_offset_of(joined, text_position(line, end));
    self->position = text_position(line, self->backward ? end : start);
    self->line = line;
    self->lines_below = document_line_count(document) - 1 - line;
}

/* Goes on to the next line of a column block; returns 0 if there are no more. */
static int next_line_of_columns(TranslateSession *self)
{
    if (!self->has_columns || self->lines_left == 0)
    {
        return 0;
    }
    self->lines_left--;
    limit_to_columns(self, self->backward ? self->line - 1 : document_line_count(self->document) - self->lines_below);
    return 1;
}

static SearchMatch *find_next(TranslateSession *self)
{
    DocumentSearcher *searcher = self->editor->searcher;
    for (;;)
    {
        SearchMatch *match = document_searcher_find(searcher, self->document, self->pattern, self->position, self->backward,
                                                    self->has_bounds ? &self->bounds : NULL);
        if (match != NULL || document_searcher_timed_out(searcher) || !next_line_of_columns(self))
        {
            return match;
        }
    }
}

static void limit_to_marked_block(TranslateSession *self)
{
    MarkedBlock block;
    if (!marked_block_of(self->window, &block))
    {
        return;
    }
    self->has_bounds = 1;
    if (block.kind == MARK_COLUMN)
    {
        int first = marked_block_first_line(&block);
        int last = marked_block_last_line(&block);
        self->has_columns = 1;
        self->columns = block;
        self->lines_left = last - first;
        limit_to_columns(self, self->backward ? last : first);
        document_clear_mark(self->document);
        return;
    }
    TextPosition start = block.start;
    TextPosition end = block.end;
    if (!marked_block_is_character_block(&block))
    {
        start = text_position(marked_block_first_line(&block), 0);
        end = text_position(marked_block_last_line(&block), document_line(self->document, marked_block_last_line(&block))->length);
    }
    JoinedText *joined = document_searcher_text_of(self->editor->searcher, self->document);
    self->bounds.start = joined_text_offset_of(joined, start);
    self->bounds.end = joined_text_offset_of(joined, end);
    self->position = self->backward ? end : start;
    document_clear_mark(self->document);
}

static int ask(TranslateSession *self, const SearchMatch *match)
{
    editor_set_highlight(self->editor, self->document, match->start, match->end);
    int answer = prompter_ask_letter(self->editor->prompter, "Change [Yes|No|Global|One]? ", "yngo");
    editor_clear_highlight(self->editor);
    return answer;
}

static int skip_match(TranslateSession *self, const SearchMatch *match)
{
    if (self->backward)
    {
        self->position = match->start;
        return 1;
    }
    self->position = text_position(match->start.line, match->start.index + 1);
    if (match->start.index >= document_line(self->document, match->start.line)->length)
    {
        self->position = text_position(match->start.line + 1, 0);
        if (self->position.line >= document_line_count(self->document))
        {
            return 0;
        }
    }
    return 1;
}

static int replace(TranslateSession *self, const SearchMatch *match)
{
    IntList replacement;
    intlist_init(&replacement);
    int cursor_index;
    replacement_build(self->options->replacement, self->pattern, match, self->options->regular_expressions,
                      &replacement, &cursor_index);
    int old_length = 0;
    if (self->has_bounds)
    {
        JoinedText *joined = document_searcher_text_of(self->editor->searcher, self->document);
        old_length = joined_text_offset_of(joined, match->end) - joined_text_offset_of(joined, match->start);
    }
    document_delete(self->document, match->start, match->end, NULL);
    document_insert(self->document, match->start, replacement.data, replacement.length);
    self->changes++;
    if (self->has_bounds)
    {
        self->bounds.end += replacement.length - old_length;
    }
    TextPosition end = text_position_after_insertion(match->start, replacement.data, replacement.length);
    self->has_cursor_after_last_change = 1;
    if (cursor_index >= 0)
    {
        self->cursor_after_last_change = text_position_after_insertion(match->start, replacement.data, cursor_index);
    }
    else
    {
        self->cursor_after_last_change = end;
    }
    int replacement_empty = replacement.length == 0;
    intlist_free(&replacement);
    if (self->backward)
    {
        self->position = match->start;
        return 1;
    }
    self->position = end;
    if (search_match_is_empty(match) && replacement_empty)
    {
        /* An empty match replaced by nothing: step past it. */
        self->position = text_position(self->position.line, self->position.index + 1);
        if (self->position.index > document_line(self->document, self->position.line)->length)
        {
            self->position = text_position(self->position.line + 1, 0);
            if (self->position.line >= document_line_count(self->document))
            {
                return 0;
            }
        }
    }
    return 1;
}

static void finish(TranslateSession *self)
{
    Editor *editor = self->editor;
    if (!self->found_any)
    {
        editor_window_move_cursor(self->window, self->original_cursor);
        if (!status_bar_has_message(&editor->status))
        {
            status_bar_show_error(&editor->status, document_searcher_timed_out(editor->searcher) ? "Search took too long." : "Pattern not found.");
        }
        return;
    }
    if (self->return_to_start || !self->has_cursor_after_last_change)
    {
        editor_window_move_cursor(self->window, self->original_cursor);
        editor_window_clamp_to_document(self->window);
    }
    else
    {
        editor_window_move_to(self->window, self->cursor_after_last_change);
    }
    char message[96];
    snprintf(message, sizeof(message), "Translation complete, %d occurrence%s changed.", self->changes,
             self->changes == 1 ? "" : "s");
    status_bar_show(&editor->status, message);
}

void translate_session_run(Editor *editor, const CompiledPattern *pattern, const SearchSettings *options, int backward)
{
    TranslateSession session;
    session.editor = editor;
    session.pattern = pattern;
    session.options = options;
    session.backward = backward;
    session.window = editor_current_window(editor);
    session.document = session.window->document;
    session.original_cursor = editor_window_cursor(session.window);
    session.position = text_position(session.window->cursor_line, editor_window_cursor_index(session.window));
    session.has_bounds = 0;
    session.has_columns = 0;
    session.line = 0;
    session.lines_below = 0;
    session.lines_left = 0;
    session.replace_all = 0;
    session.return_to_start = 0;
    session.found_any = 0;
    session.changes = 0;
    session.has_cursor_after_last_change = 0;
    limit_to_marked_block(&session);
    for (;;)
    {
        SearchMatch *match = find_next(&session);
        if (match == NULL)
        {
            break;
        }
        session.found_any = 1;
        editor_window_move_to(session.window, match->cursor);
        int answer = session.replace_all ? 'y' : ask(&session, match);
        int keep_going = 1;
        if (answer == 0)
        {
            session.return_to_start = 1;
            keep_going = 0;
        }
        else if (answer == 'n')
        {
            keep_going = skip_match(&session, match);
        }
        else
        {
            if (answer == 'g')
            {
                session.replace_all = 1;
            }
            keep_going = replace(&session, match);
            if (keep_going && answer == 'o')
            {
                session.return_to_start = 1;
                keep_going = 0;
            }
        }
        search_match_free(match);
        if (!keep_going)
        {
            break;
        }
    }
    finish(&session);
}
