#ifndef BLITE_COLOR_ATTRIBUTES_H
#define BLITE_COLOR_ATTRIBUTES_H

/*
 * The fixed screen colors, as indexes into the screen's list of escape
 * sequences (a theme supplies them in this order). Syntax colors are added
 * after these with screen_add_attribute.
 */
enum
{
    COLOR_TEXT = 0,
    COLOR_BLOCK = 1,
    COLOR_TITLE = 2,
    COLOR_CURRENT_TITLE = 3,
    COLOR_SEPARATOR = 4,
    COLOR_STATUS = 5,
    COLOR_ERROR = 6,
    COLOR_SEARCH_MATCH = 7,
    COLOR_POPUP = 8,
    COLOR_POPUP_SELECTION = 9,
    COLOR_CONTROL_CHARACTER = 10,
    COLOR_VIRTUAL_SPACE = 11,
    COLOR_RULER = 12,
    COLOR_TAB = 13,
    COLOR_CURRENT_LINE = 14, /* Only its 256-color background is used. */
    COLOR_HELP_HEADING = 15, /* The help's headings and strong text, on the popup's background. */
    COLOR_HELP_CODE = 16,
    COLOR_HELP_LINK = 17,
    COLOR_ROUTINE_NAME = 18, /* The names in the routine list (Ctrl+G): a little brighter than the text. */
    COLOR_CURRENT_TITLE_NAME = 19, /* The current window's title (its path), yellow as BRIEF's "selected title color" could be */
    COLOR_ATTRIBUTE_COUNT = 20,
};

#endif
