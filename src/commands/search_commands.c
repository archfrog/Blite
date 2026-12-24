#include "search_commands.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "command_group.h"
#include "editing/marked_block.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "searching/compiled_pattern.h"
#include "searching/search_bounds.h"
#include "translate_session.h"

SearchCommands *search_commands_new(Editor *editor)
{
    SearchCommands *self = mem_zalloc(sizeof(SearchCommands));
    self->editor = editor;
    search_settings_init(&self->options);
    return self;
}

void search_commands_free(SearchCommands *self)
{
    if (self == NULL)
    {
        return;
    }
    search_settings_free(&self->options);
    free(self);
}

void search_commands_register(SearchCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "F5", search_forward, self);
    keymap_bind(keymap, "M-s", search_forward, self);
    keymap_bind(keymap, "M-F5", search_backward, self);
    keymap_bind(keymap, "S-F5", search_again, self);
    keymap_bind(keymap, "F6", search_translate_forward, self);
    keymap_bind(keymap, "M-t", search_translate_forward, self);
    keymap_bind(keymap, "M-F6", search_translate_backward, self);
    keymap_bind(keymap, "S-F6", search_translate_again, self);
    keymap_bind(keymap, "C-F5", search_toggle_case_sensitivity, self);
    keymap_bind(keymap, "C-F6", search_toggle_regular_expressions, self);
}

static char *label_of(const SearchCommands *self, bool backward, const char *what)
{
    StringBuilder label;
    sb_init(&label);
    sb_append(&label, backward ? "\xE2\x86\x91" : "\xE2\x86\x93"); /* ↑ or ↓ */
    sb_append(&label, what);
    if (!self->options.regular_expressions)
    {
        sb_append(&label, " (RE off)");
    }
    sb_append(&label, ": ");
    return sb_take(&label);
}

static CompiledPattern *compile_or_report(SearchCommands *self, const char *pattern)
{
    const char *error = "invalid pattern";
    CompiledPattern *compiled = compiled_pattern_compile(pattern, &self->options, &error);
    if (compiled == NULL)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, "Invalid pattern: ");
        sb_append(&message, error);
        status_bar_show_error(&self->editor->status, sb_text(&message));
        sb_free(&message);
    }
    return compiled;
}

static void report_not_found(SearchCommands *self, const MarkedBlock *block)
{
    Editor *editor = self->editor;
    if (document_searcher_timed_out(editor->searcher))
    {
        status_bar_show_error(&editor->status, "Search took too long.");
    }
    else
    {
        status_bar_show_error(&editor->status, block != NULL ? "Pattern not found in the block." : "Pattern not found.");
    }
}

/* Finds the next match in the lines of a column block, from `from` on. */
static SearchMatch *find_in_columns(DocumentSearcher *searcher, Document *document, const CompiledPattern *pattern,
                                    TextPosition from, bool backward, const MarkedBlock *block)
{
    const JoinedText *joined = document_searcher_text_of(searcher, document);
    int step = backward ? -1 : 1;
    for (int line = from.line; line >= marked_block_first_line(block) && line <= marked_block_last_line(block); line += step)
    {
        SearchBounds bounds = search_bounds_of_block(block, document, joined, line);
        TextPosition start = from;
        if (line != from.line)
        {
            start = joined_text_position_at(joined, backward ? bounds.end : bounds.start);
        }
        SearchMatch *match = document_searcher_find(searcher, document, pattern, start, backward, &bounds);
        if (match != NULL || document_searcher_timed_out(searcher))
        {
            return match;
        }
    }
    return NULL;
}

/* Finds the next match in `block`, or in the whole document if it is NULL. */
static SearchMatch *find(DocumentSearcher *searcher, Document *document, const CompiledPattern *pattern, TextPosition from,
                         bool backward, const MarkedBlock *block)
{
    if (block == NULL)
    {
        return document_searcher_find(searcher, document, pattern, from, backward, NULL);
    }
    if (block->kind == MARK_COLUMN)
    {
        return find_in_columns(searcher, document, pattern, from, backward, block);
    }
    SearchBounds bounds = search_bounds_of_block(block, document, document_searcher_text_of(searcher, document), 0);
    return document_searcher_find(searcher, document, pattern, from, backward, &bounds);
}

/* Steps past the match that the cursor is on; returns false at the end of the document. */
static bool step_forward(const Document *document, TextPosition *position)
{
    if (position->index < document_line(document, position->line)->length)
    {
        position->index++;
        return true;
    }
    if (position->line + 1 < document_line_count(document))
    {
        *position = text_position(position->line + 1, 0);
        return true;
    }
    return false;
}

