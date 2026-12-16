#ifndef BLITE_SCREEN_H
#define BLITE_SCREEN_H

#include "foundation/string_list.h"
#include "terminals/terminal.h"

/*
 * A double-buffered character screen: everything is drawn into cells, and
 * flush sends only the cells that changed since the last flush. Colors are
 * escape sequences registered once and referred to by a byte index.
 */
typedef struct Screen Screen;

/* `sequences`: the theme's escape sequences in color_attributes.h order. */
Screen *screen_new(const StringList *sequences);
void screen_free(Screen *screen);
/* Replaces all colors (another theme); colors added by screen_add_attribute are forgotten. */
void screen_set_colors(Screen *screen, const StringList *sequences);
/* Registers an escape sequence and returns its index (COLOR_TEXT if the table is full). */
unsigned char screen_add_attribute(Screen *screen, const char *sequence);
/*
 * Registers `attribute`'s sequence followed by `overlay` (such as a background of its own) and returns its index;
 * `fallback` if the table is full.
 */
unsigned char screen_add_overlay_attribute(Screen *screen, unsigned char attribute, const char *overlay, unsigned char fallback);

int screen_width(const Screen *screen);
int screen_height(const Screen *screen);
void screen_resize(Screen *screen, int width, int height);
/* The next flush repaints everything. */
void screen_invalidate(Screen *screen);
void screen_clear(Screen *screen, unsigned char attribute);

void screen_set_cursor(Screen *screen, int x, int y);
void screen_set_cursor_visible(Screen *screen, int visible);
void screen_set_overstrike_cursor(Screen *screen, int overstrike);
/* For the Linux console: the cell under the cursor is redrawn with `codes` (e.g. "1;37"; "" to leave it). */
void screen_set_bright_cursor_cell(Screen *screen, int enabled);
void screen_set_cursor_cell_codes(Screen *screen, const char *codes);

void screen_set(Screen *screen, int x, int y, int character, unsigned char attribute);
void screen_add_combining(Screen *screen, int x, int y, int character);
void screen_set_attribute(Screen *screen, int x, int y, unsigned char attribute);
/* The color of a cell (COLOR_TEXT outside the screen). */
unsigned char screen_attribute_at(const Screen *screen, int x, int y);
/* True if the cell holds the right half of a wide character. */
int screen_is_wide_right_half(const Screen *screen, int x, int y);
/* Draws UTF-8 text, at most max_width cells; returns the cells used. */
int screen_text(Screen *screen, int x, int y, const char *text, unsigned char attribute, int max_width);
/* Like screen_text, each character with its own color (0 or missing: `attribute`). */
int screen_colored_text(Screen *screen, int x, int y, const char *text, const unsigned char *colors, int color_count,
                        unsigned char attribute, int max_width);
void screen_fill(Screen *screen, int x, int y, int width, int character, unsigned char attribute);
void screen_flush(Screen *screen, Terminal *terminal);

#endif
