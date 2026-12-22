#include "markdown_inline.h"

#include <stdlib.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/utf8.h"

/* The text being read, as characters; `out` is what it becomes. */
typedef struct InlineReader
{
    rune *text; /* owned */
    int length;
    StyledText *out;
} InlineReader;

static bool is_ascii_punctuation(rune c)
{
    return c >= 0x21 && c <= 0x7E && !(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z');
}

static bool is_space(rune c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static bool is_alphanumeric(rune c)
{
    return unicode_is_letter(c) || unicode_is_digit(c);
}

static int run_length(const InlineReader *self, int at, rune c)
{
    int end = at;
    while (end < self->length && self->text[end] == c)
    {
        end++;
    }
    return end - at;
}

/* Adds a character, as one space for a run of white space, and none at the start. */
static void add(InlineReader *self, rune c, TextStyle style)
{
    StyledText *out = self->out;
    if (is_space(c))
    {
        if (out->text.length == 0 || out->text.data[out->text.length - 1] == ' ')
        {
            return;
        }
        c = ' ';
    }
    styled_text_add(out, c, style);
}

/* The end of the code span whose backticks start at `at`, or -1: the next run of exactly as many backticks. */
static int code_span_end(const InlineReader *self, int at, int end)
{
    int ticks = run_length(self, at, '`');
    for (int i = at + ticks; i < end;)
    {
        if (self->text[i] == '`')
        {
            int run = run_length(self, i, '`');
            if (run == ticks)
            {
                return i;
            }
            i += run;
        }
        else
        {
            i++;
        }
    }
    return -1;
}

/* Adds a code span from `at`, whose closing backticks are at `close`; returns the index after them. */
static int read_code_span(InlineReader *self, int at, int close)
{
    int ticks = run_length(self, at, '`');
    int start = at + ticks;
    int end = close;
    bool is_padded = end - start >= 2 && self->text[start] == ' ' && self->text[end - 1] == ' ';
    if (is_padded)
    {
        start++;
        end--;
    }
    for (int i = start; i < end; i++)
    {
        rune c = self->text[i];
        styled_text_add(self->out, c == '\n' ? ' ' : c, TEXT_CODE);
    }
    return close + ticks;
}

/*
 * The start of the delimiter run that closes one opened at `at` with `width` characters (`*`, `**`, `_` or `__`), or -1. Code
 * spans are passed over, and so are runs of another width, which belong to emphasis inside.
 */
static int emphasis_end(const InlineReader *self, int at, int width, int end)
{
    rune c = self->text[at];
    for (int i = at + width; i < end;)
    {
        rune here = self->text[i];
        if (here == '\\')
        {
            i += 2;
            continue;
        }
        if (here == '`')
        {
            int close = code_span_end(self, i, end);
            i = close < 0 ? i + 1 : close + run_length(self, close, '`');
            continue;
        }
        if (here != c)
        {
            i++;
            continue;
        }
        int run = run_length(self, i, c);
        bool is_after_text = i > at + width && !is_space(self->text[i - 1]);
        bool is_word_end = c != '_' || i + run >= end || !is_alphanumeric(self->text[i + run]);
        if (run == width && is_after_text && is_word_end)
        {
            return i;
        }
        i += run;
    }
    return -1;
}

/* The index of the `]` that closes the `[` at `at`, with brackets inside counted, or -1. */
static int bracket_end(const InlineReader *self, int at, int end)
{
    int depth = 0;
    for (int i = at; i < end; i++)
    {
        rune c = self->text[i];
        if (c == '\\')
        {
            i++;
        }
        else if (c == '`')
        {
            int close = code_span_end(self, i, end);
            if (close >= 0)
            {
                i = close + run_length(self, close, '`') - 1;
            }
        }
        else if (c == '[')
        {
            depth++;
        }
        else if (c == ']' && --depth == 0)
        {
            return i;
        }
    }
    return -1;
}

/* The index of the `)` that closes the `(` at `at`, with parentheses inside counted, or -1. */
static int parenthesis_end(const InlineReader *self, int at, int end)
{
    int depth = 0;
    for (int i = at; i < end; i++)
    {
        rune c = self->text[i];
        if (c == '(')
        {
            depth++;
        }
        else if (c == ')' && --depth == 0)
        {
            return i;
        }
        else if (c == '\n')
        {
            return -1;
        }
    }
    return -1;
}

/* The link target between the parentheses (from, to): without a title ("...") and the spaces around it; malloc'd. */
static char *link_target(const InlineReader *self, int from, int to)
{
    while (from < to && is_space(self->text[from]))
    {
        from++;
    }
    int end = from;
    while (end < to && !is_space(self->text[end]))
    {
        end++;
    }
    int start = from;
    if (end > start && self->text[start] == '<' && self->text[end - 1] == '>')
    {
        start++;
        end--;
    }
    return utf8_from_code_points(self->text + start, end - start);
}

static bool starts_with(const InlineReader *self, int at, int end, const char *ascii)
{
    int length = (int)strlen(ascii);
    if (end - at < length)
    {
        return false;
    }
    for (int i = 0; i < length; i++)
    {
        if (self->text[at + i] != (rune)(unsigned char)ascii[i])
        {
            return false;
        }
    }
    return true;
}

typedef struct Entity
{
    const char *name;
    rune character;
} Entity;

static const Entity entities[] =
{
    { "&amp;", '&' },
    { "&lt;", '<' },
    { "&gt;", '>' },
    { "&quot;", '"' },
    { "&nbsp;", 0xA0 },
    { "&ndash;", 0x2013 },
    { "&mdash;", 0x2014 },
};

static void read_range(InlineReader *self, int from, int to, TextStyle style);

/* Reads what starts at `at` if it is a link or an image; returns the index after it, or -1 if it is neither. */
static int read_link(InlineReader *self, int at, int to, TextStyle style)
{
    bool is_image = self->text[at] == '!';
    int open = is_image ? at + 1 : at;
    int close = bracket_end(self, open, to);
    if (close < 0 || close + 1 >= to || self->text[close + 1] != '(')
    {
        return -1;
    }
    int target_end = parenthesis_end(self, close + 1, to);
    if (target_end < 0)
    {
        return -1;
    }
    if (is_image)
    {
        read_range(self, open + 1, close, TEXT_EMPHASIS);
        return target_end + 1;
    }
    int start = self->out->text.length;
    read_range(self, open + 1, close, style == TEXT_PLAIN ? TEXT_LINK : style);
    if (self->out->text.length > start)
    {
        char *target = link_target(self, close + 2, target_end);
        styled_text_add_link(self->out, start, target);
        free(target);
    }
    return target_end + 1;
}

/* Reads an autolink (<https://...>) or an HTML comment at `at`; returns the index after it, or -1 if it is neither. */
static int read_angle(InlineReader *self, int at, int to)
{
    if (starts_with(self, at, to, "<!--"))
    {
        for (int i = at + 4; i + 2 < to; i++)
        {
            if (self->text[i] == '-' && self->text[i + 1] == '-' && self->text[i + 2] == '>')
            {
                return i + 3;
            }
        }
        return -1;
    }
    bool is_url = starts_with(self, at + 1, to, "https://") || starts_with(self, at + 1, to, "http://") ||
                  starts_with(self, at + 1, to, "mailto:");
    if (!is_url)
    {
        return -1;
    }
    int end = at + 1;
    while (end < to && self->text[end] != '>' && !is_space(self->text[end]))
    {
        end++;
    }
    if (end >= to || self->text[end] != '>')
    {
        return -1;
    }
    int start = self->out->text.length;
    for (int i = at + 1; i < end; i++)
    {
        add(self, self->text[i], TEXT_LINK);
    }
    char *target = utf8_from_code_points(self->text + at + 1, end - at - 1);
    styled_text_add_link(self->out, start, target);
    free(target);
    return end + 1;
}

/* Reads an entity at `at`; returns the index after it, or -1 if it is not one of `entities`. */
static int read_entity(InlineReader *self, int at, int to, TextStyle style)
{
    for (size_t i = 0; i < sizeof(entities) / sizeof(entities[0]); i++)
    {
        if (starts_with(self, at, to, entities[i].name))
        {
            add(self, entities[i].character, style);
            return at + (int)strlen(entities[i].name);
        }
    }
    return -1;
}

static void read_range(InlineReader *self, int from, int to, TextStyle style)
{
    int i = from;
    while (i < to)
    {
        rune c = self->text[i];
        int next = -1;
        if (c == '\\' && i + 1 < to && is_ascii_punctuation(self->text[i + 1]))
        {
            add(self, self->text[i + 1], style);
            next = i + 2;
        }
        else if (c == '`')
        {
            int close = code_span_end(self, i, to);
            next = close < 0 ? -1 : read_code_span(self, i, close);
            if (next < 0)
            {
                int ticks = run_length(self, i, '`');
                for (int k = 0; k < ticks; k++)
                {
                    add(self, '`', style);
                }
                next = i + ticks;
            }
        }
        else if (c == '*' || c == '_')
        {
            int run = run_length(self, i, c);
            int width = run >= 2 ? 2 : 1;
            bool can_open = i + width < to && !is_space(self->text[i + width]) &&
                            (c != '_' || i == 0 || !is_alphanumeric(self->text[i - 1]));
            int close = can_open && run <= 2 ? emphasis_end(self, i, width, to) : -1;
            if (close >= 0)
            {
                TextStyle inner = width == 2 ? TEXT_STRONG : TEXT_EMPHASIS;
                read_range(self, i + width, close, style == TEXT_LINK ? TEXT_LINK : inner);
                next = close + width;
            }
            else
            {
                for (int k = 0; k < run; k++)
                {
                    add(self, c, style);
                }
                next = i + run;
            }
        }
        else if (c == '[' || (c == '!' && i + 1 < to && self->text[i + 1] == '['))
        {
            next = read_link(self, i, to, style);
        }
        else if (c == '<')
        {
            next = read_angle(self, i, to);
        }
        else if (c == '&')
        {
            next = read_entity(self, i, to, style);
        }
        if (next < 0)
        {
            add(self, c, style);
            next = i + 1;
        }
        i = next;
    }
}

void markdown_inline_parse(const char *text, StyledText *out)
{
    InlineReader reader;
    reader.text = utf8_code_points(text, &reader.length);
    reader.out = out;
    read_range(&reader, 0, reader.length, TEXT_PLAIN);
    while (out->text.length > 0 && out->text.data[out->text.length - 1] == ' ')
    {
        out->text.length--;
        out->styles.length--;
    }
    for (int i = 0; i < out->link_count; i++)
    {
        StyledLink *link = &out->links[i];
        if (link->start + link->length > out->text.length)
        {
            link->length = out->text.length - link->start;
        }
    }
    free(reader.text);
}
