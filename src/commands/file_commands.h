#ifndef BLITE_FILE_COMMANDS_H
#define BLITE_FILE_COMMANDS_H

#include <stdbool.h>

#include "core/editor.h"
#include "dialogs/list_filter.h"
#include "foundation/pointer_list.h"

/* Buffers and files: edit (with wildcards), next/previous buffer, write, read, rename, buffer list, exit. */
typedef struct FileCommands
{
    Editor *editor;
    /* The buffer list, while it is shown: */
    PointerList buffer_order;  /* Document*, all buffers in the list's order, the current one first */
    ListFilter buffer_filter;  /* the buffers shown; searches the names, or the paths once a folder separator is typed */
    char *searched_text;       /* what buffer_filter searches in for one buffer; owned */
    unsigned char *colors;     /* of one row; owned */
    int colors_size;
    int number_width;          /* of the list's columns, as wide as their widest entry */
    int name_width;
} FileCommands;

FileCommands *file_commands_new(Editor *editor);
void file_commands_free(FileCommands *self);
void file_commands_register(FileCommands *self, Keymap *keymap);

/*
 * The folder that names typed at the file questions (Alt+E, Alt+R, Alt+W, Alt+O, F10 edit_file and del) start from, and Tab
 * lists: the current buffer's file's (malloc'd), or NULL for a buffer without a file, whose names start from the current folder.
 * Mikael's choice, so that a file written or opened "next to" the buffer is there, wherever Blite was started.
 */
char *files_answer_folder(Editor *editor);
void files_edit_file(void *context);
/*
 * Opens a file or a wildcard pattern, as typed (from the current buffer's folder: files_answer_folder), and shows the first file
 * in the current window.
 */
void files_edit(FileCommands *self, const char *file_name);
void files_next_buffer(void *context);
void files_previous_buffer(void *context);
void files_display_file_name(void *context);
/* Saves a document (asking for a name if it has none); returns false on failure. */
bool files_save(FileCommands *self, Document *document);
void files_write(void *context);
void files_change_output_file(void *context);
void files_read_file(void *context);
void files_delete_current_buffer(void *context);
void files_buffer_list(void *context);
bool files_save_all(FileCommands *self);
void files_exit(void *context);
/*
 * Offers to restore what Blites that were stopped left in recovery files for the document's file, the newest first: y restores
 * it into the document (one undo step; it is then modified), n leaves them all for another time, d deletes it and asks about the
 * next. Shows the document while asking.
 */
void files_offer_recovery(FileCommands *self, Document *document);
/* At the start: offers the recovery files of every open buffer, then those of buffers without a file. */
void files_offer_all_recovery(FileCommands *self);
void files_write_all_and_exit(void *context);

#endif
