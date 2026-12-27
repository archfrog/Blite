#include "recovery_store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "platform/file_system.h"
#include "platform/process.h"
#include "platform/system_errors.h"

#define RECOVERY_FIRST_LINE "Blite recovery 1\n"
#define RECOVERY_SUFFIX ".recovery"
#define NAME_PART_LIMIT 40

/* A recovery file this process has written. */
typedef struct RecoveryEntry
{
    const Document *document; /* not owned; only compared, so a document that is gone is never followed */
    char *path;               /* owned: the recovery file */
    char *file_path;          /* owned: the document's full path when the entry was made, "" for none */
    int version;              /* document_version when the file was last written; -1 if it could not be */
} RecoveryEntry;

struct RecoveryStore
{
    char *folder;        /* owned; NULL for none */
    PointerList entries; /* RecoveryEntry *, owned */
    int next_number;     /* makes this process's file names unique */
};

RecoveryStore *recovery_store_new(const char *folder)
{
    RecoveryStore *self = mem_zalloc(sizeof(RecoveryStore));
    self->folder = folder != NULL ? mem_strdup(folder) : NULL;
    ptrlist_init(&self->entries);
    return self;
}

static void free_entry(RecoveryEntry *entry)
{
    free(entry->path);
    free(entry->file_path);
    free(entry);
}

void recovery_store_free(RecoveryStore *self)
{
    if (self == NULL)
        return;
    for (int i = 0; i < self->entries.length; i++)
        free_entry(self->entries.data[i]);
    ptrlist_free(&self->entries);
    free(self->folder);
    free(self);
}

static int entry_index(const RecoveryStore *self, const Document *document)
{
    for (int i = 0; i < self->entries.length; i++)
    {
        if (((RecoveryEntry *)self->entries.data[i])->document == document)
            return i;
    }
    return -1;
}

/* The full path that goes into the file: none for a buffer without a file, or a path the "key = value" lines can't hold. */
static const char *recorded_path(const Document *document)
{
    const char *path = document_file_name(document)[0] != '\0' ? document_disk_path(document) : "";
    return strpbrk(path, "\r\n") != NULL ? "" : path;
}

/* A new, unique recovery file name: the file's name (letters, digits, "." "_" "-" only), the process id and a number. */
static char *new_recovery_path(RecoveryStore *self, const Document *document)
{
    const char *path = recorded_path(document);
    const char *name = path[0] != '\0' ? fs_file_name(path) : "unnamed";
    char part[NAME_PART_LIMIT + 1];
    int length = 0;
    for (const char *c = name; *c != '\0' && length < NAME_PART_LIMIT; c++)
    {
        bool plain = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '.' || *c == '_' ||
                     *c == '-';
        part[length++] = plain ? *c : '_';
    }
    part[length] = '\0';
    char file_name[NAME_PART_LIMIT + 64];
    snprintf(file_name, sizeof(file_name), "%s-%lu-%d%s", length > 0 ? part : "unnamed", process_id(), ++self->next_number,
             RECOVERY_SUFFIX);
    return fs_join(self->folder, file_name);
}

static int write_entry(RecoveryStore *self, RecoveryEntry *entry, const Document *document)
{
    if (fs_create_private_folder(self->folder) != 0)
        return -1;
    StringBuilder data;
    sb_init(&data);
    sb_append(&data, RECOVERY_FIRST_LINE);
    sb_append_format(&data, "file = %s\n", entry->file_path);
    sb_append_format(&data, "process = %lu\n", process_id());
    sb_append_format(&data, "saved = %lld\n\n", (long long)time(NULL));
    document_encode_for_recovery(document, &data);
    int result = fs_save_file(entry->path, data.data, data.length);
    sb_free(&data);
    return result;
}

