#include "error_popup.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "characters/unicode.h"
#include "dialogs/keys_popup.h"
#include "dialogs/popup_list.h"
#include "foundation/string_list.h"
#include "foundation/utf8.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"

/* The widest the text of the popup gets, so that a long message reads as a paragraph. */
#define TEXT_WIDTH_MAX 40
/* The narrowest a popup gets, frame included, as popup_list's lists (Mikael's choice). */
#define POPUP_WIDTH_MIN 20

/* Where the popup is on the screen, its frame included, and how many lines of the message fit in it. */
typedef struct ErrorPopupBox
{
    int x;
    int y;
    int width;
    int height;
    int shown_lines;
} ErrorPopupBox;

/* Splits `text` into lines of at most `width` cells, between words where it can; a word wider than that is split. */
static void wrap(const char *text, int width, StringList *lines)
{
    int count;
    rune *characters = utf8_code_points(text, &count);
    int start = 0;
    for (;;)
    {
        while (start < count && characters[start] == ' ')
            start++;
        if (start >= count)
            break;
        int end = start;
        int used = 0;
        int last_space = -1;
        while (end < count && used + display_width_of(characters[end]) <= width)
        {
            if (characters[end] == ' ')
                last_space = end;
            used += display_width_of(characters[end]);
            end++;
        }
        if (end < count && characters[end] != ' ' && last_space > start)
            end = last_space; /* the word that doesn't fit begins the next line */
        if (end == start)
            end = start + 1; /* a character wider than the line */
        int length = end;
        while (length > start && characters[length - 1] == ' ')
            length--;
        strlist_add_owned(lines, utf8_from_code_points(characters + start, length - start));
        start = end;
    }
    free(characters);
}

/* Centers the popup on the screen above the status line: as wide as its text and keys need, and no larger than the screen. */
static ErrorPopupBox place(const Screen *screen, const StringList *lines, const char *keys)
{
    int screen_w = screen_width(screen);
    int rows = screen_height(screen) - 1; /* the status line stays in sight */
    int text_width = display_width_of_text(keys) + 2;
    for (int i = 0; i < lines->length; i++)
    {
        int width = display_width_of_text(lines->data[i]);
        text_width = width > text_width ? width : text_width;
    }
    ErrorPopupBox box;
    box.width = text_width + 4; /* the frame, and a space on each side */
    box.width = box.width < POPUP_WIDTH_MIN ? POPUP_WIDTH_MIN : box.width;
    box.width = box.width > screen_w ? screen_w : box.width;
    box.height = lines->length + 4; /* the frame, and an empty line above and below the text */
    box.height = box.height > rows ? rows : box.height;
    box.shown_lines = box.height - 4 > 0 ? box.height - 4 : 0;
    box.x = (screen_w - box.width) / 2;
    box.y = (rows - box.height) / 2;
    box.x = box.x < 0 ? 0 : box.x;
    box.y = box.y < 0 ? 0 : box.y;
    return box;
}

/*
 * Draws the editor with the popup over it, `title` and `keys` in `accent` on its frame; the message is wrapped anew each time, as
 * the screen can change size.
 */
static void draw(Editor *editor, const char *title, unsigned char accent, const char *message, const char *keys)
{
    Screen *screen = editor->screen;
    editor_renderer_draw_all(editor->renderer);
    int text_width = screen_width(screen) - 4 < TEXT_WIDTH_MAX ? screen_width(screen) - 4 : TEXT_WIDTH_MAX;
    StringList wrapped;
    strlist_init(&wrapped);
    wrap(message, text_width > 1 ? text_width : 1, &wrapped);
    const StringList *lines = &wrapped;
    ErrorPopupBox box = place(screen, lines, keys);
    if (box.width >= 4 && box.height >= 2)
    {
        popup_list_draw_frame(screen, box.x, box.y, box.width, box.height, title, COLOR_POPUP, accent);
        for (int i = 0; i < box.shown_lines; i++)
            screen_text(screen, box.x + 2, box.y + 2 + i, lines->data[i], COLOR_POPUP, box.width - 4);
        int keys_width = display_width_of_text(keys) + 2;
        int room = box.width - 2;
        if (keys_width <= room)
        {
            int x = box.x + 1 + (room - keys_width) / 2;
            int y = box.y + box.height - 1;
            screen_set(screen, x, y, ' ', accent);
            screen_text(screen, x + 1, y, keys, accent, keys_width - 2);
            screen_set(screen, x + keys_width - 1, y, ' ', accent);
        }
    }
    strlist_free(&wrapped);
    screen_set_cursor_visible(screen, 0);
    screen_flush(screen, editor->terminal);
}

ErrorPopupAnswer error_popup_show(Editor *editor, const char *message, const char *keys)
{
    status_bar_clear(&editor->status); /* the popup says it: not the status line too, also not afterwards */
    ErrorPopupAnswer answer = ERROR_POPUP_ESCAPE;
    for (;;)
    {
        draw(editor, "Error", COLOR_ERROR, message, keys);
        InputEvent input = input_queue_next(&editor->input);
        bool is_key = input_event_is_key(&input);
        KeyCode key = input.key;
        bool wants_keys = keys_popup_is_key(&input);
        input_event_dispose(&input);
        if (wants_keys)
            keys_popup_show(editor, keys);
        if (is_key && key == KEY_ENTER)
        {
            answer = ERROR_POPUP_ENTER;
            break;
        }
        if (is_key && key == KEY_ESCAPE)
            break;
    }
    return answer;
}

rune error_popup_ask(Editor *editor, const char *title, const char *message, const char *keys, const char *letters)
{
    status_bar_clear(&editor->status);
    for (;;)
    {
        draw(editor, title, COLOR_POPUP, message, keys);
        InputEvent input = input_queue_next(&editor->input);
        bool is_key = input_event_is_key(&input);
        KeyCode key = input.key;
        bool is_character = input_event_is_plain_character(&input);
        rune character = input.character;
        bool wants_keys = keys_popup_is_key(&input);
        input_event_dispose(&input);
        if (wants_keys)
            keys_popup_show(editor, keys);
        if (is_key && key == KEY_ESCAPE)
            return 0;
        if (is_character && character > 0 && character < 0x80)
        {
            rune letter = unicode_to_lower(character);
            if (strchr(letters, (int)letter) != NULL)
                return letter;
        }
    }
}
