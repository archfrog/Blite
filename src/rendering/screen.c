#include "screen.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "color_attributes.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_map.h"
#include "foundation/utf8.h"
#include "screen_cell.h"

#define MAX_ATTRIBUTES 255

struct Screen
{
    StringList attributes;
    StringMap *attribute_index; /* sequence -> index + 1 (as a pointer-sized integer) */
    ScreenCell *cells;
    ScreenCell *shown;
    int width;
    int height;
    bool redraw_everything;
    bool cursor_shape_sent;
    CursorShape shape_sent;
    int cursor_x;
    int cursor_y;
    int cursor_visible;
    CursorShape cursor_shape;
    bool bright_cursor_cell;
    char cursor_cell_codes[16];
    StringList cursor_colors;
    const char *cursor_color_sent; /* one of cursor_colors, or NULL */
};

static ScreenCell unknown_cell(void)
{
    return screen_cell(-1, 0);
}

Screen *screen_new(const StringList *sequences)
{
    Screen *self = mem_zalloc(sizeof(Screen));
    strlist_init(&self->attributes);
    strlist_init(&self->cursor_colors);
    self->attribute_index = strmap_new();
    strcpy(self->cursor_cell_codes, "1;37");
    screen_set_colors(self, sequences);
    return self;
}

void screen_free(Screen *self)
{
    if (self == NULL)
    {
        return;
    }
    strlist_free(&self->attributes);
    strlist_free(&self->cursor_colors);
    strmap_free(self->attribute_index);
    free(self->cells);
    free(self->shown);
    free(self);
}

void screen_set_colors(Screen *self, const StringList *sequences)
{
    strlist_clear(&self->attributes);
    strmap_free(self->attribute_index);
    self->attribute_index = strmap_new();
    for (int i = 0; i < sequences->length; i++)
    {
        strlist_add(&self->attributes, sequences->data[i]);
        if (!strmap_contains(self->attribute_index, sequences->data[i]))
        {
            strmap_set(self->attribute_index, sequences->data[i], (void *)(size_t)(i + 1));
        }
    }
    screen_invalidate(self);
}

unsigned char screen_add_attribute(Screen *self, const char *sequence)
{
    size_t found = (size_t)strmap_get(self->attribute_index, sequence);
    if (found != 0)
    {
        return (unsigned char)(found - 1);
    }
    if (self->attributes.length >= MAX_ATTRIBUTES)
    {
        return COLOR_TEXT;
    }
    strlist_add(&self->attributes, sequence);
    int index = self->attributes.length - 1;
    strmap_set(self->attribute_index, sequence, (void *)(size_t)(index + 1));
    return (unsigned char)index;
}

unsigned char screen_add_overlay_attribute(Screen *self, unsigned char attribute, const char *overlay, unsigned char fallback)
{
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, self->attributes.data[attribute]);
    sb_append(&sequence, overlay);
    bool is_full = !strmap_contains(self->attribute_index, sb_text(&sequence)) && self->attributes.length >= MAX_ATTRIBUTES;
    unsigned char result = is_full ? fallback : screen_add_attribute(self, sb_text(&sequence));
    sb_free(&sequence);
    return result;
}

int screen_width(const Screen *self)
{
    return self->width;
}

int screen_height(const Screen *self)
{
    return self->height;
}

void screen_resize(Screen *self, int width, int height)
{
    if (width == self->width && height == self->height)
    {
        return;
    }
    self->width = width;
    self->height = height;
    free(self->cells);
    free(self->shown);
    self->cells = mem_alloc(sizeof(ScreenCell) * (size_t)(width * height > 0 ? width * height : 1));
    self->shown = mem_alloc(sizeof(ScreenCell) * (size_t)(width * height > 0 ? width * height : 1));
    for (int i = 0; i < width * height; i++)
    {
        self->cells[i] = screen_cell(0, 0);
        self->shown[i] = screen_cell(0, 0);
    }
    self->redraw_everything = true;
}

void screen_invalidate(Screen *self)
{
    self->redraw_everything = true;
    self->cursor_shape_sent = false;
}

void screen_clear(Screen *self, unsigned char attribute)
{
    ScreenCell blank = screen_cell(' ', attribute);
    for (int i = 0; i < self->width * self->height; i++)
    {
        self->cells[i] = blank;
    }
}

