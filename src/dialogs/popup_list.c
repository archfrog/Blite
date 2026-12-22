#include "popup_list.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"

/* The usual width; wider lists (long routine declarations) get up to the screen width. */
#define MAX_WIDTH 76

PopupResponse popup_response(bool close, int selection)
{
    PopupResponse response;
    response.close = close;
    response.selection = selection;
    response.shows_other_items = false;
    return response;
}

PopupResponse popup_response_other_items(int selection)
{
    PopupResponse response = popup_response(false, selection);
    response.shows_other_items = true;
    return response;
}

PopupList *popup_list_new(Editor *editor)
{
    PopupList *self = mem_zalloc(sizeof(PopupList));
    self->editor = editor;
    return self;
}

void popup_list_free(PopupList *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->title);
    free(self);
}

void popup_list_set_title(PopupList *self, const char *title)
{
    char *copy = mem_strdup(title);
    free(self->title);
    self->title = copy;
}

static int widest_item(const StringList *list)
{
    int widest = 0;
    for (int i = 0; i < list->length; i++)
    {
        int width = display_width_of_text(list->data[i]);
        if (width > widest)
        {
            widest = width;
        }
    }
    return widest;
}

static void draw_items(Screen *screen, const StringList *list, int x, int y, int width, int rows, int top, int selection,
                       const PopupColoring *coloring)
{
    for (int row = 0; row < rows && top + row < list->length; row++)
    {
        int index = top + row;
        if (index == selection)
        {
            screen_fill(screen, x + 1, y + 1 + row, width - 2, ' ', COLOR_POPUP_SELECTION);
            screen_text(screen, x + 2, y + 1 + row, list->data[index], COLOR_POPUP_SELECTION, width - 4);
        }
        else if (coloring != NULL)
        {
            const unsigned char *colors;
            int count;
            coloring->colors_of(coloring->context, index, &colors, &count);
            screen_colored_text(screen, x + 2, y + 1 + row, list->data[index], colors, count,
                                coloring->background_attribute, width - 4);
        }
        else
        {
            screen_text(screen, x + 2, y + 1 + row, list->data[index], COLOR_POPUP, width - 4);
        }
    }
}

void popup_list_draw_frame(Screen *screen, int x, int y, int width, int height, const char *title, unsigned char fill,
                           unsigned char frame)
{
    for (int row = 0; row < height; row++)
    {
        screen_fill(screen, x, y + row, width, ' ', fill);
    }
    screen_set(screen, x, y, 0x2554, frame);                          /* ╔ */
    screen_set(screen, x + width - 1, y, 0x2557, frame);              /* ╗ */
    screen_set(screen, x, y + height - 1, 0x255A, frame);             /* ╚ */
    screen_set(screen, x + width - 1, y + height - 1, 0x255D, frame); /* ╝ */
    for (int column = 1; column < width - 1; column++)
    {
        screen_set(screen, x + column, y, 0x2550, frame);              /* ═ */
        screen_set(screen, x + column, y + height - 1, 0x2550, frame);
    }
    for (int row = 1; row < height - 1; row++)
    {
        screen_set(screen, x, y + row, 0x2551, frame);                 /* ║ */
        screen_set(screen, x + width - 1, y + row, 0x2551, frame);
    }
    if (title[0] != '\0')
    {
        StringBuilder label;
        sb_init(&label);
        sb_append_char(&label, ' ');
        sb_append(&label, title);
        sb_append_char(&label, ' ');
        int offset = (width - display_width_of_text(sb_text(&label))) / 2;
        screen_text(screen, x + (offset < 1 ? 1 : offset), y, sb_text(&label), frame, width - 2);
        sb_free(&label);
    }
}

/* The width of a list: its widest item or its title, and with `fits` nothing more; else at least MAX_WIDTH. */
static int width_of(const StringList *list, const char *title, bool fits, int screen_w)
{
    int wanted = widest_item(list) + 4;
    int title_width = display_width_of_text(title) + 6;
    wanted = title_width > wanted ? title_width : wanted;
    if (!fits && wanted < MAX_WIDTH)
    {
        wanted = MAX_WIDTH;
    }
    return wanted < screen_w - 4 ? wanted : screen_w - 4;
}

static void show(PopupList *self, const char *title, PopupItems items, int selection, const char *hint, PopupHandler handler,
                 void *context, const PopupColoring *coloring, bool fits)
{
    Editor *editor = self->editor;
    Screen *screen = editor->screen;
    int top = 0;
    popup_list_set_title(self, title);
    StringList list;
    strlist_init(&list);
    for (;;)
    {
        strlist_clear(&list);
        items(context, &list);
        if (list.length == 0)
        {
            break;
        }
        selection = clamp(selection, 0, list.length - 1);
        editor_renderer_draw_all(editor->renderer);
        int screen_w = screen_width(screen);
        int screen_h = screen_height(screen);
        int width = width_of(&list, self->title, fits, screen_w);
        int height = (list.length < screen_h - 6 ? list.length : screen_h - 6) + 2;
        if (height < 3 || width < 10)
        {
            break;
        }
        int x = (screen_w - width) / 2;
        int y = (screen_h - 1 - height) / 2;
        int rows = height - 2;
        if (selection < top)
        {
            top = selection;
        }
        if (selection >= top + rows)
        {
            top = selection - rows + 1;
        }
        unsigned char fill = coloring != NULL ? coloring->background_attribute : COLOR_POPUP;
        unsigned char frame = coloring != NULL ? coloring->frame_attribute : COLOR_POPUP;
        popup_list_draw_frame(screen, x, y, width, height, self->title, fill, frame);
        draw_items(screen, &list, x, y, width, rows, top, selection, coloring);
        screen_fill(screen, 0, screen_h - 1, screen_w, ' ', COLOR_STATUS);
        screen_text(screen, 1, screen_h - 1, hint, COLOR_STATUS, screen_w - 2);
        screen_set_cursor_visible(screen, 0);
        screen_flush(screen, editor->terminal);

        InputEvent input = input_queue_next(&editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        bool done = false;
        switch (input.key)
        {
            case KEY_UP:
                selection--;
                break;
            case KEY_DOWN:
                selection++;
                break;
            case KEY_PAGE_UP:
                selection -= rows;
                break;
            case KEY_PAGE_DOWN:
                selection += rows;
                break;
            case KEY_HOME:
                selection = 0;
                break;
            case KEY_END:
                selection = list.length - 1;
                break;
            case KEY_ESCAPE:
                done = true;
                break;
            default:
            {
                PopupResponse response = handler(context, &input, selection);
                selection = response.selection;
                done = response.close;
                if (response.shows_other_items)
                {
                    top = 0;
                }
                break;
            }
        }
        if (done)
        {
            break;
        }
    }
    strlist_free(&list);
    free(self->title);
    self->title = NULL;
}

void popup_list_show(PopupList *self, const char *title, PopupItems items, int selection, const char *hint,
                     PopupHandler handler, void *context, const PopupColoring *coloring)
{
    show(self, title, items, selection, hint, handler, context, coloring, false);
}

void popup_list_show_fitted(PopupList *self, const char *title, PopupItems items, int selection, const char *hint,
                            PopupHandler handler, void *context, const PopupColoring *coloring)
{
    show(self, title, items, selection, hint, handler, context, coloring, true);
}