/* Forgets an entry and deletes its recovery file; a file that can't be deleted is reported, as nothing else would tell. */
static void remove_entry_at(RecoveryStore *self, int index)
{
    RecoveryEntry *entry = ptrlist_remove_at(&self->entries, index);
    if (fs_delete_file_if_present(entry->path) != 0)
    {
#ifdef _WIN32
        system_errors_add("DeleteFileW", __FILE__, __LINE__, fs_last_error(), entry->path);
#else
        system_errors_add("unlink", __FILE__, __LINE__, fs_last_error(), entry->path);
#endif
    }
    free_entry(entry);
}

/* True if the entry must be made again: the document has another file now. */
static bool has_moved(const RecoveryEntry *entry, const Document *document)
{
    return strcmp(entry->file_path, recorded_path(document)) != 0;
}

/*
 * Whether a document has changes to keep: it is modified, but not a buffer without a file that is empty, which holds nothing to
 * restore even after typing and deleting again, and would only be asked about at the next start.
 */
static bool needs_recovery(const Document *document)
{
    if (!document_is_modified(document))
        return false;
    bool is_empty = document_line_count(document) == 1 && document_line(document, 0)->length == 0;
    return !(is_empty && document_file_name(document)[0] == '\0');
}

int recovery_store_update(RecoveryStore *self, const PointerList *documents)
{
    if (self->folder == NULL)
        return 0;
    int failures = 0;
    for (int i = 0; i < documents->length; i++)
    {
        const Document *document = documents->data[i];
        int index = entry_index(self, document);
        if (!needs_recovery(document))
        {
            if (index >= 0)
                remove_entry_at(self, index);
            continue;
        }
        if (index >= 0 && has_moved(self->entries.data[index], document))
        {
            remove_entry_at(self, index);
            index = -1;
        }
        if (index < 0)
        {
            RecoveryEntry *entry = mem_zalloc(sizeof(RecoveryEntry));
            entry->document = document;
            entry->path = new_recovery_path(self, document);
            entry->file_path = mem_strdup(recorded_path(document));
            entry->version = -1;
            ptrlist_add(&self->entries, entry);
            index = self->entries.length - 1;
        }
        RecoveryEntry *entry = self->entries.data[index];
        if (entry->version == document_version(document))
            continue;
        if (write_entry(self, entry, document) == 0)
        {
            entry->version = document_version(document);
        }
        else
        {
            entry->version = -1;
            failures++;
        }
    }
    for (int i = self->entries.length - 1; i >= 0; i--)
    {
        if (ptrlist_index_of(documents, ((RecoveryEntry *)self->entries.data[i])->document) < 0)
            remove_entry_at(self, i);
    }
    return failures;
}

bool recovery_store_is_behind(const RecoveryStore *self, const PointerList *documents)
{
    if (self->folder == NULL)
        return false;
    for (int i = 0; i < documents->length; i++)
    {
        const Document *document = documents->data[i];
        int index = entry_index(self, document);
        const RecoveryEntry *entry = index >= 0 ? self->entries.data[index] : NULL;
        if (needs_recovery(document) ?
            entry == NULL || entry->version != document_version(document) || has_moved(entry, document) :
            entry != NULL)
            return true;
    }
    for (int i = 0; i < self->entries.length; i++)
    {
        if (ptrlist_index_of(documents, ((RecoveryEntry *)self->entries.data[i])->document) < 0)
            return true;
    }
    return false;
}

void recovery_store_forget(RecoveryStore *self, const Document *document)
{
    int index = entry_index(self, document);
    if (index >= 0)
        remove_entry_at(self, index);
}

void recovery_store_forget_all(RecoveryStore *self)
{
    while (self->entries.length > 0)
        remove_entry_at(self, self->entries.length - 1);
}

