#include "bookmark_table.h"

#include "line_shift.h"

void bookmark_table_init(BookmarkTable *table)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        table->bookmarks[i].document = NULL;
        table->bookmarks[i].line = 0;
        table->bookmarks[i].column = 0;
    }
}

void bookmark_table_set(BookmarkTable *table, int number, Document *document, int line, int column)
{
    Bookmark *bookmark = &table->bookmarks[number - 1];
    bookmark->document = document;
    bookmark->line = line;
    bookmark->column = column;
}

Bookmark *bookmark_table_get(BookmarkTable *table, int number)
{
    if (number < 1 || number > BOOKMARK_COUNT)
    {
        return NULL;
    }
    Bookmark *bookmark = &table->bookmarks[number - 1];
    return bookmark->document != NULL ? bookmark : NULL;
}

void bookmark_table_remove_document(BookmarkTable *table, const Document *document)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        if (table->bookmarks[i].document == document)
        {
            table->bookmarks[i].document = NULL;
        }
    }
}

void bookmark_table_adjust_lines(BookmarkTable *table, const Document *document, int line, int delta)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        Bookmark *bookmark = &table->bookmarks[i];
        if (bookmark->document == document)
        {
            bookmark->line = line_shift_apply(bookmark->line, line, delta);
        }
    }
}
