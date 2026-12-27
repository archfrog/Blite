#include "keys_popup.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "dialogs/popup_list.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"
#include "terminals/key_names.h"

/* What the bottom of the frame says. */
#define CLOSE_KEYS "Enter/Esc=close"
/* The narrowest a popup gets, frame included, as popup_list's lists (Mikael's choice). */
#define POPUP_WIDTH_MIN 20

/* The hint's pairs: keys.data[i] does actions.data[i]. */
typedef struct KeyPairs
{
    StringList keys;
    StringList actions;
} KeyPairs;

/*
 * A key as the popup shows it (malloc'd): "Bksp", which the status line's hints use for want of room, spelled out as "Backspace"
 * wherever it is a whole key name, also among names joined by "/" ("Tab/Bksp"); Mikael's choice, as it reads better.
 */
static char *spelled_out(const char *key)
{
    static const char short_name[] = "Bksp";
    const size_t short_length = sizeof(short_name) - 1;
    StringBuilder spelled;
    sb_init(&spelled);
    const char *p = key;
    while (*p != '\0')
    {
        const char *end = strchr(p, '/');
        size_t length = end != NULL ? (size_t)(end - p) : strlen(p);
        if (length == short_length && strncmp(p, short_name, short_length) == 0)
            sb_append(&spelled, "Backspace");
        else
            sb_append_n(&spelled, p, length);
        if (end == NULL)
            break;
        sb_append_char(&spelled, '/');
        p = end + 1;
    }
    return sb_take(&spelled);
}

/*
 * Splits a hint into its pairs: they are two or more spaces apart, and a pair's key ends at its first "=" ("Keypad −=menu"). A
 * part without "=" (none should be left) is shown as a key that does nothing said.
 */
static void split_hint(const char *hint, KeyPairs *pairs)
{
    const char *p = hint;
    while (*p != '\0')
    {
        while (*p == ' ')
            p++;
        if (*p == '\0')
            break;
        const char *end = strstr(p, "  ");
        size_t length = end != NULL ? (size_t)(end - p) : strlen(p);
        char *part = mem_alloc(length + 1);
        memcpy(part, p, length);
        part[length] = '\0';
        char *equals = strchr(part + 1, '=');
        if (equals != NULL)
        {
            *equals = '\0';
            strlist_add(&pairs->actions, equals + 1);
        }
        else
        {
            strlist_add(&pairs->actions, "");
        }
        strlist_add_owned(&pairs->keys, spelled_out(part));
        free(part);
        p += length;
    }
}

static int widest(const StringList *texts)
{
    int width = 0;
    for (int i = 0; i < texts->length; i++)
    {
        int text_width = display_width_of_text(texts->data[i]);
        width = text_width > width ? text_width : width;
    }
    return width;
}

/* Draws the popup in the middle of the screen, above the status line, over what is there. */
static void draw(Editor *editor, const KeyPairs *pairs)
{
    Screen *screen = editor->screen;
    int screen_w = screen_width(screen);
    int rows = screen_height(screen) - 1; /* the status line stays in sight */
    int key_width = widest(&pairs->keys);
    int inside = key_width + 2 + widest(&pairs->actions);
    int close_width = display_width_of_text(CLOSE_KEYS) + 6; /* a space, a line and a corner on each side */
    int width = inside + 4 > close_width ? inside + 4 : close_width;
    width = width < POPUP_WIDTH_MIN ? POPUP_WIDTH_MIN : width;
    width = width > screen_w ? screen_w : width;
    int height = pairs->keys.length + 4; /* the frame, and an empty line above and below the keys */
    height = height > rows ? rows : height;
    if (width < 4 || height < 3)
        return;
    int x = (screen_w - width) / 2;
    int y = (rows - height) / 2;
    popup_list_draw_frame(screen, x, y, width, height, "Keys", COLOR_POPUP, COLOR_POPUP);
    for (int i = 0; i < pairs->keys.length && i < height - 4; i++)
    {
        screen_text(screen, x + 2, y + 2 + i, pairs->keys.data[i], COLOR_POPUP, width - 4);
        if (key_width + 2 < width - 4)
            screen_text(screen, x + 2 + key_width + 2, y + 2 + i, pairs->actions.data[i], COLOR_POPUP, width - 4 - key_width - 2);
    }
    int close_text = display_width_of_text(CLOSE_KEYS);
    if (close_text + 2 <= width - 2)
    {
        int close_x = x + 1 + (width - 2 - close_text - 2) / 2;
        screen_set(screen, close_x, y + height - 1, ' ', COLOR_POPUP);
        screen_text(screen, close_x + 1, y + height - 1, CLOSE_KEYS, COLOR_POPUP, close_text);
        screen_set(screen, close_x + 1 + close_text, y + height - 1, ' ', COLOR_POPUP);
    }
    screen_set_cursor_visible(screen, 0);
    screen_flush(screen, editor->terminal);
}

void keys_popup_show(Editor *editor, const char *hint)
{
    KeyPairs pairs;
    strlist_init(&pairs.keys);
    strlist_init(&pairs.actions);
    split_hint(hint, &pairs);
    if (pairs.keys.length > 0)
    {
        draw(editor, &pairs);
        for (;;)
        {
            InputEvent input = input_queue_next(&editor->input);
            bool is_key = input_event_is_key(&input);
            KeyCode key = input.key;
            bool redraw = input.kind == INPUT_REDRAW;
            input_event_dispose(&input);
            if (is_key && (key == KEY_ENTER || key == KEY_ESCAPE))
                break;
            if (redraw)
            {
                /* The screen changed size: the popup below is drawn again when this one closes. */
                editor_renderer_draw_all(editor->renderer);
                draw(editor, &pairs);
            }
        }
    }
    strlist_free(&pairs.keys);
    strlist_free(&pairs.actions);
}

bool keys_popup_is_key(const InputEvent *input)
{
    char buffer[32];
    return input_event_is_key(input) && strcmp(key_names_name_of(input, buffer, sizeof(buffer)), "M-h") == 0;
}
