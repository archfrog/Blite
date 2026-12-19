#ifndef BLITE_CLIPBOARD_H
#define BLITE_CLIPBOARD_H

#include <stddef.h>

/*
 * The system's clipboard, as UTF-8 text. On Windows through the system's own functions; elsewhere through wl-copy and wl-paste
 * (Wayland) or xclip (X11), if they are installed and there is a desktop to use them with.
 */

/* Replaces the clipboard's contents; lines end with '\n'. Returns 1, or 0 if the clipboard cannot be reached. */
int clipboard_write(const char *text, size_t length);
/* The clipboard's text (malloc'd), as the other program wrote it; NULL if there is none or the clipboard cannot be reached. */
char *clipboard_read(void);

#endif