/* Where a search in a block starts: at its beginning, or at its end when searching backward. */
static TextPosition start_of_search(DocumentSearcher *searcher, Document *document, const MarkedBlock *block, bool backward)
{
    const JoinedText *joined = document_searcher_text_of(searcher, document);
    int line = backward ? marked_block_last_line(block) : marked_block_first_line(block);
    SearchBounds bounds = search_bounds_of_block(block, document, joined, line);
    return joined_text_position_at(joined, backward ? bounds.end : bounds.start);
}

static void search(SearchCommands *self, bool backward, bool again)
{
    Editor *editor = self->editor;
    CompiledPattern *pattern = compile_or_report(self, self->options.search_pattern);
    if (pattern == NULL)
    {
        return;
    }
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    TextPosition from = editor_window_cursor_in_text(window);
    const Mark *mark = document_mark(document);
    /* Only a locked block has been searched before; in another one, the cursor is at its end. */
    bool goes_on = again && (mark == NULL || mark->is_locked);
    MarkedBlock marked;
    const MarkedBlock *block = marked_block_of(window, &marked) ? &marked : NULL;
    if (block != NULL)
    {
        marked_block_lock(window);
        if (!goes_on || !marked_block_contains_position(block, from))
        {
            goes_on = false;
            from = start_of_search(editor->searcher, document, block, backward);
        }
    }
    /* A block below the end of the document has no text to search. */
    bool can_search = (block == NULL || !block->is_below_end) && (!goes_on || backward || step_forward(document, &from));
    SearchMatch *match = can_search ? find(editor->searcher, document, pattern, from, backward, block) : NULL;
    compiled_pattern_free(pattern);
    if (match == NULL)
    {
        report_not_found(self, block);
        return;
    }
    editor_window_move_to(window, match->cursor);
    editor_set_highlight(editor, document, match->start, match->end);
    search_match_free(match);
    status_bar_show(&editor->status, "Search completed.");
}

static void ask_and_search(SearchCommands *self, bool backward)
{
    char *label = label_of(self, backward, " Search for");
    char *pattern = prompter_ask(self->editor->prompter, label, self->options.search_pattern, "search", NULL);
    free(label);
    if (pattern == NULL || pattern[0] == '\0') /* an emptied prompt ends the command, as Esc does */
    {
        free(pattern);
        return;
    }
    search_settings_set(&self->options.search_pattern, pattern);
    free(pattern);
    self->options.search_backward = backward;
    search(self, backward, false);
}

void search_forward(void *context)
{
    ask_and_search(context, false);
}

void search_backward(void *context)
{
    ask_and_search(context, true);
}

void search_again(void *context)
{
    SearchCommands *self = context;
    if (self->options.search_pattern[0] == '\0')
    {
        search_forward(context);
        return;
    }
    search(self, self->options.search_backward, true);
}

static void translate(SearchCommands *self, bool backward)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    CompiledPattern *pattern = compile_or_report(self, self->options.translate_pattern);
    if (pattern == NULL)
    {
        return;
    }
    translate_session_run(self->editor, pattern, &self->options, backward);
    compiled_pattern_free(pattern);
}

static void ask_and_translate(SearchCommands *self, bool backward)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    char *label = label_of(self, backward, " Pattern");
    char *pattern = prompter_ask(self->editor->prompter, label, self->options.translate_pattern, "search", NULL);
    free(label);
    if (pattern == NULL || pattern[0] == '\0') /* an emptied prompt ends the command, as Esc does */
    {
        free(pattern);
        return;
    }
    search_settings_set(&self->options.translate_pattern, pattern);
    free(pattern);
    /* An empty replacement is an answer: it deletes what the pattern matches. */
    char *replacement = prompter_ask(self->editor->prompter, "Replacement: ", self->options.replacement, "replace", NULL);
    if (replacement == NULL)
    {
        return;
    }
    search_settings_set(&self->options.replacement, replacement);
    free(replacement);
    self->options.translate_backward = backward;
    translate(self, backward);
}

void search_translate_forward(void *context)
{
    ask_and_translate(context, false);
}

void search_translate_backward(void *context)
{
    ask_and_translate(context, true);
}

void search_translate_again(void *context)
{
    SearchCommands *self = context;
    if (self->options.translate_pattern[0] == '\0')
    {
        search_translate_forward(context);
        return;
    }
    translate(self, self->options.translate_backward);
}

void search_toggle_case_sensitivity(void *context)
{
    SearchCommands *self = context;
    self->options.case_sensitive = !self->options.case_sensitive;
    status_bar_show(&self->editor->status, self->options.case_sensitive ? "Case sensitivity on." : "Case sensitivity off.");
}

void search_toggle_regular_expressions(void *context)
{
    SearchCommands *self = context;
    self->options.regular_expressions = !self->options.regular_expressions;
    status_bar_show(&self->editor->status,
                    self->options.regular_expressions ? "Regular expressions on." : "Regular expressions off.");
}