/* The value of `key` in the header (which ends at `end`), malloc'd; NULL if it is not there. */
static char *header_value(const char *header, const char *end, const char *key)
{
    size_t key_length = strlen(key);
    for (const char *line = header; line < end;)
    {
        const char *line_end = memchr(line, '\n', (size_t)(end - line));
        if (line_end == NULL)
            line_end = end;
        if ((size_t)(line_end - line) >= key_length + 3 && memcmp(line, key, key_length) == 0 &&
            memcmp(line + key_length, " = ", 3) == 0)
        {
            const char *value = line + key_length + 3;
            char *result = mem_alloc((size_t)(line_end - value) + 1);
            memcpy(result, value, (size_t)(line_end - value));
            result[line_end - value] = '\0';
            return result;
        }
        line = line_end + 1;
    }
    return NULL;
}

/* Reads a recovery file; NULL if it is not one, or can't be read. */
static RecoveredText *read_recovery_file(const char *path)
{
    size_t length;
    char *data = fs_read_all(path, &length);
    size_t first = strlen(RECOVERY_FIRST_LINE);
    if (data == NULL || length < first || memcmp(data, RECOVERY_FIRST_LINE, first) != 0)
    {
        free(data);
        return NULL;
    }
    const char *header = data + first;
    const char *end = NULL;
    for (const char *c = header; c + 1 < data + length; c++)
    {
        if (c[0] == '\n' && c[1] == '\n')
        {
            end = c + 1;
            break;
        }
    }
    char *file = end != NULL ? header_value(header, end, "file") : NULL;
    char *process = end != NULL ? header_value(header, end, "process") : NULL;
    char *saved = end != NULL ? header_value(header, end, "saved") : NULL;
    RecoveredText *result = NULL;
    if (file != NULL && process != NULL && saved != NULL)
    {
        const char *text = end + 1;
        size_t text_length = (size_t)(data + length - text);
        char *copy = mem_alloc(text_length + 1);
        memcpy(copy, text, text_length);
        unsigned long writer = strtoul(process, NULL, 10);
        result = recovered_text_new(mem_strdup(path), file, strtoll(saved, NULL, 10), copy, text_length);
        file = NULL;
        if (writer == process_id() || process_is_running(writer))
        {
            recovered_text_free(result); /* this Blite's own, or one that is still running: not left behind */
            result = NULL;
        }
    }
    free(file);
    free(process);
    free(saved);
    free(data);
    return result;
}

static bool is_recovery_file_name(const char *name)
{
    size_t length = strlen(name);
    size_t suffix = strlen(RECOVERY_SUFFIX);
    return length > suffix && strcmp(name + length - suffix, RECOVERY_SUFFIX) == 0;
}

static bool same_file(const char *recorded, const char *file_path)
{
    if (recorded[0] == '\0' || file_path[0] == '\0')
        return recorded[0] == '\0' && file_path[0] == '\0';
    return file_names_same_path(recorded, file_path);
}

void recovery_store_find(const RecoveryStore *self, const char *file_path, PointerList *found)
{
    if (self->folder == NULL)
        return;
    StringList names;
    strlist_init(&names);
    fs_list_directory(self->folder, false, &names);
    for (int i = 0; i < names.length; i++)
    {
        if (!is_recovery_file_name(names.data[i]))
            continue;
        char *path = fs_join(self->folder, names.data[i]);
        RecoveredText *recovered = read_recovery_file(path);
        free(path);
        if (recovered == NULL || !same_file(recovered->file_path, file_path))
        {
            recovered_text_free(recovered);
            continue;
        }
        int at = 0;
        while (at < found->length && ((RecoveredText *)found->data[at])->saved >= recovered->saved)
            at++;
        ptrlist_insert(found, at, recovered);
    }
    strlist_free(&names);
}

int recovery_store_delete(const RecoveredText *found)
{
    return fs_delete_file_if_present(found->recovery_path);
}

void recovery_store_adopt(RecoveryStore *self, const Document *document, const RecoveredText *found)
{
    recovery_store_forget(self, document);
    RecoveryEntry *entry = mem_zalloc(sizeof(RecoveryEntry));
    entry->document = document;
    entry->path = mem_strdup(found->recovery_path);
    entry->file_path = mem_strdup(recorded_path(document));
    entry->version = -1;
    ptrlist_add(&self->entries, entry);
}
