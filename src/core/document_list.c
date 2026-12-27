#include "document_list.h"

#include <stdlib.h>
#include <string.h>

#include "file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"
#include "wildcards.h"

DocumentList *document_list_new(DocumentHost *host, SyntaxHighlighter *highlighter, const EditorSettings *settings)
{
    DocumentList *self = mem_zalloc(sizeof(DocumentList));
    ptrlist_init(&self->documents);
    self->host = host;
    self->highlighter = highlighter;
    self->settings = settings;
    return self;
}

static void free_document(void *document)
{
    document_free(document);
}

void document_list_free(DocumentList *self)
{
    if (self == NULL)
        return;
    ptrlist_clear_with(&self->documents, free_document);
    ptrlist_free(&self->documents);
    free(self);
}

int document_list_count(const DocumentList *self)
{
    return self->documents.length;
}

Document *document_list_get(const DocumentList *self, int index)
{
    return self->documents.data[index];
}

int document_list_index_of(const DocumentList *self, const Document *document)
{
    return ptrlist_index_of(&self->documents, document);
}

char *document_list_new_file_message(const char *file_name)
{
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, "New file (unable to open ");
    sb_append(&message, file_name);
    sb_append(&message, ").");
    return sb_take(&message);
}

/* A new, empty document with the settings' tab width, tabs and line ending. */
static Document *new_document(const DocumentList *self)
{
    const EditorSettings *settings = self->settings;
    return document_new(self->host, settings->tab_width, settings->use_tabs, settings->line_ending);
}

Document *document_list_create_empty(DocumentList *self)
{
    Document *document = new_document(self);
    syntax_highlighter_attach(self->highlighter, document);
    ptrlist_add(&self->documents, document);
    return document;
}

Document *document_list_find(const DocumentList *self, const char *file_name)
{
    char *path = fs_full_path(file_name);
    Document *found = NULL;
    for (int i = 0; i < self->documents.length && found == NULL; i++)
    {
        Document *document = self->documents.data[i];
        const char *full = document_full_path(document);
        if (full[0] != '\0' && file_names_same_path(full, path))
            found = document;
    }
    free(path);
    return found;
}

/* Mixed line endings, which saving keeps: "Mixed line endings in a.txt: 120 CRLF, 3 LF; saving keeps them." */
static void note_line_endings(const Document *document, const char *file_name, StringList *messages)
{
    if (!document_has_mixed_line_endings(document))
        return;
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Mixed line endings in %s:", file_name);
    const char *separator = " ";
    for (int kind = 0; kind < LINE_ENDING_KINDS; kind++)
    {
        int count = document_line_ending_count(document, (LineEnding)kind);
        if (count > 0)
        {
            sb_append_format(&message, "%s%d %s", separator, count, line_ending_name((LineEnding)kind));
            separator = ", ";
        }
    }
    sb_append(&message, "; saving keeps them.");
    strlist_add_owned(messages, sb_take(&message));
}

/*
 * Why a file that doesn't exist can't be a new file: its folder doesn't exist, or is a file (malloc'd), or NULL if it can be, as
 * BRIEF refused such a name ("Invalid path specification."). Else a missing folder, network share or drive gave a buffer that
 * can never be saved.
 */
static char *missing_folder_error(const char *file_name, const char *base)
{
    char *full_path = fs_full_path(file_name);
    char *error = NULL;
    if (!fs_file_exists(full_path) && !fs_directory_exists(full_path))
    {
        char *folder = fs_is_root(full_path) ? mem_strdup(full_path) : fs_folder_of(full_path);
        if (!fs_directory_exists(folder))
        {
            /* The names as the user gave them, so that a relative one stays short ("nosuch/a.txt"), "~" for the home folder */
            char *given_folder = fs_folder_of(file_name);
            char *shown_file = file_names_shown_from(file_name, base);
            char *shown_folder = file_names_shown_from(given_folder[0] != '\0' ? given_folder : folder, base);
            free(given_folder);
            StringBuilder message;
            sb_init(&message);
            if (strcmp(folder, full_path) == 0)
                sb_append_format(&message, "%s doesn't exist or can't be reached.", shown_file);
            else if (fs_file_exists(folder))
                sb_append_format(&message, "%s can't be opened: %s is a file, not a folder.", shown_file, shown_folder);
            else
                sb_append_format(&message, "%s can't be opened: the folder %s doesn't exist.", shown_file, shown_folder);
            error = sb_take(&message);
            free(shown_file);
            free(shown_folder);
        }
        free(folder);
    }
    free(full_path);
    return error;
}

