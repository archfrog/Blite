#ifndef BLITE_DOCUMENT_HOST_H
#define BLITE_DOCUMENT_HOST_H

#include "cursor_position.h"

struct Document;

/* What a document needs from the editor that owns it (an interface). */
typedef struct DocumentHost
{
    void *context;
    /* Changes with the same non-zero sequence number are undone together. */
    int (*command_sequence)(void *context);
    /* The cursor position when the current command started (restored by undo). */
    CursorPosition (*command_start_cursor)(void *context);
    /* Lines were inserted (delta > 0) or removed (delta < 0) after `line`. */
    void (*lines_changed)(void *context, struct Document *document, int line, int delta);
} DocumentHost;

#endif
