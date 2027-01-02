#include "popup_list.h"

#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "dialogs/keys_popup.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"

/* The narrowest a list gets, frame included, so that a short one still looks like a list (Mikael's choice). */
#define MIN_WIDTH 20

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
        return;
    free(self->title);
    free(self->filter);
    free(self);
}

void popup_list_set_title(PopupList *self, const char *title)
{
    char *copy = mem_strdup(title);
    free(self->title);
    self->title = copy;
}

void popup_list_set_filter(PopupList *self, const char *filter)
{
    char *copy = mem_strdup(filter);
    free(self->filter);
    self->filter = copy;
}

PopupResponse popup_list_filter_changed(PopupList *self, const ListFilter *filter, int selected)
{
    char *text = list_filter_text(filter);
    popup_list_set_filter(self, text);
    free(text);
    int selection = selected >= 0 ? list_filter_index_of(filter, selected) : -1;
    return popup_response_other_items(selection >= 0 ? selection : 0);
}

/* The text typed to filter the list, in the middle of the bottom of its frame. */
static void draw_filter(Screen *screen, int x, int y, int width, const char *filter, unsigned char frame)
{
    if (filter[0] == '\0')
        return;
    StringBuilder label;
    sb_init(&label);
    sb_append_char(&label, ' ');
    sb_append(&label, filter);
    sb_append_char(&label, ' ');
    int offset = (width - display_width_of_text(sb_text(&label))) / 2;
    screen_text(screen, x + (offset < 1 ? 1 : offset), y, sb_text(&label), frame, width - 2);
    sb_free(&label);
}

