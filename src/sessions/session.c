#include "session.h"

#include <stdlib.h>
#include <string.h>

#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "platform/file_system.h"

#define MAX_REMEMBERED 200

static const char *header = "# BRIEF Lite session: open buffers and cursor positions for this folder.";

struct Session
{
    char *folder;
    SessionEntryList buffers;
    SessionEntryList positions;
    char *current_path;
};

static char *full_path_of(const Session *session, const char *stored_path)
{
    char *native = mem_strdup(stored_path);
    for (char *p = native; *p != '\0'; p++)
    {
        if (*p == '/')
        {
            *p = fs_separator();
        }
    }
    char *joined = fs_is_rooted(native) ? mem_strdup(native) : fs_join(session->folder, native);
    char *full = fs_full_path(joined);
    free(joined);
    free(native);
    return full;
}

static char *stored_path_of(const Session *session, const char *full_path)
{
    char *relative = fs_relative_path(session->folder, full_path);
    for (char *p = relative; *p != '\0'; p++)
    {
        if (*p == fs_separator())
        {
            *p = '/';
        }
    }
    return relative;
}

/* Parses a whole decimal int; returns 0 if the text is not one. */
static int parse_int(const char *text, int *value)
{
    char *end;
    long parsed = strtol(text, &end, 10);
    if (text[0] == '\0' || *end != '\0')
    {
        return 0;
    }
    *value = (int)parsed;
    return 1;
}

static void read_line(Session *session, const char *line)
{
    if (line[0] == '#')
    {
        return;
    }
    StringList fields;
    strlist_init(&fields);
    const char *start = line;
    for (const char *p = line;; p++)
    {
        if (*p == '\t' || *p == '\0')
        {
            strlist_add_owned(&fields, mem_strndup(start, (size_t)(p - start)));
            if (*p == '\0')
            {
                break;
            }
            start = p + 1;
        }
    }
    if (fields.length == 2 && strcmp(fields.data[0], "current") == 0)
    {
        free(session->current_path);
        session->current_path = full_path_of(session, fields.data[1]);
    }
    else if (fields.length == 5)
    {
        int cursor_line;
        int column;
        int top_line;
        if (parse_int(fields.data[2], &cursor_line) && parse_int(fields.data[3], &column) && parse_int(fields.data[4], &top_line))
        {
            char *path = full_path_of(session, fields.data[1]);
            if (strcmp(fields.data[0], "buffer") == 0)
            {
                session_entry_list_add(&session->buffers, path, cursor_line, column, top_line);
                session_entry_list_add(&session->positions, path, cursor_line, column, top_line);
            }
            else if (strcmp(fields.data[0], "position") == 0)
            {
                session_entry_list_add(&session->positions, path, cursor_line, column, top_line);
            }
            free(path);
        }
    }
    strlist_free(&fields);
}

static char *session_path(const Session *session)
{
    return fs_join(session->folder, SESSION_FILE_NAME);
}

Session *session_load(const char *folder)
{
    Session *session = mem_zalloc(sizeof(Session));
    session->folder = mem_strdup(folder);
    session->current_path = mem_strdup("");
    session_entry_list_init(&session->buffers);
    session_entry_list_init(&session->positions);
    char *path = session_path(session);
    size_t length;
    char *text = fs_file_exists(path) ? fs_read_all(path, &length) : NULL;
    free(path);
    if (text == NULL)
    {
        return session; /* start with an empty session */
    }
    size_t start = 0;
    for (size_t i = 0; i <= length; i++)
    {
        if (i == length || text[i] == '\n' || text[i] == '\r')
        {
            if (!(i == length && start == length))
            {
                char *line = mem_strndup(text + start, i - start);
                read_line(session, line);
                free(line);
            }
            if (i < length && text[i] == '\r' && i + 1 < length && text[i + 1] == '\n')
            {
                i++;
            }
            start = i + 1;
        }
    }
    free(text);
    return session;
}

void session_free(Session *session)
{
    if (session == NULL)
    {
        return;
    }
    free(session->folder);
    free(session->current_path);
    session_entry_list_free(&session->buffers);
    session_entry_list_free(&session->positions);
    free(session);
}

const SessionEntryList *session_buffers(const Session *session)
{
    return &session->buffers;
}

const char *session_current_path(const Session *session)
{
    return session->current_path;
}

static const SessionEntry *find(const Session *session, const char *full_path)
{
    for (int i = 0; i < session->positions.length; i++)
    {
        if (file_names_same_path(session->positions.data[i].full_path, full_path))
        {
            return &session->positions.data[i];
        }
    }
    return NULL;
}

void session_restore_position(const Session *session, Document *document)
{
    if (document_full_path(document)[0] == '\0')
    {
        return;
    }
    const SessionEntry *entry = find(session, document_full_path(document));
    if (entry != NULL)
    {
        document_set_saved_cursor(document, cursor_position(entry->line, entry->column));
        document_set_saved_top_line(document, entry->top_line);
    }
}

void session_update(Session *session, const PointerList *documents, const Document *current)
{
    session_entry_list_clear(&session->buffers);
    free(session->current_path);
    session->current_path = mem_strdup("");
    SessionEntryList updated;
    session_entry_list_init(&updated);
    for (int i = 0; i < documents->length; i++)
    {
        Document *document = documents->data[i];
        const char *path = document_full_path(document);
        if (path[0] == '\0' || !fs_file_exists(path))
        {
            continue; /* unnamed buffers and files never saved are not remembered */
        }
        CursorPosition cursor = document_saved_cursor(document);
        int top = document_saved_top_line(document);
        session_entry_list_add(&session->buffers, path, cursor.line, cursor.column, top);
        session_entry_list_add(&updated, path, cursor.line, cursor.column, top);
        if (document == current)
        {
            free(session->current_path);
            session->current_path = mem_strdup(path);
        }
    }
    /* Keep the positions of files that are no longer open, most recent first. */
    for (int i = 0; i < session->positions.length; i++)
    {
        if (updated.length >= MAX_REMEMBERED)
        {
            break;
        }
        const SessionEntry *old = &session->positions.data[i];
        int already_kept = 0;
        for (int j = 0; j < updated.length; j++)
        {
            if (file_names_same_path(updated.data[j].full_path, old->full_path))
            {
                already_kept = 1;
                break;
            }
        }
        if (!already_kept)
        {
            session_entry_list_add(&updated, old->full_path, old->line, old->column, old->top_line);
        }
    }
    session_entry_list_free(&session->positions);
    session->positions = updated;
}

static void append_entry(const Session *session, StringBuilder *text, const char *kind, const SessionEntry *entry)
{
    char *stored = stored_path_of(session, entry->full_path);
    sb_append_format(text, "%s\t%s\t%d\t%d\t%d\n", kind, stored, entry->line, entry->column, entry->top_line);
    free(stored);
}

void session_save(const Session *session)
{
    StringBuilder text;
    sb_init(&text);
    sb_append(&text, header);
    sb_append_char(&text, '\n');
    if (session->current_path[0] != '\0')
    {
        char *stored = stored_path_of(session, session->current_path);
        sb_append_format(&text, "current\t%s\n", stored);
        free(stored);
    }
    for (int i = 0; i < session->buffers.length; i++)
    {
        append_entry(session, &text, "buffer", &session->buffers.data[i]);
    }
    for (int i = session->buffers.length; i < session->positions.length; i++)
    {
        append_entry(session, &text, "position", &session->positions.data[i]);
    }
    char *path = session_path(session);
    fs_write_all(path, text.data != NULL ? text.data : "", text.length); /* never fail because of the session */
    free(path);
    sb_free(&text);
}
