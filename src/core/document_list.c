#include "document_list.h"

#include <stdlib.h>

#include "file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"
#include "sessions/session.h"
#include "wildcards.h"

DocumentList *document_list_new(DocumentHost *host, SyntaxHighlighter *highlighter, const EditorSettings *settings)
{
    DocumentList *list = mem_zalloc(sizeof(DocumentList));
    ptrlist_init(&list->documents);
    list->host = host;
    list->highlighter = highlighter;
    list->settings = settings;
    return list;
}

static void free_document(void *document)
{
    document_free(document);
}

void document_list_free(DocumentList *list)
{
    if (list == NULL)
    {
        return;
    }
    ptrlist_clear_with(&list->documents, free_document);
    ptrlist_free(&list->documents);
    free(list);
}

int document_list_count(const DocumentList *list)
{
    return list->documents.length;
}

Document *document_list_get(const DocumentList *list, int index)
{
    return list->documents.data[index];
}

int document_list_index_of(const DocumentList *list, const Document *document)
{
    return ptrlist_index_of(&list->documents, document);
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

Document *document_list_create_empty(DocumentList *list)
{
    Document *document = document_new(list->host, list->settings->tab_width, list->settings->use_tabs);
    syntax_highlighter_attach(list->highlighter, document);
    ptrlist_add(&list->documents, document);
    return document;
}

Document *document_list_find(const DocumentList *list, const char *file_name)
{
    char *path = fs_full_path(file_name);
    Document *found = NULL;
    for (int i = 0; i < list->documents.length && found == NULL; i++)
    {
        Document *document = list->documents.data[i];
        const char *full = document_full_path(document);
        if (full[0] != '\0' && file_names_same_path(full, path))
        {
            found = document;
        }
    }
    free(path);
    return found;
}

Document *document_list_open(DocumentList *list, const char *file_name, int *new_file, char **error)
{
    *new_file = 0;
    Document *open = document_list_find(list, file_name);
    if (open != NULL)
    {
        return open;
    }
    Document *document = document_new(list->host, list->settings->tab_width, list->settings->use_tabs);
    const char *reason = NULL;
    if (document_load(document, file_name, &reason) != 0)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append(&message, file_name);
        sb_append(&message, ": ");
        sb_append(&message, reason);
        *error = sb_take(&message);
        document_free(document);
        return NULL;
    }
    syntax_highlighter_attach(list->highlighter, document);
    if (list->session != NULL)
    {
        session_restore_position(list->session, document);
    }
    ptrlist_add(&list->documents, document);
    *new_file = document_is_new(document);
    return document;
}

int document_list_open_matching(DocumentList *list, const char *specification, PointerList *opened, StringList *messages, char **error)
{
    char *name = file_names_expand_home(specification);
    int new_file;
    if (!wildcards_has_wildcards(name) || fs_file_exists(name))
    {
        Document *document = document_list_open(list, name, &new_file, error);
        if (document == NULL)
        {
            free(name);
            return 0;
        }
        ptrlist_add(opened, document);
        if (new_file)
        {
            strlist_add_owned(messages, document_list_new_file_message(name));
        }
        free(name);
        return 1;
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
        return 1;
    }
    for (int i = 0; i < matches.length; i++)
    {
        Document *document = document_list_open(list, matches.data[i], &new_file, error);
        if (document == NULL)
        {
            strlist_free(&matches);
            return 0;
        }
        ptrlist_add(opened, document);
    }
    strlist_free(&matches);
    return 1;
}

Document *document_list_remove(DocumentList *list, Document *document)
{
    int index = ptrlist_index_of(&list->documents, document);
    ptrlist_remove_at(&list->documents, index);
    return list->documents.data[index % list->documents.length];
}

Document *document_list_neighbor(const DocumentList *list, const Document *document, int step)
{
    int count = list->documents.length;
    int index = (ptrlist_index_of(&list->documents, document) + step + count) % count;
    return list->documents.data[index];
}

void document_list_in_list_order(const DocumentList *list, Document *first, PointerList *ordered)
{
    ptrlist_add(ordered, first);
    for (int i = 0; i < list->documents.length; i++)
    {
        if (list->documents.data[i] != first)
        {
            ptrlist_add(ordered, list->documents.data[i]);
        }
    }
}

void document_list_modified(const DocumentList *list, PointerList *modified)
{
    for (int i = 0; i < list->documents.length; i++)
    {
        Document *document = list->documents.data[i];
        if (document_is_modified(document))
        {
            ptrlist_add(modified, document);
        }
    }
}