static int widest_item(const StringList *list)
{
    int widest = 0;
    for (int i = 0; i < list->length; i++)
    {
        int width = display_width_of_text(list->data[i]);
        if (width > widest)
            widest = width;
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
        screen_fill(screen, x, y + row, width, ' ', fill);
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

/*
 * The title as the frame shows it (malloc'd): with the filter's text while something is typed, "Buffer List (filter: d)", so that
 * a list that looks short can't be taken for one that lost items (Mikael's choice; the text is in the bottom of the frame too).
 */
static char *shown_title(const PopupList *self)
{
    if (self->filter == NULL || self->filter[0] == '\0')
        return mem_strdup(self->title);
    StringBuilder title;
    sb_init(&title);
    sb_append_format(&title, "%s (filter: %s)", self->title, self->filter);
    return sb_take(&title);
}

/*
 * The hint as the status line and Alt+H's Keys popup show it (malloc'd; NULL for none): while a filter is typed, its "typing=..."
 * key (the items are two spaces apart) becomes "Bksp=unfilter", so that it says how the hidden items come back, and the hint
 * stays as wide (Mikael's choice: the buffer list's must fit 80 columns). A hint without one gets it at the end.
 */
static char *shown_hint(const PopupList *self, const char *hint)
{
    if (hint == NULL)
        return NULL;
    if (self->filter == NULL || self->filter[0] == '\0')
        return mem_strdup(hint);
    static const char unfilter[] = "Bksp=unfilter";
    const char *typing = strncmp(hint, "typing=", 7) == 0 ? hint : strstr(hint, "  typing=");
    StringBuilder shown;
    sb_init(&shown);
    if (typing == NULL)
    {
        sb_append_format(&shown, "%s  %s", hint, unfilter);
        return sb_take(&shown);
    }
    if (typing != hint)
        typing += 2; /* the two spaces before it */
    const char *after = strstr(typing, "  ");
    sb_append_n(&shown, hint, (size_t)(typing - hint));
    sb_append(&shown, unfilter);
    if (after != NULL)
        sb_append(&shown, after);
    return sb_take(&shown);
}

/*
 * Where a list can be, frame included: the part of the screen that the windows' text fills (below the top title row or border,
 * inside the borders, above the status line), less one row or column on every side, so that the text shows all round it.
 */
typedef struct ListArea
{
    int x;
    int y;
    int width;
    int height;
} ListArea;

static ListArea list_area_of(const Editor *editor)
{
    int screen_w = screen_width(editor->screen);
    int screen_h = screen_height(editor->screen);
    int border = editor_renderer_has_borders(editor->renderer) ? 1 : 0;
    ListArea area;
    area.x = border + 1;
    area.y = 1 + 1;
    area.width = screen_w - 2 * border - 2;
    area.height = screen_h - 1 - 1 - border - 2; /* less the title row, the status line, the bottom border and the gaps */
    /* On a screen too small for that, the gaps go first, so that three rows still fit (the rows above the status line). */
    int small_screen_height = screen_h - 1 < 3 + 2 ? screen_h - 1 : 3 + 2;
    if (area.height < small_screen_height)
    {
        area.y = (screen_h - 1 - small_screen_height) / 2;
        area.height = small_screen_height;
    }
    return area;
}

/* The width of a list, frame included: what its widest item and its title need, at least MIN_WIDTH and at most `max_width`. */
static int width_of(const StringList *list, const char *title, int max_width)
{
    int wanted = widest_item(list) + 4;
    int title_width = display_width_of_text(title) + 6;
    wanted = title_width > wanted ? title_width : wanted;
    wanted = MIN_WIDTH > wanted ? MIN_WIDTH : wanted;
    return wanted < max_width ? wanted : max_width;
}

void popup_list_show(PopupList *self, const char *title, PopupItems items, int selection, const char *hint,
                     PopupHandler handler, void *context, const PopupColoring *coloring)
{
    Editor *editor = self->editor;
    Screen *screen = editor->screen;
    int top = 0;
    int kept_width = 0; /* a filtered list's largest size so far */
    int kept_rows = 1;
    popup_list_set_title(self, title);
    StringList list;
    strlist_init(&list);
    for (;;)
    {
        strlist_clear(&list);
        items(context, &list);
        bool is_filtered = self->filter != NULL;
        if (list.length == 0 && !is_filtered)
            break;
        selection = list.length > 0 ? clamp(selection, 0, list.length - 1) : 0;
        editor_renderer_draw_all(editor->renderer);
        int screen_w = screen_width(screen);
        int screen_h = screen_height(screen);
        ListArea area = list_area_of(editor);
        char *title = shown_title(self);
        int width = width_of(&list, title, area.width);
        int wanted_rows = list.length;
        if (is_filtered)
        {
            int filter_width = display_width_of_text(self->filter) + 6;
            width = filter_width > width ? (filter_width < area.width ? filter_width : area.width) : width;
            width = kept_width > width ? kept_width : width;
            width = width < area.width ? width : area.width; /* the screen can have become smaller */
            wanted_rows = kept_rows > wanted_rows ? kept_rows : wanted_rows;
            kept_width = width;
            kept_rows = wanted_rows;
        }
        int max_rows = area.height - 2;
        int height = (wanted_rows < max_rows ? wanted_rows : max_rows) + 2;
        if (height < 3 || width < 10)
        {
            free(title);
            break;
        }
        int x = area.x + (area.width - width) / 2;
        int y = area.y + (area.height - height) / 2;
        int rows = height - 2;
        if (selection < top)
            top = selection;
        if (selection >= top + rows)
            top = selection - rows + 1;
        unsigned char fill = coloring != NULL ? coloring->background_attribute : COLOR_POPUP;
        unsigned char frame = coloring != NULL ? coloring->frame_attribute : COLOR_POPUP;
        popup_list_draw_frame(screen, x, y, width, height, title, fill, frame);
        free(title);
        draw_items(screen, &list, x, y, width, rows, top, selection, coloring);
        if (is_filtered)
            draw_filter(screen, x, y + height - 1, width, self->filter, frame);
        char *hint_shown = shown_hint(self, hint);
        screen_fill(screen, 0, screen_h - 1, screen_w, ' ', COLOR_STATUS);
        if (hint_shown != NULL)
            screen_text(screen, 1, screen_h - 1, hint_shown, COLOR_STATUS, screen_w - 2);
        screen_set_cursor_visible(screen, 0);
        screen_flush(screen, editor->terminal);

        InputEvent input = input_queue_next(&editor->input);
        if (!input_event_is_key(&input))
        {
            free(hint_shown);
            input_event_dispose(&input);
            continue;
        }
        if (hint_shown != NULL && keys_popup_is_key(&input))
        {
            keys_popup_show(editor, hint_shown); /* the list is drawn again as the loop goes round */
            free(hint_shown);
            input_event_dispose(&input);
            continue;
        }
        free(hint_shown);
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
                selection = list.length > 0 ? list.length - 1 : 0;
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
                    top = 0;
                break;
            }
        }
        if (done)
            break;
    }
    strlist_free(&list);
    free(self->title);
    self->title = NULL;
    free(self->filter);
    self->filter = NULL;
}
