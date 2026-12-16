#ifndef BLITE_SESSION_BOOKMARK_H
#define BLITE_SESSION_BOOKMARK_H

/* A bookmark (Alt+0..9) as a session remembers it: the file and the position (0-based). */
typedef struct SessionBookmark
{
    char *full_path;  /* owned; NULL: the bookmark is not set */
    int line;
    int column;
} SessionBookmark;

#endif
