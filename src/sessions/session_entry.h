#ifndef BLITE_SESSION_ENTRY_H
#define BLITE_SESSION_ENTRY_H

/* A remembered file: its full path and where the cursor was. */
typedef struct SessionEntry
{
    char *full_path;
    int line;
    int column;
    int top_line;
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
void session_entry_list_add(SessionEntryList *list, const char *full_path, int line, int column, int top_line);
/* Inserts a copy of the entry at `index` (0..length). */
void session_entry_list_insert(SessionEntryList *list, int index, const char *full_path, int line, int column, int top_line);
void session_entry_list_remove_at(SessionEntryList *list, int index);

#endif