void screen_set_cursor(Screen *self, int x, int y)
{
    self->cursor_x = x;
    self->cursor_y = y;
}

void screen_set_cursor_visible(Screen *self, int visible)
{
    self->cursor_visible = visible;
}

void screen_set_cursor_shape(Screen *self, CursorShape shape)
{
    self->cursor_shape = shape;
}

void screen_set_cursor_colors(Screen *self, const StringList *colors)
{
    self->cursor_color_sent = NULL;
    strlist_clear(&self->cursor_colors);
    for (int i = 0; i < colors->length; i++)
    {
        strlist_add(&self->cursor_colors, colors->data[i]);
    }
}

/* The cursor's color where it is now; NULL if no colors were set. */
static const char *current_cursor_color(const Screen *self)
{
    if (self->cursor_colors.length == 0)
    {
        return NULL;
    }
    int attribute = screen_attribute_at(self, self->cursor_x, self->cursor_y);
    return self->cursor_colors.data[attribute < self->cursor_colors.length ? attribute : 0];
}

static void send_cursor_color(Screen *self, Terminal *terminal)
{
    const char *color = current_cursor_color(self);
    if (color != NULL && (self->cursor_color_sent == NULL || strcmp(color, self->cursor_color_sent) != 0))
    {
        terminal_set_cursor_color(terminal, color);
        self->cursor_color_sent = color;
    }
}

static bool same_shape(CursorShape a, CursorShape b)
{
    return a.overstrike == b.overstrike && a.in_virtual_space == b.in_virtual_space;
}

void screen_set_bright_cursor_cell(Screen *self, bool enabled)
{
    self->bright_cursor_cell = enabled;
}

void screen_set_cursor_cell_codes(Screen *self, const char *codes)
{
    strncpy(self->cursor_cell_codes, codes, sizeof(self->cursor_cell_codes) - 1);
    self->cursor_cell_codes[sizeof(self->cursor_cell_codes) - 1] = '\0';
}

static bool is_inside(const Screen *self, int x, int y)
{
    return x >= 0 && y >= 0 && x < self->width && y < self->height;
}

void screen_set(Screen *self, int x, int y, rune character, unsigned char attribute)
{
    if (!is_inside(self, x, y))
    {
        return;
    }
    int i = y * self->width + x;
    if (character < 32 || character == 0x7F || (character >= 0x80 && character < 0xA0))
    {
        character = '?';
    }
    if (display_width_of(character) == 2)
    {
        if (x + 1 >= self->width)
        {
            character = ' ';
        }
        else
        {
            self->cells[i + 1] = screen_cell(0, attribute);
        }
    }
    self->cells[i] = screen_cell(character, attribute);
}

void screen_add_combining(Screen *self, int x, int y, rune character)
{
    if (!is_inside(self, x, y))
    {
        return;
    }
    int i = y * self->width + x;
    if (self->cells[i].character == 0 && x > 0)
    {
        i--;
    }
    ScreenCell *cell = &self->cells[i];
    if (cell->combining_count < SCREEN_CELL_MAX_COMBINING)
    {
        cell->combining[cell->combining_count++] = character;
    }
}

void screen_set_attribute(Screen *self, int x, int y, unsigned char attribute)
{
    if (!is_inside(self, x, y))
    {
        return;
    }
    self->cells[y * self->width + x].attribute = attribute;
}

unsigned char screen_attribute_at(const Screen *self, int x, int y)
{
    if (!is_inside(self, x, y))
    {
        return COLOR_TEXT;
    }
    return self->cells[y * self->width + x].attribute;
}

bool screen_is_wide_right_half(const Screen *self, int x, int y)
{
    return is_inside(self, x, y) && x > 0 && self->cells[y * self->width + x].character == 0;
}

int screen_colored_text(Screen *self, int x, int y, const char *text, const unsigned char *colors, int color_count,
                        unsigned char attribute, int max_width)
{
    int used = 0;
    int index = 0;
    size_t length = strlen(text);
    size_t position = 0;
    while (position < length)
    {
        rune code_point;
        position += (size_t)utf8_decode(text + position, length - position, &code_point, NULL);
        unsigned char color = attribute;
        if (colors != NULL && index < color_count && colors[index] != 0)
        {
            color = colors[index];
        }
        index++;
        int width = display_width_of(code_point);
        if (width == 0)
        {
            if (used > 0)
            {
                screen_add_combining(self, x + used - 1, y, code_point);
            }
            continue;
        }
        if (used + width > max_width)
        {
            break;
        }
        screen_set(self, x + used, y, code_point, color);
        used += width;
    }
    return used;
}

