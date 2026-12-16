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
    int redraw_everything;
    int cursor_shape_sent;
    int overstrike_shape_sent;
    int cursor_x;
    int cursor_y;
    int cursor_visible;
    int overstrike_cursor;
    int bright_cursor_cell;
    char cursor_cell_codes[16];
};

static ScreenCell unknown_cell(void)
{
    return screen_cell(-1, 0);
}

Screen *screen_new(const StringList *sequences)
{
    Screen *screen = mem_zalloc(sizeof(Screen));
    strlist_init(&screen->attributes);
    screen->attribute_index = strmap_new();
    strcpy(screen->cursor_cell_codes, "1;37");
    screen_set_colors(screen, sequences);
    return screen;
}

void screen_free(Screen *screen)
{
    if (screen == NULL)
    {
        return;
    }
    strlist_free(&screen->attributes);
    strmap_free(screen->attribute_index);
    free(screen->cells);
    free(screen->shown);
    free(screen);
}

void screen_set_colors(Screen *screen, const StringList *sequences)
{
    strlist_clear(&screen->attributes);
    strmap_free(screen->attribute_index);
    screen->attribute_index = strmap_new();
    for (int i = 0; i < sequences->length; i++)
    {
        strlist_add(&screen->attributes, sequences->data[i]);
        if (!strmap_contains(screen->attribute_index, sequences->data[i]))
        {
            strmap_set(screen->attribute_index, sequences->data[i], (void *)(size_t)(i + 1));
        }
    }
    screen_invalidate(screen);
}

unsigned char screen_add_attribute(Screen *screen, const char *sequence)
{
    size_t found = (size_t)strmap_get(screen->attribute_index, sequence);
    if (found != 0)
    {
        return (unsigned char)(found - 1);
    }
    if (screen->attributes.length >= MAX_ATTRIBUTES)
    {
        return COLOR_TEXT;
    }
    strlist_add(&screen->attributes, sequence);
    int index = screen->attributes.length - 1;
    strmap_set(screen->attribute_index, sequence, (void *)(size_t)(index + 1));
    return (unsigned char)index;
}

unsigned char screen_add_overlay_attribute(Screen *screen, unsigned char attribute, const char *overlay, unsigned char fallback)
{
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, screen->attributes.data[attribute]);
    sb_append(&sequence, overlay);
    int is_full = !strmap_contains(screen->attribute_index, sb_text(&sequence)) && screen->attributes.length >= MAX_ATTRIBUTES;
    unsigned char result = is_full ? fallback : screen_add_attribute(screen, sb_text(&sequence));
    sb_free(&sequence);
    return result;
}

int screen_width(const Screen *screen)
{
    return screen->width;
}

int screen_height(const Screen *screen)
{
    return screen->height;
}

void screen_resize(Screen *screen, int width, int height)
{
    if (width == screen->width && height == screen->height)
    {
        return;
    }
    screen->width = width;
    screen->height = height;
    free(screen->cells);
    free(screen->shown);
    screen->cells = mem_alloc(sizeof(ScreenCell) * (size_t)(width * height > 0 ? width * height : 1));
    screen->shown = mem_alloc(sizeof(ScreenCell) * (size_t)(width * height > 0 ? width * height : 1));
    for (int i = 0; i < width * height; i++)
    {
        screen->cells[i] = screen_cell(0, 0);
        screen->shown[i] = screen_cell(0, 0);
    }
    screen->redraw_everything = 1;
}

void screen_invalidate(Screen *screen)
{
    screen->redraw_everything = 1;
    screen->cursor_shape_sent = 0;
}

void screen_clear(Screen *screen, unsigned char attribute)
{
    ScreenCell blank = screen_cell(' ', attribute);
    for (int i = 0; i < screen->width * screen->height; i++)
    {
        screen->cells[i] = blank;
    }
}

void screen_set_cursor(Screen *screen, int x, int y)
{
    screen->cursor_x = x;
    screen->cursor_y = y;
}

void screen_set_cursor_visible(Screen *screen, int visible)
{
    screen->cursor_visible = visible;
}

void screen_set_overstrike_cursor(Screen *screen, int overstrike)
{
    screen->overstrike_cursor = overstrike;
}

void screen_set_bright_cursor_cell(Screen *screen, int enabled)
{
    screen->bright_cursor_cell = enabled;
}

void screen_set_cursor_cell_codes(Screen *screen, const char *codes)
{
    strncpy(screen->cursor_cell_codes, codes, sizeof(screen->cursor_cell_codes) - 1);
    screen->cursor_cell_codes[sizeof(screen->cursor_cell_codes) - 1] = '\0';
}

static int is_inside(const Screen *screen, int x, int y)
{
    return x >= 0 && y >= 0 && x < screen->width && y < screen->height;
}

void screen_set(Screen *screen, int x, int y, int character, unsigned char attribute)
{
    if (!is_inside(screen, x, y))
    {
        return;
    }
    int i = y * screen->width + x;
    if (character < 32 || character == 0x7F || (character >= 0x80 && character < 0xA0))
    {
        character = '?';
    }
    if (display_width_of(character) == 2)
    {
        if (x + 1 >= screen->width)
        {
            character = ' ';
        }
        else
        {
            screen->cells[i + 1] = screen_cell(0, attribute);
        }
    }
    screen->cells[i] = screen_cell(character, attribute);
}

