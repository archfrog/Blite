#ifndef BLITE_POPUP_LIST_H
#define BLITE_POPUP_LIST_H

#include <stdbool.h>

#include "core/editor.h"
#include "dialogs/list_filter.h"
#include "foundation/string_list.h"

/* What a popup's key handler decides: close the list or not, and the new selection. */
typedef struct PopupResponse
{
    bool close;
    int selection;
    bool shows_other_items; /* The items are now other ones (a folder was opened): the list scrolls back to the top. */
} PopupResponse;

PopupResponse popup_response(bool close, int selection);
/* Stays open with other items than before, from the top of the list, with `selection` selected. */
PopupResponse popup_response_other_items(int selection);

/* Fills `items` with the lines to show; called again after each key. */
typedef void (*PopupItems)(void *context, StringList *items);
/* Handles a key that is not a list navigation key. */
typedef PopupResponse (*PopupHandler)(void *context, const InputEvent *input, int selection);

/*
 * Lets a popup show its items in their own colors (the routine list uses
 * the buffer's syntax colors) instead of the popup colors (an interface).
 */
typedef struct PopupColoring
{
    void *context;
    unsigned char background_attribute;
    unsigned char frame_attribute;
    /* The color of each character of an item (0 = background); *colors is owned by the coloring. */
    void (*colors_of)(void *context, int index, const unsigned char **colors, int *count);
} PopupColoring;

/* A framed list in the middle of the screen (help, buffer list, routines) scrolled with the arrow keys. */
typedef struct PopupList
{
    Editor *editor;
    char *title;  /* of the list being shown; owned, NULL when none is */
    char *filter; /* the text typed to filter the list being shown; owned, NULL when it has no filter */
} PopupList;

PopupList *popup_list_new(Editor *editor);
void popup_list_free(PopupList *self);
/*
 * Shows the list until Esc or until the handler closes it. Navigation keys
 * move the selection; other keys go to the handler. `coloring` may be NULL.
 * The list is as wide as its items and title need, at least 20 columns and at most the screen's width.
 */
void popup_list_show(PopupList *self, const char *title, PopupItems items, int selection, const char *hint,
                     PopupHandler handler, void *context, const PopupColoring *coloring);
/* Changes the title of the list being shown; for its handler. */
void popup_list_set_title(PopupList *self, const char *title);
/*
 * Makes the next list, or the one being shown, a list that typing filters (the routine list), with `filter` the text typed so
 * far, shown in the middle of the bottom of its frame. Such a list stays open when no item is left, so that Backspace can bring
 * them back, and it keeps the size it had with more items, so that it doesn't jump around while the user types. It is a plain
 * list again when it closes.
 */
void popup_list_set_filter(PopupList *self, const char *filter);
/*
 * For a list's handler after its filter has changed (list_filter_handle_key, list_filter_apply): shows the filter's text, and
 * keeps the item `selected` (an index among all items, or -1) selected if it is still shown, else selects the first one.
 */
PopupResponse popup_list_filter_changed(PopupList *self, const ListFilter *filter, int selected);
/* Fills a box with `fill` and draws a double frame around it in `frame`, with `title` in the middle of its top. */
void popup_list_draw_frame(Screen *screen, int x, int y, int width, int height, const char *title, unsigned char fill,
                           unsigned char frame);

#endif
