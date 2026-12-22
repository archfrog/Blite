#include "general_commands.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "command_group.h"
#include "core/document_list.h"
#include "dialogs/help_text.h"
#include "dialogs/popup_list.h"
#include "file_reloader.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/command_output.h"
#include "platform/file_system.h"
#include "platform/process.h"

GeneralCommands *general_commands_new(Editor *editor)
{
    GeneralCommands *self = mem_zalloc(sizeof(GeneralCommands));
    self->editor = editor;
    return self;
}

void general_commands_free(GeneralCommands *self)
{
    free(self);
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


void general_commands_register(GeneralCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "M-h", general_help, self);
    keymap_bind(keymap, "M-v", general_show_version, self);
    keymap_bind(keymap, "M-z", general_shell, self);
    keymap_bind(keymap, "C-w", general_toggle_backups, self);
    keymap_bind(keymap, "M-p", print_not_supported, self);
    keymap_bind(keymap, "F9", load_macro_file, self);
    keymap_bind(keymap, "M-F10", compile_buffer, self);
}

static void help_lines(void *context, StringList *items)
{
    (void)context;
    for (int i = 0; help_text[i] != NULL; i++)
    {
        const char *start = help_text[i];
        while (*start != '\0')
        {
            size_t length = strcspn(start, "\n");
            strlist_add_owned(items, mem_strndup(start, length));
            start += length;
            if (*start == '\n')
            {
                start++;
            }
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
    GeneralCommands *self = context;
    popup_list_show(self->editor->popup, "Help \xE2\x80\x94 BRIEF keys", help_lines, 0,
                    "\xE2\x86\x91\xE2\x86\x93 PgUp PgDn scroll   Esc close", close_on_enter, self, NULL);
}

void general_show_version(void *context)
{
    status_bar_show(&((GeneralCommands *)context)->editor->status,
                    "Blite " EDITOR_VERSION " \xE2\x80\x94 a BRIEF-style editor.  Keymap after BRIEF 3.1.");
}

/* The folder of the current buffer's file; NULL (the current folder) for a buffer without a file, or if it does not exist. */
static char *shell_folder(const Editor *editor)
{
    const char *path = document_full_path(editor_current_window(editor)->document);
    if (path[0] == '\0')
    {
        return NULL;
    }
    char *folder = fs_folder_of(path);
    if (!fs_directory_exists(folder))
    {
        free(folder);
        return NULL;
    }
    return folder;
}

void general_shell(void *context)
{
    Editor *editor = ((GeneralCommands *)context)->editor;
    Terminal *terminal = editor->terminal;
    terminal_suspend(terminal);
    terminal_write_text(terminal, "Type 'exit' to return to the editor.\n");
    char error[256];
    char *folder = shell_folder(editor);
    bool failed = process_run_shell(terminal->shell_path, folder, error, sizeof(error)) != 0;
    free(folder);
    terminal_resume(terminal);
    screen_invalidate(editor->screen);
    file_reloader_check_all(editor->reloader);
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

/* How the command ended, and where its output went. */
static void show_run_result(Editor *editor, const CommandOutput *output)
{
    StringBuilder message;
    sb_init(&message);
    if (output->end == COMMAND_NOT_STARTED)
    {
        sb_append_format(&message, "Run: %s.", output->error);
    }
    else if (output->end == COMMAND_STOPPED)
    {
        sb_append(&message, "The command was stopped");
    }
    else
    {
        sb_append_format(&message, "Exit status %d", output->exit_status);
    }
    if (output->end != COMMAND_NOT_STARTED)
    {
        if (output->text.length == 0)
        {
            sb_append(&message, ", and there is no output.");
        }
        else if (output->is_cut)
        {
            sb_append_format(&message, ": the first %d MB of the output are in a new buffer.",
                             COMMAND_OUTPUT_MAX_BYTES / (1024 * 1024));
        }
        else
        {
            sb_append(&message, ": the output is in a new buffer.");
        }
    }
    if (output->end == COMMAND_EXITED && output->exit_status == 0)
    {
        status_bar_show(&editor->status, sb_text(&message));
    }
    else
    {
        status_bar_show_error(&editor->status, sb_text(&message));
    }
    sb_free(&message);
}

void general_run(Editor *editor, const char *command)
{
    if (command[0] == '\0')
    {
        status_bar_show_error(&editor->status, "Use run COMMAND, such as run make.");
        return;
    }
    Terminal *terminal = editor->terminal;
    terminal_suspend(terminal);
    StringBuilder heading;
    sb_init(&heading);
    sb_append_format(&heading, "Running %s (Ctrl+C stops it)\n", command);
    terminal_write_text(terminal, sb_text(&heading));
    sb_free(&heading);
    CommandOutput output;
    command_output_init(&output);
    command_output_run(&output, command);
    terminal_resume(terminal);
    screen_invalidate(editor->screen);
    file_reloader_check_all(editor->reloader); /* The command may have changed open files. */
    if (output.end != COMMAND_NOT_STARTED && output.text.length > 0)
    {
        Document *document = document_list_create_empty(editor->documents);
        document_set_text(document, output.text.data, output.text.length);
        StringBuilder label;
        sb_init(&label);
        sb_append_format(&label, "Output of: %s", command);
        document_set_label(document, sb_text(&label));
        sb_free(&label);
        document_set_access(document, DOCUMENT_READ_ONLY); /* F10 read_only off makes it writable. */
        editor_window_show(command_window(editor), document);
    }
    show_run_result(editor, &output);
    command_output_free(&output);
}

void general_set_backups(Editor *editor, bool on)
{
    editor->settings->create_backups = on;
    status_bar_show(&editor->status, on ? "Backups will be created." : "Backups will not be created.");
}

void general_toggle_backups(void *context)
{
    Editor *editor = ((GeneralCommands *)context)->editor;
    general_set_backups(editor, !editor->settings->create_backups);
}
