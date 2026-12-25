#ifndef BLITE_SESSION_ENTRY_H
#define BLITE_SESSION_ENTRY_H

#include <stdbool.h>

#include "characters/tab_stops.h"
#include "documents/document.h"

/*
 * A remembered file: its full path, where the cursor was, whether it was read-only, whether typing wrapped its lines, and the tab
 * stops the user chose for it.
 */
typedef struct SessionEntry
{
    char *full_path; /* owned in a list */
    int line;
    int column;
    int top_line;
    DocumentAccess access;
    bool wraps;
    int wrap_margin; /* 0: the margin follows the ruler (see document_wrap_margin) */
    bool has_tab_stops; /* F10 tabs or tab_width was used: tab_stops holds them; else --tab-width's */
    TabStops tab_stops;
} SessionEntry;

/* A list of entries, owning their paths. */
typedef struct SessionEntryList
{
    SessionEntry *data;
    int length;
    int capacity;
} SessionEntryList;

void session_entry_list_init(SessionEntryList *self);
void session_entry_list_free(SessionEntryList *self);
void session_entry_list_clear(SessionEntryList *self);
/* Adds a copy of the entry, with a copy of its path. */
void session_entry_list_add(SessionEntryList *self, const SessionEntry *entry);

#endif
