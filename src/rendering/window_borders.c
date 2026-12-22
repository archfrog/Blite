#include "window_borders.h"

#include <stdlib.h>

#include "color_attributes.h"
#include "foundation/memory.h"
#include "foundation/rune.h"

/* The directions in which a border goes on from a cell. */
enum
{
    ARM_UP = 1,
    ARM_DOWN = 2,
    ARM_LEFT = 4,
    ARM_RIGHT = 8
};

/* The single-line character for each combination of arms. */
static const rune single_lines[16] = {
    ' ',    0x2502, 0x2502, 0x2502, /* none, up, down, up + down: │ */
    0x2500, 0x2518, 0x2510, 0x2524, /* left: ─ ┘ ┐ ┤ */
    0x2500, 0x2514, 0x250C, 0x251C, /* right: ─ └ ┌ ├ */
    0x2500, 0x2534, 0x252C, 0x253C, /* left + right: ─ ┴ ┬ ┼ */
};

/* The arms of the borders in every cell of the screen. */
typedef struct BorderGrid
{
    int width;
    int height;
    unsigned char *arms; /* owned */
} BorderGrid;

/* The cells of a window's border. */
typedef struct BorderBox
{
    int left;
    int top;
    int right;
    int bottom;
} BorderBox;

static BorderBox box_of(const EditorWindow *window)
{
    BorderBox box;
    box.left = window->x - 1;
    box.top = window->y;
    box.right = window->x + window->width;
    box.bottom = window->y + window->height;
    return box;
}

/* Cells outside the screen (a layout too large for a tiny terminal) are ignored. */
static void add_arms(BorderGrid *grid, int x, int y, int arms)
{
    if (x >= 0 && x < grid->width && y >= 0 && y < grid->height)
    {
        grid->arms[y * grid->width + x] |= (unsigned char)arms;
    }
}

static int arms_at(const BorderGrid *grid, int x, int y)
{
    return x >= 0 && x < grid->width && y >= 0 && y < grid->height ? grid->arms[y * grid->width + x] : 0;
}

static void add_box(BorderGrid *grid, BorderBox box)
{
    for (int x = box.left; x <= box.right; x++)
    {
        int arms = (x > box.left ? ARM_LEFT : 0) | (x < box.right ? ARM_RIGHT : 0);
        add_arms(grid, x, box.top, arms);
        add_arms(grid, x, box.bottom, arms);
    }
    for (int y = box.top; y <= box.bottom; y++)
    {
        int arms = (y > box.top ? ARM_UP : 0) | (y < box.bottom ? ARM_DOWN : 0);
        add_arms(grid, box.left, y, arms);
        add_arms(grid, box.right, y, arms);
    }
}

/* Draws the current window's double line, with a junction where another window's border meets one of its sides. */
static void draw_current_box(Screen *screen, const BorderGrid *grid, BorderBox box)
{
    for (int x = box.left + 1; x < box.right; x++)
    {
        int meets_above = arms_at(grid, x, box.top) & ARM_UP;
        int meets_below = arms_at(grid, x, box.bottom) & ARM_DOWN;
        screen_set(screen, x, box.top, meets_above ? 0x2567 : 0x2550, COLOR_CURRENT_TITLE);    /* ╧ or ═ */
        screen_set(screen, x, box.bottom, meets_below ? 0x2564 : 0x2550, COLOR_CURRENT_TITLE); /* ╤ or ═ */
    }
    for (int y = box.top + 1; y < box.bottom; y++)
    {
        int meets_left = arms_at(grid, box.left, y) & ARM_LEFT;
        int meets_right = arms_at(grid, box.right, y) & ARM_RIGHT;
        screen_set(screen, box.left, y, meets_left ? 0x2562 : 0x2551, COLOR_CURRENT_TITLE);   /* ╢ or ║ */
        screen_set(screen, box.right, y, meets_right ? 0x255F : 0x2551, COLOR_CURRENT_TITLE); /* ╟ or ║ */
    }
    screen_set(screen, box.left, box.top, 0x2554, COLOR_CURRENT_TITLE);     /* ╔ */
    screen_set(screen, box.right, box.top, 0x2557, COLOR_CURRENT_TITLE);    /* ╗ */
    screen_set(screen, box.left, box.bottom, 0x255A, COLOR_CURRENT_TITLE);  /* ╚ */
    screen_set(screen, box.right, box.bottom, 0x255D, COLOR_CURRENT_TITLE); /* ╝ */
}

void window_borders_draw(Screen *screen, const PointerList *windows, const EditorWindow *current)
{
    BorderGrid grid;
    grid.width = screen_width(screen);
    grid.height = screen_height(screen);
    grid.arms = mem_zalloc((size_t)grid.width * (size_t)grid.height);
    for (int i = 0; i < windows->length; i++)
    {
        add_box(&grid, box_of(windows->data[i]));
    }
    for (int y = 0; y < grid.height; y++)
    {
        for (int x = 0; x < grid.width; x++)
        {
            int arms = arms_at(&grid, x, y);
            if (arms != 0)
            {
                screen_set(screen, x, y, single_lines[arms], COLOR_TITLE);
            }
        }
    }
    draw_current_box(screen, &grid, box_of(current));
    free(grid.arms);
}
