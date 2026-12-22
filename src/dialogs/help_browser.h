#ifndef BLITE_HELP_BROWSER_H
#define BLITE_HELP_BROWSER_H

#include "core/editor.h"

/*
 * The help (Alt+H), as in BRIEF: a menu of the manual's pages, then a menu of the chosen page's sections, then the section in a
 * HelpViewer. "Key-specific help" asks for a key and shows the section that describes it. Esc and Keypad minus go back a menu.
 */
typedef struct HelpBrowser HelpBrowser;

HelpBrowser *help_browser_new(Editor *editor);
void help_browser_free(HelpBrowser *self);
/* Shows the help menu until the user leaves the help. */
void help_browser_show(HelpBrowser *self);

#endif
