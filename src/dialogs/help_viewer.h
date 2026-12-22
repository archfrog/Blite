#ifndef BLITE_HELP_VIEWER_H
#define BLITE_HELP_VIEWER_H

#include "core/editor.h"
#include "help/manual.h"

/* How the user left a page of help. */
typedef enum HelpViewerExit
{
    HELP_VIEWER_CLOSE, /* Esc: leave the help */
    HELP_VIEWER_MENU,  /* Keypad minus, or Backspace on the first page: back to the menu the page came from */
} HelpViewerExit;

/*
 * Shows topics of the manual in a popup, as BRIEF's help did: scrolled with the arrows, PgUp, PgDn, Home and End. Tab and
 * Shift+Tab select links, Enter follows the selected one, and Backspace goes back. Alt+H lists the keys the topic describes.
 */
typedef struct HelpViewer HelpViewer;

HelpViewer *help_viewer_new(Editor *editor);
void help_viewer_free(HelpViewer *self);
/* Shows `topic` of `manual` until the user leaves it. */
HelpViewerExit help_viewer_show(HelpViewer *self, const Manual *manual, HelpTopic topic);

#endif
