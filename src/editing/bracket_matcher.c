#include "bracket_matcher.h"

#include <stdlib.h>

#include "foundation/memory.h"

static bool is_opening(rune c)
{
    return c == '(' || c == '[' || c == '{';
}

static bool is_closing(rune c)
{
    return c == ')' || c == ']' || c == '}';
}

static rune partner_of(rune c)
{
    switch (c)
    {
        case '(':
            return ')';
        case ')':
            return '(';
        case '[':
            return ']';
        case ']':
            return '[';
        case '{':
            return '}';
        case '}':
            return '{';
        default:
            return -1;
    }
}

static bool starts_pair(rune c, int step)
{
    return step > 0 ? is_opening(c) : is_closing(c);
}

bool bracket_matcher_starts_pair(rune c, bool is_forward)
{
    return starts_pair(c, is_forward ? 1 : -1);
}

static bool ends_pair(rune c, int step)
{
    return step > 0 ? is_closing(c) : is_opening(c);
}

/* One line's brackets that count: those outside strings ("..."), and not a character literal such as '('. */
typedef struct LineBrackets
{
    int line;          /* the line `counts` is for, or -1 */
    bool *counts;      /* owned; one for each character of the line */
    int capacity;
} LineBrackets;

static void line_brackets_read(LineBrackets *self, const RuneList *text, int line)
{
    if (text->length > self->capacity)
    {
        self->capacity = text->length;
        self->counts = mem_realloc(self->counts, sizeof(bool) * (size_t)self->capacity);
    }
    self->line = line;
    bool is_in_string = false;
    for (int i = 0; i < text->length; i++)
    {
        rune c = text->data[i];
        bool is_literal = c != '\'' && i > 0 && i + 1 < text->length && text->data[i - 1] == '\'' && text->data[i + 1] == '\'';
        self->counts[i] = !is_in_string && !is_literal;
        if (c == '\\' && is_in_string && i + 1 < text->length)
        {
            self->counts[++i] = false; /* An escaped character, such as \" */
        }
        else if (c == '"')
        {
            is_in_string = !is_in_string;
            self->counts[i] = false;
        }
    }
}

/* True if the character at `at` is a bracket that counts. */
static bool counts(LineBrackets *self, const RuneList *lines, TextPosition at)
{
    if (self->line != at.line)
    {
        line_brackets_read(self, &lines[at.line], at.line);
    }
    return self->counts[at.index];
}

/* The place after `at` in the direction of the search; false at the end (or the start) of the text. */
static bool advance(const RuneList *lines, int line_count, int step, TextPosition *at)
{
    at->index += step;
    while (at->index < 0 || at->index >= lines[at->line].length)
    {
        at->line += step;
        if (at->line < 0 || at->line >= line_count)
        {
            return false;
        }
        at->index = step > 0 ? 0 : lines[at->line].length - 1;
    }
    return true;
}

/*
 * Searches in the direction of `step` (1 or -1). `pending` holds the brackets met that still wait for their partner, the latest
 * last; a bracket that ends a pair takes the latest one of its kind, and those after it, which have no partner, are dropped.
 */
static bool search(const RuneList *lines, int line_count, TextPosition from, int step, TextPosition *found)
{
    if (from.line < 0 || from.line >= line_count || from.index < 0)
    {
        return false;
    }
    LineBrackets brackets = { -1, NULL, 0 };
    const RuneList *first = &lines[from.line];
    bool is_on_start = from.index < first->length && starts_pair(first->data[from.index], step) && counts(&brackets, lines, from);
    RuneList pending;
    runelist_init(&pending);
    if (is_on_start)
    {
        runelist_add(&pending, first->data[from.index]);
    }
    if (step < 0 && from.index > first->length)
    {
        from.index = first->length; /* From virtual space past the end of the line: the line's last character comes first. */
    }
    bool is_found = false;
    TextPosition at = from;
    while (!is_found && advance(lines, line_count, step, &at))
    {
        rune c = lines[at.line].data[at.index];
        if (!(starts_pair(c, step) || ends_pair(c, step)) || !counts(&brackets, lines, at))
        {
            continue;
        }
        if (starts_pair(c, step))
        {
            runelist_add(&pending, c);
            continue;
        }
        if (pending.length == 0)
        {
            is_found = true; /* The end of the pair around `from`. */
            break;
        }
        int partner = pending.length - 1;
        while (partner >= 0 && pending.data[partner] != partner_of(c))
        {
            partner--;
        }
        if (partner >= 0)
        {
            pending.length = partner;
            is_found = is_on_start && partner == 0;
        }
        /* Else a stray bracket, with no partner among those met: it is passed over. */
    }
    runelist_free(&pending);
    free(brackets.counts);
    if (is_found)
    {
        *found = at;
    }
    return is_found;
}

bool bracket_matcher_forward(const RuneList *lines, int line_count, TextPosition from, TextPosition *found)
{
    return search(lines, line_count, from, 1, found);
}

bool bracket_matcher_backward(const RuneList *lines, int line_count, TextPosition from, TextPosition *found)
{
    return search(lines, line_count, from, -1, found);
}