void screen_add_combining(Screen *screen, int x, int y, int character)
{
    if (!is_inside(screen, x, y))
    {
        return;
    }
    int i = y * screen->width + x;
    if (screen->cells[i].character == 0 && x > 0)
    {
        i--;
    }
    ScreenCell *cell = &screen->cells[i];
    if (cell->combining_count < SCREEN_CELL_MAX_COMBINING)
    {
        cell->combining[cell->combining_count++] = character;
    }
}

void screen_set_attribute(Screen *screen, int x, int y, unsigned char attribute)
{
    if (!is_inside(screen, x, y))
    {
        return;
    }
    screen->cells[y * screen->width + x].attribute = attribute;
}

unsigned char screen_attribute_at(const Screen *screen, int x, int y)
{
    if (!is_inside(screen, x, y))
    {
        return COLOR_TEXT;
    }
    return screen->cells[y * screen->width + x].attribute;
}

int screen_is_wide_right_half(const Screen *screen, int x, int y)
{
    return is_inside(screen, x, y) && x > 0 && screen->cells[y * screen->width + x].character == 0;
}

int screen_colored_text(Screen *screen, int x, int y, const char *text, const unsigned char *colors, int color_count,
                        unsigned char attribute, int max_width)
{
    int used = 0;
    int index = 0;
    size_t length = strlen(text);
    size_t position = 0;
    while (position < length)
    {
        int code_point;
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
                screen_add_combining(screen, x + used - 1, y, code_point);
            }
            continue;
        }
        if (used + width > max_width)
        {
            break;
        }
        screen_set(screen, x + used, y, code_point, color);
        used += width;
    }
    return used;
}

int screen_text(Screen *screen, int x, int y, const char *text, unsigned char attribute, int max_width)
{
    return screen_colored_text(screen, x, y, text, NULL, 0, attribute, max_width);
}

void screen_fill(Screen *screen, int x, int y, int width, int character, unsigned char attribute)
{
    for (int i = 0; i < width; i++)
    {
        screen_set(screen, x + i, y, character, attribute);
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

static void append_changed_cells(Screen *screen, StringBuilder *output)
{
    int last_attribute = -1;
    int next_x = -1;
    int next_y = -1;
    for (int y = 0; y < screen->height; y++)
    {
        for (int x = 0; x < screen->width; x++)
        {
            int i = y * screen->width + x;
            ScreenCell *cell = &screen->cells[i];
            if (screen_cell_equals(cell, &screen->shown[i]))
            {
                continue;
            }
            screen->shown[i] = *cell;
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
                sb_append(output, screen->attributes.data[cell->attribute]);
                last_attribute = cell->attribute;
            }
            append_cell_text(output, cell);
            if (display_width_of(cell->character) == 2 && x + 1 < screen->width)
            {
                screen->shown[i + 1] = screen->cells[i + 1];
                x++;
            }
            next_x = x + 1;
            next_y = y;
        }
    }
}

static void append_bright_cursor_cell(Screen *screen, StringBuilder *output)
{
    if (!screen->cursor_visible || !screen->bright_cursor_cell || screen->cursor_cell_codes[0] == '\0' ||
        !is_inside(screen, screen->cursor_x, screen->cursor_y))
    {
        return;
    }
    int i = screen->cursor_y * screen->width + screen->cursor_x;
    ScreenCell *cell = &screen->cells[i];
    if (cell->character == 0)
    {
        return;
    }
    append_move_to(output, screen->cursor_x, screen->cursor_y);
    sb_append(output, screen->attributes.data[cell->attribute]);
    sb_append_format(output, "\x1b[%sm", screen->cursor_cell_codes);
    append_cell_text(output, cell);
    screen->shown[i] = unknown_cell();
}

void screen_flush(Screen *screen, Terminal *terminal)
{
    StringBuilder output;
    sb_init(&output);
    sb_append(&output, "\x1b[?25l");
    if (screen->redraw_everything)
    {
        sb_append(&output, "\x1b[0m\x1b[2J");
        for (int i = 0; i < screen->width * screen->height; i++)
        {
            screen->shown[i] = unknown_cell();
        }
        screen->redraw_everything = 0;
    }
    append_changed_cells(screen, &output);
    append_bright_cursor_cell(screen, &output);
    sb_append(&output, "\x1b[0m");
    if (!screen->cursor_shape_sent || screen->overstrike_cursor != screen->overstrike_shape_sent)
    {
        terminal_set_cursor_shape(terminal, screen->overstrike_cursor);
        screen->overstrike_shape_sent = screen->overstrike_cursor;
        screen->cursor_shape_sent = 1;
    }
    if (screen->cursor_visible)
    {
        append_move_to(&output, screen->cursor_x, screen->cursor_y);
        sb_append(&output, "\x1b[?25h");
    }
    terminal_write(terminal, output.data, output.length);
    sb_free(&output);
}