int screen_text(Screen *self, int x, int y, const char *text, unsigned char attribute, int max_width)
{
    return screen_colored_text(self, x, y, text, NULL, 0, attribute, max_width);
}

void screen_fill(Screen *self, int x, int y, int width, rune character, unsigned char attribute)
{
    for (int i = 0; i < width; i++)
    {
        screen_set(self, x + i, y, character, attribute);
    }
}

static void append_move_to(StringBuilder *output, int x, int y)
{
    sb_append_format(output, "\x1b[%d;%dH", y + 1, x + 1);
}

static void append_cell_text(StringBuilder *output, const ScreenCell *cell)
{
    sb_append_code_point(output, cell->character);
    for (int i = 0; i < cell->combining_count; i++)
    {
        sb_append_code_point(output, cell->combining[i]);
    }
}

static void append_changed_cells(Screen *self, StringBuilder *output)
{
    int last_attribute = -1;
    int next_x = -1;
    int next_y = -1;
    for (int y = 0; y < self->height; y++)
    {
        for (int x = 0; x < self->width; x++)
        {
            int i = y * self->width + x;
            ScreenCell *cell = &self->cells[i];
            if (screen_cell_equals(cell, &self->shown[i]))
            {
                continue;
            }
            self->shown[i] = *cell;
            if (cell->character == 0)
            {
                continue;
            }
            if (next_x != x || next_y != y)
            {
                append_move_to(output, x, y);
            }
            if (cell->attribute != last_attribute)
            {
                sb_append(output, self->attributes.data[cell->attribute]);
                last_attribute = cell->attribute;
            }
            append_cell_text(output, cell);
            if (display_width_of(cell->character) == 2 && x + 1 < self->width)
            {
                self->shown[i + 1] = self->cells[i + 1];
                x++;
            }
            next_x = x + 1;
            next_y = y;
        }
    }
}

static void append_bright_cursor_cell(Screen *self, StringBuilder *output)
{
    if (!self->cursor_visible || !self->bright_cursor_cell || self->cursor_cell_codes[0] == '\0' ||
        !is_inside(self, self->cursor_x, self->cursor_y))
    {
        return;
    }
    int i = self->cursor_y * self->width + self->cursor_x;
    ScreenCell *cell = &self->cells[i];
    if (cell->character == 0)
    {
        return;
    }
    if (self->cursor_colors.length > 0 && strcmp(current_cursor_color(self), self->cursor_colors.data[0]) != 0)
    {
        return;
    }
    append_move_to(output, self->cursor_x, self->cursor_y);
    sb_append(output, self->attributes.data[cell->attribute]);
    sb_append_format(output, "\x1b[%sm", self->cursor_cell_codes);
    append_cell_text(output, cell);
    self->shown[i] = unknown_cell();
}

void screen_flush(Screen *self, Terminal *terminal)
{
    StringBuilder output;
    sb_init(&output);
    sb_append(&output, "\x1b[?25l");
    if (self->redraw_everything)
    {
        sb_append(&output, "\x1b[0m\x1b[2J");
        for (int i = 0; i < self->width * self->height; i++)
        {
            self->shown[i] = unknown_cell();
        }
        self->redraw_everything = false;
    }
    append_changed_cells(self, &output);
    append_bright_cursor_cell(self, &output);
    sb_append(&output, "\x1b[0m");
    if (!self->cursor_shape_sent || !same_shape(self->cursor_shape, self->shape_sent))
    {
        terminal_set_cursor_shape(terminal, self->cursor_shape);
        self->shape_sent = self->cursor_shape;
        self->cursor_shape_sent = true;
    }
    if (self->cursor_visible)
    {
        send_cursor_color(self, terminal);
        append_move_to(&output, self->cursor_x, self->cursor_y);
        sb_append(&output, "\x1b[?25h");
    }
    terminal_write(terminal, output.data, output.length);
    sb_free(&output);
}
