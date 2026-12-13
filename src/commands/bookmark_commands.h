#ifndef BLITE_BOOKMARK_COMMANDS_H
#define BLITE_BOOKMARK_COMMANDS_H

#include "core/editor.h"

/* Bookmarks: drop with Alt+1..Alt+9 and Alt+0 (bookmark 10), jump with Alt+J. */
typedef struct BookmarkCommands
{
    Editor *editor;
} BookmarkCommands;

BookmarkCommands *bookmark_commands_new(Editor *editor);
void bookmark_commands_free(BookmarkCommands *commands);
void bookmark_commands_register(BookmarkCommands *commands, Keymap *keymap);

void bookmarks_drop(BookmarkCommands *commands, int number);
void bookmarks_jump(void *context);

#endif
