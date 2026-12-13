#ifndef BLITE_DOCUMENT_LIST_H
#define BLITE_DOCUMENT_LIST_H

#include "application/editor_settings.h"
#include "documents/document.h"
#include "foundation/pointer_list.h"
#include "foundation/string_list.h"
#include "highlighting/syntax_highlighter.h"

struct Session;

/* The buffers: opened files and new documents, in the order they were opened. Owns the documents. */
typedef struct DocumentList
{
    PointerList documents; /* Document* */
    DocumentHost *host;
    SyntaxHighlighter *highlighter;
    const EditorSettings *settings;
    struct Session *session; /* restores cursor positions of opened files; may be NULL */
} DocumentList;

DocumentList *document_list_new(DocumentHost *host, SyntaxHighlighter *highlighter, const EditorSettings *settings);
void document_list_free(DocumentList *list);
int document_list_count(const DocumentList *list);
Document *document_list_get(const DocumentList *list, int index);
int document_list_index_of(const DocumentList *list, const Document *document);
/* "New file (unable to open NAME)." (malloc'd) */
char *document_list_new_file_message(const char *file_name);
Document *document_list_create_empty(DocumentList *list);
/* The open document for a file name, or NULL. */
Document *document_list_find(const DocumentList *list, const char *file_name);
/*
 * Opens a file (or returns its open document). Returns NULL with a message in
 * *error (malloc'd) if it cannot be read.
 */
Document *document_list_open(DocumentList *list, const char *file_name, int *new_file, char **error);
/*
 * Opens a file or every file matching a wildcard pattern; adds the documents
 * to `opened` and notes to `messages`. Returns 0 with *error on a read error.
 */
int document_list_open_matching(DocumentList *list, const char *specification, PointerList *opened, StringList *messages, char **error);
/* Removes a document (not freed) and returns the one to show instead. */
Document *document_list_remove(DocumentList *list, Document *document);
Document *document_list_neighbor(const DocumentList *list, const Document *document, int step);
/* All documents with `first` first (for the buffer list). */
void document_list_in_list_order(const DocumentList *list, Document *first, PointerList *ordered);
void document_list_modified(const DocumentList *list, PointerList *modified);

#endif
