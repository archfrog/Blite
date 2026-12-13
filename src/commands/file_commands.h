#ifndef BLITE_FILE_COMMANDS_H
#define BLITE_FILE_COMMANDS_H

#include "core/editor.h"

/* Buffers and files: edit (with wildcards), next/previous buffer, write, read, rename, buffer list, exit. */
typedef struct FileCommands
{
    Editor *editor;
} FileCommands;

FileCommands *file_commands_new(Editor *editor);
void file_commands_free(FileCommands *commands);
void file_commands_register(FileCommands *commands, Keymap *keymap);

void files_edit_file(void *context);
/* Opens a file or a wildcard pattern and shows the first file in the current window. */
void files_edit(FileCommands *commands, const char *file_name);
void files_next_buffer(void *context);
void files_previous_buffer(void *context);
void files_display_file_name(void *context);
/* Saves a document (asking for a name if it has none); returns 0 on failure. */
int files_save(FileCommands *commands, Document *document);
void files_write(void *context);
void files_change_output_file(void *context);
void files_read_file(void *context);
void files_delete_current_buffer(void *context);
void files_buffer_list(void *context);
int files_save_all(FileCommands *commands);
void files_exit(void *context);
void files_write_all_and_exit(void *context);

#endif
