#include "translate_session.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "dialogs/prompter.h"
#include "editing/marked_block.h"
#include "foundation/rune.h"
#include "searching/replacement_builder.h"
#include "searching/search_bounds.h"

typedef struct TranslateSession
{
    Editor *editor;
    const CompiledPattern *pattern;
    const SearchSettings *options;
    bool backward;
    EditorWindow *window;
    Document *document;
    CursorPosition original_cursor;
    TextPosition position;
    bool has_bounds;
    SearchBounds bounds;
    MarkedBlock block;
    int line;        /* Column blocks are translated a line at a time: the line that `bounds` is on. */
    int lines_below; /* The lines of the document below it when its turn came: a replacement may add lines above them. */
    int lines_left;  /* the lines of the block still to come */
    bool replace_all;
    bool return_to_start;
    bool found_any;
    int changes;
    bool has_cursor_after_last_change;
    TextPosition cursor_after_last_change;
} TranslateSession;

/* Limits the search to the marked block, or to the part of a column block on `line`. */
static void limit_to_block(TranslateSession *self, int line)
{
    const JoinedText *joined = document_searcher_text_of(self->editor->searcher, self->document);
    self->bounds = search_bounds_of_block(&self->block, self->document, joined, line);
    self->position = joined_text_position_at(joined, self->backward ? self->bounds.end : self->bounds.start);
    self->line = line;
    self->lines_below = document_line_count(self->document) - 1 - line;
}

/* Goes on to the next line of a column block; returns false if there are no more. */
static bool next_line_of_columns(TranslateSession *self)
{
    if (self->lines_left == 0)
    {
        return false;
    }
    self->lines_left--;
    limit_to_block(self, self->backward ? self->line - 1 : document_line_count(self->document) - self->lines_below);
    return true;
}

static SearchMatch *find_next(TranslateSession *self)
{
    if (self->has_bounds && self->block.is_below_end)
    {
        return NULL; /* The block is below the end of the document: there is no text in it. */
    }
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
    if (!marked_block_of(self->window, &self->block))
    {
        return;
    }
    marked_block_lock(self->window);
    self->has_bounds = true;
    int first = marked_block_first_line(&self->block);
    int last = marked_block_last_line(&self->block);
    if (self->block.kind == MARK_COLUMN)
    {
        self->lines_left = last - first;
    }
    limit_to_block(self, self->backward ? last : first);
}

static rune ask(TranslateSession *self, const SearchMatch *match)
{
    editor_set_highlight(self->editor, self->document, match->start, match->end);
    rune answer = prompter_ask_letter(self->editor->prompter, "Change [Yes|No|Global|One]? ", "yngo");
    editor_clear_highlight(self->editor);
    return answer;
}

static bool skip_match(TranslateSession *self, const SearchMatch *match)
{
    if (self->backward)
    {
        self->position = match->start;
        return true;
    }
    self->position = text_position(match->start.line, match->start.index + 1);
    if (match->start.index >= document_line(self->document, match->start.line)->length)
    {
        self->position = text_position(match->start.line + 1, 0);
        if (self->position.line >= document_line_count(self->document))
        {
            return false;
        }
    }
    return true;
}

static bool replace(TranslateSession *self, const SearchMatch *match)
{
    RuneList replacement;
    runelist_init(&replacement);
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
    self->has_cursor_after_last_change = true;
    if (cursor_index >= 0)
    {
        self->cursor_after_last_change = text_position_after_insertion(match->start, replacement.data, cursor_index);
    }
    else
    {
        self->cursor_after_last_change = end;
    }
    bool replacement_empty = replacement.length == 0;
    runelist_free(&replacement);
    if (self->backward)
    {
        self->position = match->start;
        return true;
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
                return false;
            }
        }
    }
    return true;
}

static void finish(TranslateSession *self)
{
    Editor *editor = self->editor;
    if (!self->found_any)
    {
        editor_window_move_cursor(self->window, self->original_cursor);
        if (!status_bar_has_message(&editor->status))
        {
            const char *not_found = self->has_bounds ? "Pattern not found in the block." : "Pattern not found.";
            status_bar_show_error(&editor->status,
                                  document_searcher_timed_out(editor->searcher) ? "Search took too long." : not_found);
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

void translate_session_run(Editor *editor, const CompiledPattern *pattern, const SearchSettings *options, bool backward)
{
    TranslateSession session;
    session.editor = editor;
    session.pattern = pattern;
    session.options = options;
    session.backward = backward;
    session.window = editor_current_window(editor);
    session.document = session.window->document;
    session.original_cursor = editor_window_cursor(session.window);
    session.position = editor_window_cursor_in_text(session.window);
    session.has_bounds = false;
    session.line = 0;
    session.lines_below = 0;
    session.lines_left = 0;
    session.replace_all = false;
    session.return_to_start = false;
    session.found_any = false;
    session.changes = 0;
    session.has_cursor_after_last_change = false;
    limit_to_marked_block(&session);
    for (;;)
    {
        SearchMatch *match = find_next(&session);
        if (match == NULL)
        {
            break;
        }
        session.found_any = true;
        editor_window_move_to(session.window, match->cursor);
        int answer = session.replace_all ? 'y' : ask(&session, match);
        bool keep_going = true;
        if (answer == 0)
        {
            session.return_to_start = true;
            keep_going = false;
        }
        else if (answer == 'n')
        {
            keep_going = skip_match(&session, match);
        }
        else
        {
            if (answer == 'g')
            {
                session.replace_all = true;
            }
            keep_going = replace(&session, match);
            if (keep_going && answer == 'o')
            {
                session.return_to_start = true;
                keep_going = false;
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
