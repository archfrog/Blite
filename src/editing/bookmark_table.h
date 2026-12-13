#ifndef BLITE_BOOKMARK_TABLE_H
#define BLITE_BOOKMARK_TABLE_H

#include "documents/document.h"

#define BOOKMARK_COUNT 10

/* A dropped bookmark (Alt+0..9). */
typedef struct Bookmark
{
    Document *document; /* NULL: not set */
    int line;
    int column;
} Bookmark;

/* The ten bookmarks, numbered 1..10 (Alt+1..9, Alt+0 = 10). */
typedef struct BookmarkTable
{
    Bookmark bookmarks[BOOKMARK_COUNT];
} BookmarkTable;

void bookmark_table_init(BookmarkTable *table);
void bookmark_table_set(BookmarkTable *table, int number, Document *document, int line, int column);
/* The bookmark, or NULL if it is not set. */
Bookmark *bookmark_table_get(BookmarkTable *table, int number);
void bookmark_table_remove_document(BookmarkTable *table, const Document *document);
void bookmark_table_adjust_lines(BookmarkTable *table, const Document *document, int line, int delta);

#endif
