#ifndef BLITE_DOCUMENT_LIST_H
#define BLITE_DOCUMENT_LIST_H

#include <stdbool.h>

#include "application/editor_settings.h"
#include "documents/document.h"
#include "foundation/pointer_list.h"
#include "foundation/string_list.h"
#include "highlighting/syntax_highlighter.h"

/* The buffers: opened files and new documents, in the order they were opened. Owns the documents. */
typedef struct DocumentList
{
    PointerList documents; /* Document* */
    DocumentHost *host;
    SyntaxHighlighter *highlighter;
    const EditorSettings *settings;
} DocumentList;

DocumentList *document_list_new(DocumentHost *host, SyntaxHighlighter *highlighter, const EditorSettings *settings);
void document_list_free(DocumentList *self);
int document_list_count(const DocumentList *self);
Document *document_list_get(const DocumentList *self, int index);
int document_list_index_of(const DocumentList *self, const Document *document);
/* "New file (unable to open NAME)." (malloc'd) */
char *document_list_new_file_message(const char *file_name);
Document *document_list_create_empty(DocumentList *self);
/* The open document for a file name, or NULL. */
Document *document_list_find(const DocumentList *self, const char *file_name);
/*
 * Opens a file (or returns its open document), adding to `messages` what the user must know about a file just read (mixed line
 * endings). Returns NULL with a message in *error (malloc'd) if it cannot be read, or if it doesn't exist and can't be created, as
 * its folder doesn't exist (also a network share or a drive that can't be reached), or if it is a device's name on Windows
 * (file_names_device_message). The messages show the name relative to `folder` (see file_names_shown_from), or as given if NULL.
 */
Document *document_list_open(DocumentList *self, const char *file_name, const char *folder, bool *new_file, StringList *messages,
                             char **error);
/*
 * Opens a file or every file matching a wildcard pattern, as typed: `~` is the home folder, and a relative name starts from
 * `folder` (the current buffer's, at Alt+E), or from the current folder if NULL (the command line). Adds the documents to
 * `opened` and notes to `messages`, which show the names as typed. Returns false with *error as document_list_open.
 */
bool document_list_open_matching(DocumentList *self, const char *specification, const char *folder, PointerList *opened,
                                 StringList *messages, char **error);
/* Removes a document (not freed). */
void document_list_remove(DocumentList *self, Document *document);
Document *document_list_neighbor(const DocumentList *self, const Document *document, int step);
/* All documents with `first` first (for the buffer list). */
void document_list_in_list_order(const DocumentList *self, Document *first, PointerList *ordered);
void document_list_modified(const DocumentList *self, PointerList *modified);

#endif
