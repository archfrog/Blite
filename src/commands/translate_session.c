#include "translate_session.h"

#include <stdio.h>
#include <stdlib.h>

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
    int replace_all;
    int return_to_start;
    int found_any;
    int changes;
    int has_cursor_after_last_change;
    TextPosition cursor_after_last_change;
} TranslateSession;

static void limit_to_marked_block(TranslateSession *session)
{
    MarkedBlock block;
    if (!marked_block_of(session->window, &block))
    {
        return;
    }
    TextPosition start = block.start;
    TextPosition end = block.end;
    if (!marked_block_is_character_block(&block))
    {
        start = text_position(marked_block_first_line(&block), 0);
        end = text_position(marked_block_last_line(&block), document_line(session->document, marked_block_last_line(&block))->length);
    }
    JoinedText *joined = document_searcher_text_of(session->editor->searcher, session->document);
    session->has_bounds = 1;
    session->bounds.start = joined_text_offset_of(joined, start);
    session->bounds.end = joined_text_offset_of(joined, end);
    session->position = session->backward ? end : start;
    document_clear_mark(session->document);
}

static int ask(TranslateSession *session, const SearchMatch *match)
{
    editor_set_highlight(session->editor, session->document, match->start, match->end);
    int answer = prompter_ask_letter(session->editor->prompter, "Change [Yes|No|Global|One]? ", "yngo");
    editor_clear_highlight(session->editor);
    return answer;
}

static int skip_match(TranslateSession *session, const SearchMatch *match)
{
    if (session->backward)
    {
        session->position = match->start;
        return 1;
    }
    session->position = text_position(match->start.line, match->start.index + 1);
    if (match->start.index >= document_line(session->document, match->start.line)->length)
    {
        session->position = text_position(match->start.line + 1, 0);
        if (session->position.line >= document_line_count(session->document))
        {
            return 0;
        }
    }
    return 1;
}

static int replace(TranslateSession *session, const SearchMatch *match)
{
    IntList replacement;
    intlist_init(&replacement);
    int cursor_index;
    replacement_build(session->options->replacement, session->pattern, match, session->options->regular_expressions,
                      &replacement, &cursor_index);
    int old_length = 0;
    if (session->has_bounds)
    {
        JoinedText *joined = document_searcher_text_of(session->editor->searcher, session->document);
        old_length = joined_text_offset_of(joined, match->end) - joined_text_offset_of(joined, match->start);
    }
    document_delete(session->document, match->start, match->end, NULL);
    document_insert(session->document, match->start, replacement.data, replacement.length);
    session->changes++;
    if (session->has_bounds)
    {
        session->bounds.end += replacement.length - old_length;
    }
    TextPosition end = text_position_after_insertion(match->start, replacement.data, replacement.length);
    session->has_cursor_after_last_change = 1;
    if (cursor_index >= 0)
    {
        session->cursor_after_last_change = text_position_after_insertion(match->start, replacement.data, cursor_index);
    }
    else
    {
        session->cursor_after_last_change = end;
    }
    int replacement_empty = replacement.length == 0;
    intlist_free(&replacement);
    if (session->backward)
    {
        session->position = match->start;
        return 1;
    }
    session->position = end;
    if (search_match_is_empty(match) && replacement_empty)
    {
        /* An empty match replaced by nothing: step past it. */
        session->position = text_position(session->position.line, session->position.index + 1);
        if (session->position.index > document_line(session->document, session->position.line)->length)
        {
            session->position = text_position(session->position.line + 1, 0);
            if (session->position.line >= document_line_count(session->document))
            {
                return 0;
            }
        }
    }
    return 1;
}

static void finish(TranslateSession *session)
{
    Editor *editor = session->editor;
    if (!session->found_any)
    {
        editor_window_move_cursor(session->window, session->original_cursor);
        if (!status_bar_has_message(&editor->status))
        {
            status_bar_show_error(&editor->status, document_searcher_timed_out(editor->searcher) ? "Search took too long." : "Pattern not found.");
        }
        return;
    }
    if (session->return_to_start || !session->has_cursor_after_last_change)
    {
        editor_window_move_cursor(session->window, session->original_cursor);
        editor_window_clamp_to_document(session->window);
    }
    else
    {
        editor_window_move_to(session->window, session->cursor_after_last_change);
    }
    char message[96];
    snprintf(message, sizeof(message), "Translation complete, %d occurrence%s changed.", session->changes,
             session->changes == 1 ? "" : "s");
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
    session.replace_all = 0;
    session.return_to_start = 0;
    session.found_any = 0;
    session.changes = 0;
    session.has_cursor_after_last_change = 0;
    limit_to_marked_block(&session);
    for (;;)
    {
        SearchMatch *match = document_searcher_find(editor->searcher, session.document, pattern, session.position, backward,
                                                    session.has_bounds ? &session.bounds : NULL);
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
