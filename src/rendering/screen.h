#ifndef BLITE_SCREEN_H
#define BLITE_SCREEN_H

#include <stdbool.h>

#include "foundation/rune.h"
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
void screen_free(Screen *self);
/* Replaces all colors (another theme); colors added by screen_add_attribute are forgotten. */
void screen_set_colors(Screen *self, const StringList *sequences);
/* Registers an escape sequence and returns its index (COLOR_TEXT if the table is full). */
unsigned char screen_add_attribute(Screen *self, const char *sequence);
/*
 * Registers `attribute`'s sequence followed by `overlay` (such as a background of its own) and returns its index;
 * `fallback` if the table is full.
 */
unsigned char screen_add_overlay_attribute(Screen *self, unsigned char attribute, const char *overlay, unsigned char fallback);

int screen_width(const Screen *self);
int screen_height(const Screen *self);
void screen_resize(Screen *self, int width, int height);
/* The next flush repaints everything. */
void screen_invalidate(Screen *self);
void screen_clear(Screen *self, unsigned char attribute);

void screen_set_cursor(Screen *self, int x, int y);
void screen_set_cursor_visible(Screen *self, int visible);
void screen_set_cursor_shape(Screen *self, CursorShape shape);
/* `colors`: the cursor's color on each part of the screen, such as "#ffffff", in color_attributes.h order; the first elsewhere. */
void screen_set_cursor_colors(Screen *self, const StringList *colors);
/*
 * For the Linux console: the cell under the cursor is redrawn with `codes` (e.g. "1;37"; "" to leave it), except where the
 * cursor has another color than on the text.
 */
void screen_set_bright_cursor_cell(Screen *self, bool enabled);
void screen_set_cursor_cell_codes(Screen *self, const char *codes);

void screen_set(Screen *self, int x, int y, rune character, unsigned char attribute);
void screen_add_combining(Screen *self, int x, int y, rune character);
void screen_set_attribute(Screen *self, int x, int y, unsigned char attribute);
/* The color of a cell (COLOR_TEXT outside the screen). */
unsigned char screen_attribute_at(const Screen *self, int x, int y);
/* True if the cell holds the right half of a wide character. */
bool screen_is_wide_right_half(const Screen *self, int x, int y);
/* Draws UTF-8 text, at most max_width cells; returns the cells used. */
int screen_text(Screen *self, int x, int y, const char *text, unsigned char attribute, int max_width);
/* Like screen_text, each character with its own color (0 or missing: `attribute`). */
int screen_colored_text(Screen *self, int x, int y, const char *text, const unsigned char *colors, int color_count,
                        unsigned char attribute, int max_width);
void screen_fill(Screen *self, int x, int y, int width, rune character, unsigned char attribute);
void screen_flush(Screen *self, Terminal *terminal);

#endif
