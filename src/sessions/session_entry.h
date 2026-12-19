#ifndef BLITE_SESSION_ENTRY_H
#define BLITE_SESSION_ENTRY_H

#include "documents/document.h"

/* A remembered file: its full path, where the cursor was and whether it was read-only. */
typedef struct SessionEntry
{
    char *full_path;
    int line;
    int column;
    int top_line;
    DocumentAccess access;
} SessionEntry;

/* A list of entries, owning their paths. */
typedef struct SessionEntryList
{
    SessionEntry *data;
    int length;
    int capacity;
} SessionEntryList;

void session_entry_list_init(SessionEntryList *list);
void session_entry_list_free(SessionEntryList *list);
void session_entry_list_clear(SessionEntryList *list);
/* Adds a copy of the entry. */
void session_entry_list_add(SessionEntryList *list, const char *full_path, int line, int column, int top_line,
                            DocumentAccess access);

#endif
