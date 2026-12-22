#include "shared_clipboard.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/clipboard.h"
#include "platform/clock.h"

/* Nobody copies in another program and comes back faster than this; pasting many times in a row need not look every time. */
#define LOOK_INTERVAL_MS 500
/* Terminals ignore, or even show, longer sequences. */
#define MAX_SEQUENCE_LENGTH 100000

void shared_clipboard_init(SharedClipboard *self, Terminal *terminal)
{
    self->terminal = terminal;
    self->known_text = NULL;
    self->last_look = 0;
    self->has_looked = false;
}

void shared_clipboard_free(SharedClipboard *self)
{
    free(self->known_text);
    self->known_text = NULL;
}

/* The text with '\n' for every kind of line ending; malloc'd. */
static char *with_plain_line_endings(const char *text)
{
    StringBuilder plain;
    sb_init(&plain);
    for (const char *p = text; *p != '\0'; p++)
    {
        if (*p == '\r')
        {
            sb_append_char(&plain, '\n');
            if (p[1] == '\n')
            {
                p++;
            }
        }
        else
        {
            sb_append_char(&plain, *p);
        }
    }
    return sb_take(&plain);
}

static char *read_clipboard(SharedClipboard *self)
{
    char *text = clipboard_read();
    self->last_look = clock_milliseconds();
    self->has_looked = true;
    if (text == NULL)
    {
        return NULL;
    }
    char *plain = with_plain_line_endings(text);
    free(text);
    return plain;
}

static void append_base64(StringBuilder *output, const char *text, size_t length)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < length; i += 3)
    {
        unsigned long bits = (unsigned long)(unsigned char)text[i] << 16;
        bits |= i + 1 < length ? (unsigned long)(unsigned char)text[i + 1] << 8 : 0;
        bits |= i + 2 < length ? (unsigned long)(unsigned char)text[i + 2] : 0;
        sb_append_char(output, digits[bits >> 18 & 63]);
        sb_append_char(output, digits[bits >> 12 & 63]);
        sb_append_char(output, i + 1 < length ? digits[bits >> 6 & 63] : '=');
        sb_append_char(output, i + 2 < length ? digits[bits & 63] : '=');
    }
}

static void ask_terminal(const SharedClipboard *self, const char *text, size_t length)
{
    if (self->terminal->needs_bright_cursor_cell || length > MAX_SEQUENCE_LENGTH / 4 * 3)
    {
        return; /* The Linux console has no clipboard. */
    }
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, "\x1b]52;c;");
    append_base64(&sequence, text, length);
    sb_append(&sequence, "\x1b\\");
    terminal_write(self->terminal, sb_text(&sequence), sequence.length);
    sb_free(&sequence);
}

void shared_clipboard_put(SharedClipboard *self, const Scrap *scrap)
{
    StringBuilder text;
    sb_init(&text);
    scrap_append_text(scrap, &text);
    free(self->known_text);
    if (clipboard_write(sb_text(&text), text.length))
    {
        self->known_text = with_plain_line_endings(sb_text(&text));
        self->last_look = clock_milliseconds();
        self->has_looked = true;
    }
    else
    {
        ask_terminal(self, sb_text(&text), text.length);
        self->known_text = read_clipboard(self); /* What is there now is older than the scrap. */
    }
    sb_free(&text);
}

Scrap *shared_clipboard_take_newer(SharedClipboard *self)
{
    if (self->has_looked && clock_milliseconds() - self->last_look < LOOK_INTERVAL_MS)
    {
        return NULL;
    }
    char *text = read_clipboard(self);
    if (text == NULL || text[0] == '\0' || (self->known_text != NULL && strcmp(text, self->known_text) == 0))
    {
        free(text);
        return NULL;
    }
    int length;
    rune *characters = utf8_code_points(text, &length);
    Scrap *scrap = scrap_of_characters(MARK_NON_INCLUSIVE, characters, length);
    free(characters);
    free(self->known_text);
    self->known_text = text;
    return scrap;
}