Document *document_list_open(DocumentList *self, const char *file_name, const char *folder, bool *new_file, StringList *messages,
                             char **error)
{
    *new_file = false;
    Document *open = document_list_find(self, file_name);
    if (open != NULL)
        return open;
    char *shown_name = file_names_shown_from(file_name, folder);
    *error = file_names_device_message(shown_name, file_name);
    free(shown_name);
    if (*error == NULL)
        *error = missing_folder_error(file_name, folder);
    if (*error != NULL)
        return NULL;
    Document *document = new_document(self);
    const char *reason = NULL;
    if (document_load(document, file_name, &reason) != 0)
    {
        char *shown = file_names_shown_from(file_name, folder);
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%s: %s", shown, reason);
        *error = sb_take(&message);
        free(shown);
        document_free(document);
        return NULL;
    }
    syntax_highlighter_attach(self->highlighter, document);
    ptrlist_add(&self->documents, document);
    *new_file = document_is_new(document);
    char *shown = file_names_shown_from(file_name, folder);
    note_line_endings(document, shown, messages);
    free(shown);
    return document;
}

bool document_list_open_matching(DocumentList *self, const char *specification, const char *folder, PointerList *opened,
                                 StringList *messages, char **error)
{
    char *name = file_names_from_answer(specification, folder);
    bool new_file;
    if (!wildcards_has_wildcards(name) || fs_file_exists(name))
    {
        Document *document = document_list_open(self, name, folder, &new_file, messages, error);
        if (document == NULL)
        {
            free(name);
            return false;
        }
        ptrlist_add(opened, document);
        if (new_file)
        {
            char *shown = file_names_shown_from(name, folder);
            strlist_add_owned(messages, document_list_new_file_message(shown));
            free(shown);
        }
        free(name);
        return true;
    }
    StringList matches;
    strlist_init(&matches);
    wildcards_expand(name, &matches);
    free(name);
    if (matches.length == 0)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, "No files match ");
        sb_append(&message, specification);
        sb_append(&message, ".");
        strlist_add_owned(messages, sb_take(&message));
        strlist_free(&matches);
        return true;
    }
    for (int i = 0; i < matches.length; i++)
    {
        Document *document = document_list_open(self, matches.data[i], folder, &new_file, messages, error);
        if (document == NULL)
        {
            strlist_free(&matches);
            return false;
        }
        ptrlist_add(opened, document);
    }
    strlist_free(&matches);
    return true;
}

void document_list_remove(DocumentList *self, Document *document)
{
    ptrlist_remove_at(&self->documents, ptrlist_index_of(&self->documents, document));
}

Document *document_list_neighbor(const DocumentList *self, const Document *document, int step)
{
    int count = self->documents.length;
    int index = (ptrlist_index_of(&self->documents, document) + step + count) % count;
    return self->documents.data[index];
}

void document_list_in_list_order(const DocumentList *self, Document *first, PointerList *ordered)
{
    ptrlist_add(ordered, first);
    for (int i = 0; i < self->documents.length; i++)
    {
        if (self->documents.data[i] != first)
            ptrlist_add(ordered, self->documents.data[i]);
    }
}

void document_list_modified(const DocumentList *self, PointerList *modified)
{
    for (int i = 0; i < self->documents.length; i++)
    {
        Document *document = self->documents.data[i];
        if (document_is_modified(document))
            ptrlist_add(modified, document);
    }
}
