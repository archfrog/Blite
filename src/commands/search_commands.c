#include "search_commands.h"

#include <stdlib.h>
#include <string.h>

#include "command_group.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "searching/compiled_pattern.h"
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

static char *label_of(const SearchCommands *self, int backward, const char *what)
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

static void report_not_found(SearchCommands *self)
{
    Editor *editor = self->editor;
    if (document_searcher_timed_out(editor->searcher))
    {
        status_bar_show_error(&editor->status, "Search took too long.");
    }
    else
    {
        status_bar_show_error(&editor->status, "Pattern not found.");
    }
}

static void search(SearchCommands *self, int backward, int again)
{
    Editor *editor = self->editor;
    CompiledPattern *pattern = compile_or_report(self, self->options.search_pattern);
    if (pattern == NULL)
    {
        return;
    }
    EditorWindow *window = command_window(editor);
    Document *document = window->document;
    int line = window->cursor_line;
    int index = editor_window_cursor_index(window);
    if (again && !backward)
    {
        if (index < document_line(document, line)->length)
        {
            index++;
        }
        else if (line + 1 < document_line_count(document))
        {
            line++;
            index = 0;
        }
        else
        {
            status_bar_show_error(&editor->status, "Pattern not found.");
            compiled_pattern_free(pattern);
            return;
        }
    }
    SearchMatch *match = document_searcher_find(editor->searcher, document, pattern, text_position(line, index), backward, NULL);
    compiled_pattern_free(pattern);
    if (match == NULL)
    {
        report_not_found(self);
        return;
    }
    editor_window_move_to(window, match->cursor);
    editor_set_highlight(editor, document, match->start, match->end);
    search_match_free(match);
    status_bar_show(&editor->status, "Search completed.");
}

static void ask_and_search(SearchCommands *self, int backward)
{
    char *label = label_of(self, backward, " Search for");
    char *pattern = prompter_ask(self->editor->prompter, label, self->options.search_pattern, "search", 0);
    free(label);
    if (pattern == NULL)
    {
        return;
    }
    if (pattern[0] != '\0')
    {
        search_settings_set(&self->options.search_pattern, pattern);
    }
    free(pattern);
    if (self->options.search_pattern[0] == '\0')
    {
        return;
    }
    self->options.search_backward = backward;
    search(self, backward, 0);
}

void search_forward(void *context)
{
    ask_and_search(context, 0);
}

void search_backward(void *context)
{
    ask_and_search(context, 1);
}

void search_again(void *context)
{
    SearchCommands *self = context;
    if (self->options.search_pattern[0] == '\0')
    {
        search_forward(context);
        return;
    }
    search(self, self->options.search_backward, 1);
}

static void translate(SearchCommands *self, int backward)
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

static void ask_and_translate(SearchCommands *self, int backward)
{
    if (!command_can_change(self->editor))
    {
        return;
    }
    char *label = label_of(self, backward, " Pattern");
    char *pattern = prompter_ask(self->editor->prompter, label, self->options.translate_pattern, "search", 0);
    free(label);
    if (pattern == NULL)
    {
        return;
    }
    if (pattern[0] != '\0')
    {
        search_settings_set(&self->options.translate_pattern, pattern);
    }
    free(pattern);
    if (self->options.translate_pattern[0] == '\0')
    {
        return;
    }
    char *replacement = prompter_ask(self->editor->prompter, "Replacement: ", self->options.replacement, "replace", 0);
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
    ask_and_translate(context, 0);
}

void search_translate_backward(void *context)
{
    ask_and_translate(context, 1);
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
