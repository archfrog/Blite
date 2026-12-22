#ifndef BLITE_SHARED_CLIPBOARD_H
#define BLITE_SHARED_CLIPBOARD_H

#include <stdbool.h>

#include "editing/scrap.h"
#include "terminals/terminal.h"

/*
 * Keeps Blite's scrap and the system's clipboard the same: what is copied in Blite goes to the clipboard, and text that another
 * program has put there since becomes the scrap. If the clipboard cannot be reached, the terminal is asked to set it (OSC 52),
 * which also works over SSH, but Blite can't tell whether it did, and can't read it that way.
 */
typedef struct SharedClipboard
{
    Terminal *terminal;       /* not owned */
    char *known_text;         /* the clipboard's text when the scrap was last the newest; owned, NULL if it had none */
    long long last_look;      /* when the clipboard was last written or read */
    bool has_looked;
} SharedClipboard;

void shared_clipboard_init(SharedClipboard *self, Terminal *terminal);
void shared_clipboard_free(SharedClipboard *self);
/* Puts a new scrap on the clipboard. */
void shared_clipboard_put(SharedClipboard *self, const Scrap *scrap);
/* The clipboard's text as a scrap (the caller's), if another program has changed it since the last time; NULL if not. */
Scrap *shared_clipboard_take_newer(SharedClipboard *self);

#endif
