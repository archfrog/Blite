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
    SearchCommands *commands = mem_zalloc(sizeof(SearchCommands));
    commands->editor = editor;
    search_settings_init(&commands->options);
    return commands;
}

void search_commands_free(SearchCommands *commands)
{
    if (commands == NULL)
    {
        return;
    }
    search_settings_free(&commands->options);
    free(commands);
}

void search_commands_register(SearchCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "F5", search_forward, commands);
    keymap_bind(keymap, "M-s", search_forward, commands);
    keymap_bind(keymap, "M-F5", search_backward, commands);
    keymap_bind(keymap, "S-F5", search_again, commands);
    keymap_bind(keymap, "F6", search_translate_forward, commands);
    keymap_bind(keymap, "M-t", search_translate_forward, commands);
    keymap_bind(keymap, "M-F6", search_translate_backward, commands);
    keymap_bind(keymap, "S-F6", search_translate_again, commands);
    keymap_bind(keymap, "C-F5", search_toggle_case_sensitivity, commands);
    keymap_bind(keymap, "C-F6", search_toggle_regular_expressions, commands);
}

static char *label_of(const SearchCommands *commands, int backward, const char *what)
{
    StringBuilder label;
    sb_init(&label);
    sb_append(&label, backward ? "\xE2\x86\x91" : "\xE2\x86\x93"); /* ↑ or ↓ */
    sb_append(&label, what);
    if (!commands->options.regular_expressions)
    {
        sb_append(&label, " (RE off)");
    }
    sb_append(&label, ": ");
    return sb_take(&label);
}

static CompiledPattern *compile_or_report(SearchCommands *commands, const char *pattern)
{
    const char *error = "invalid pattern";
    CompiledPattern *compiled = compiled_pattern_compile(pattern, &commands->options, &error);
    if (compiled == NULL)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, "Invalid pattern: ");
        sb_append(&message, error);
        status_bar_show_error(&commands->editor->status, sb_text(&message));
        sb_free(&message);
    }
    return compiled;
}

static void report_not_found(SearchCommands *commands)
{
    Editor *editor = commands->editor;
    if (document_searcher_timed_out(editor->searcher))
    {
        status_bar_show_error(&editor->status, "Search took too long.");
    }
    else
    {
        status_bar_show_error(&editor->status, "Pattern not found.");
    }
}

static void search(SearchCommands *commands, int backward, int again)
{
    Editor *editor = commands->editor;
    CompiledPattern *pattern = compile_or_report(commands, commands->options.search_pattern);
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
        report_not_found(commands);
        return;
    }
    editor_window_move_to(window, match->cursor);
    editor_set_highlight(editor, document, match->start, match->end);
    search_match_free(match);
    status_bar_show(&editor->status, "Search completed.");
}

static void ask_and_search(SearchCommands *commands, int backward)
{
    char *label = label_of(commands, backward, " Search for");
    char *pattern = prompter_ask(commands->editor->prompter, label, commands->options.search_pattern, "search", 0);
    free(label);
    if (pattern == NULL)
    {
        return;
    }
    if (pattern[0] != '\0')
    {
        search_settings_set(&commands->options.search_pattern, pattern);
    }
    free(pattern);
    if (commands->options.search_pattern[0] == '\0')
    {
        return;
    }
    commands->options.search_backward = backward;
    search(commands, backward, 0);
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
    SearchCommands *commands = context;
    if (commands->options.search_pattern[0] == '\0')
    {
        search_forward(context);
        return;
    }
    search(commands, commands->options.search_backward, 1);
}

static void translate(SearchCommands *commands, int backward)
{
    if (!command_can_change(commands->editor))
    {
        return;
    }
    CompiledPattern *pattern = compile_or_report(commands, commands->options.translate_pattern);
    if (pattern == NULL)
    {
        return;
    }
    translate_session_run(commands->editor, pattern, &commands->options, backward);
    compiled_pattern_free(pattern);
}

static void ask_and_translate(SearchCommands *commands, int backward)
{
    if (!command_can_change(commands->editor))
    {
        return;
    }
    char *label = label_of(commands, backward, " Pattern");
    char *pattern = prompter_ask(commands->editor->prompter, label, commands->options.translate_pattern, "search", 0);
    free(label);
    if (pattern == NULL)
    {
        return;
    }
    if (pattern[0] != '\0')
    {
        search_settings_set(&commands->options.translate_pattern, pattern);
    }
    free(pattern);
    if (commands->options.translate_pattern[0] == '\0')
    {
        return;
    }
    char *replacement = prompter_ask(commands->editor->prompter, "Replacement: ", commands->options.replacement, "replace", 0);
    if (replacement == NULL)
    {
        return;
    }
    search_settings_set(&commands->options.replacement, replacement);
    free(replacement);
    commands->options.translate_backward = backward;
    translate(commands, backward);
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
    SearchCommands *commands = context;
    if (commands->options.translate_pattern[0] == '\0')
    {
        search_translate_forward(context);
        return;
    }
    translate(commands, commands->options.translate_backward);
}

void search_toggle_case_sensitivity(void *context)
{
    SearchCommands *commands = context;
    commands->options.case_sensitive = !commands->options.case_sensitive;
    status_bar_show(&commands->editor->status, commands->options.case_sensitive ? "Case sensitivity on." : "Case sensitivity off.");
}

void search_toggle_regular_expressions(void *context)
{
    SearchCommands *commands = context;
    commands->options.regular_expressions = !commands->options.regular_expressions;
    status_bar_show(&commands->editor->status,
                    commands->options.regular_expressions ? "Regular expressions on." : "Regular expressions off.");
}
