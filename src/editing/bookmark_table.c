#include "bookmark_table.h"

#include "line_shift.h"

void bookmark_table_init(BookmarkTable *self)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        self->bookmarks[i].document = NULL;
        self->bookmarks[i].line = 0;
        self->bookmarks[i].column = 0;
    }
}

void bookmark_table_set(BookmarkTable *self, int number, Document *document, int line, int column)
{
    Bookmark *bookmark = &self->bookmarks[number - 1];
    bookmark->document = document;
    bookmark->line = line;
    bookmark->column = column;
}

Bookmark *bookmark_table_get(BookmarkTable *self, int number)
{
    if (number < 1 || number > BOOKMARK_COUNT)
    {
        return NULL;
    }
    Bookmark *bookmark = &self->bookmarks[number - 1];
    return bookmark->document != NULL ? bookmark : NULL;
}

void bookmark_table_remove_document(BookmarkTable *self, const Document *document)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        if (self->bookmarks[i].document == document)
        {
            self->bookmarks[i].document = NULL;
        }
    }
}

void bookmark_table_adjust_lines(BookmarkTable *self, const Document *document, int line, int delta)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        Bookmark *bookmark = &self->bookmarks[i];
        if (bookmark->document == document)
        {
            bookmark->line = line_shift_apply(bookmark->line, line, delta);
        }
    }
}
