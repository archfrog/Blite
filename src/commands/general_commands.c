#include "general_commands.h"

#include <stdlib.h>
#include <string.h>

#include "dialogs/help_text.h"
#include "dialogs/popup_list.h"
#include "file_reloader.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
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

static void nothing(void *context)
{
    (void)context;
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
    keymap_bind(keymap, "Esc", nothing, self);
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
    GeneralCommands *self = context;
    popup_list_show(self->editor->popup, "Help \xE2\x80\x94 BRIEF keys", help_lines, 0,
                    "\xE2\x86\x91\xE2\x86\x93 PgUp PgDn scroll   Esc close", close_on_enter, self, NULL);
}

void general_show_version(void *context)
{
    status_bar_show(&((GeneralCommands *)context)->editor->status,
                    "Blite " EDITOR_VERSION " \xE2\x80\x94 BRIEF Lite, a BRIEF-style editor.  Keymap after BRIEF 3.1.");
}

/* The folder of the current buffer's file; NULL (the current folder) for a buffer without a file, or if it does not exist. */
static char *shell_folder(const Editor *editor)
{
    const char *path = document_full_path(editor_current_window(editor)->document);
    if (path[0] == '\0')
    {
        return NULL;
    }
    char *folder = fs_directory_name(path);
    size_t length = strlen(folder);
    if (length > 0 && folder[length - 1] == ':')
    {
        /* The root of a Windows drive: "C:" alone means the current folder of that drive. */
        char *root = fs_join(folder, "");
        free(folder);
        folder = root;
    }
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
    int failed = process_run_shell(terminal->shell_path, folder, error, sizeof(error)) != 0;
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

void general_toggle_backups(void *context)
{
    Editor *editor = ((GeneralCommands *)context)->editor;
    editor->settings->create_backups = !editor->settings->create_backups;
    status_bar_show(&editor->status, editor->settings->create_backups ? "Backups will be created." : "Backups will not be created.");
}
