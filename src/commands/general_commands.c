#include "general_commands.h"

#include <stdlib.h>
#include <string.h>

#include "dialogs/help_text.h"
#include "dialogs/popup_list.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/process.h"

GeneralCommands *general_commands_new(Editor *editor)
{
    GeneralCommands *commands = mem_zalloc(sizeof(GeneralCommands));
    commands->editor = editor;
    return commands;
}

void general_commands_free(GeneralCommands *commands)
{
    free(commands);
}

static void print_not_supported(void *context)
{
    status_bar_show_error(&((GeneralCommands *)context)->editor->status,
                          "Printing is not supported; use Alt+W to write the block to a file.");
}

static void load_macro_file(void *context)
{
    status_bar_show(&((GeneralCommands *)context)->editor->status, "Macro files are not supported.");
}

static void compile_buffer(void *context)
{
    status_bar_show(&((GeneralCommands *)context)->editor->status, "Compile buffer is not supported.");
}

static void nothing(void *context)
{
    (void)context;
}

void general_commands_register(GeneralCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "M-h", general_help, commands);
    keymap_bind(keymap, "M-v", general_show_version, commands);
    keymap_bind(keymap, "M-z", general_shell, commands);
    keymap_bind(keymap, "C-w", general_toggle_backups, commands);
    keymap_bind(keymap, "M-p", print_not_supported, commands);
    keymap_bind(keymap, "F9", load_macro_file, commands);
    keymap_bind(keymap, "M-F10", compile_buffer, commands);
    keymap_bind(keymap, "Esc", nothing, commands);
}

static void help_lines(void *context, StringList *items)
{
    (void)context;
    const char *start = help_text;
    for (const char *p = help_text;; p++)
    {
        if (*p == '\n' || *p == '\0')
        {
            strlist_add_owned(items, mem_strndup(start, (size_t)(p - start)));
            if (*p == '\0')
            {
                break;
            }
            start = p + 1;
        }
    }
}

static PopupResponse close_on_enter(void *context, const InputEvent *input, int selection)
{
    (void)context;
    return popup_response(input->key == KEY_ENTER, selection);
}

void general_help(void *context)
{
    GeneralCommands *commands = context;
    popup_list_show(commands->editor->popup, "Help \xE2\x80\x94 BRIEF keys", help_lines, 0,
                    "\xE2\x86\x91\xE2\x86\x93 PgUp PgDn scroll   Esc close", close_on_enter, commands, NULL);
}

void general_show_version(void *context)
{
    status_bar_show(&((GeneralCommands *)context)->editor->status,
                    "Blite " EDITOR_VERSION " \xE2\x80\x94 BRIEF Lite, a BRIEF-style editor.  Keymap after BRIEF 3.1.");
}

void general_shell(void *context)
{
    Editor *editor = ((GeneralCommands *)context)->editor;
    Terminal *terminal = editor->terminal;
    terminal_suspend(terminal);
    terminal_write_text(terminal, "Type 'exit' to return to the editor.\n");
    char error[256];
    int failed = process_run_shell(terminal->shell_path, error, sizeof(error)) != 0;
    terminal_resume(terminal);
    screen_invalidate(editor->screen);
    if (failed)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, "Shell: ");
        sb_append(&message, error);
        status_bar_show_error(&editor->status, sb_text(&message));
        sb_free(&message);
    }
}

void general_toggle_backups(void *context)
{
    Editor *editor = ((GeneralCommands *)context)->editor;
    editor->settings->create_backups = !editor->settings->create_backups;
    status_bar_show(&editor->status, editor->settings->create_backups ? "Backups will be created." : "Backups will not be created.");
}
