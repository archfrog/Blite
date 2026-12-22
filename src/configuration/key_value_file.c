#include "key_value_file.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"

struct KeyValueFile
{
    KeyValueSection *sections;
    int length;
    int capacity;
    int skipped_lines;
    size_t text_length;
};

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

static bool is_comment_start(char c)
{
    return c == '#' || c == ';';
}

static bool is_key_character(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}

static int hex_digit_value(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

/* A line without the blanks around it: [*start, *end). */
static void trim(const char **start, const char **end)
{
    while (*start < *end && is_blank(**start))
    {
        (*start)++;
    }
    while (*end > *start && is_blank((*end)[-1]))
    {
        (*end)--;
    }
}

/* True if nothing but blanks and perhaps a comment is left from `p` on. */
static bool is_rest_ignored(const char *p, const char *end)
{
    while (p < end && is_blank(*p))
    {
        p++;
    }
    return p == end || is_comment_start(*p);
}

/* The end of an unquoted value: where a comment starts, which is at the value's beginning or after a blank, or `end`. */
static const char *find_comment(const char *start, const char *end)
{
    for (const char *p = start; p < end; p++)
    {
        if (is_comment_start(*p) && (p == start || is_blank(p[-1])))
        {
            return p;
        }
    }
    return end;
}

/*
 * Unescapes the quoted string that starts at `p` (on the opening quote) into `value`. Returns false if it is not terminated, has
 * a bad escape or a NUL, or is followed by anything but blanks and a comment.
 */
static bool parse_quoted(const char *p, const char *end, StringBuilder *value)
{
    p++;
    while (p < end && *p != '"')
    {
        char c = *p++;
        if (c == '\0')
        {
            return false;
        }
        if (c != '\\')
        {
            sb_append_char(value, c);
            continue;
        }
        if (p >= end)
        {
            return false;
        }
        char escape = *p++;
        switch (escape)
        {
            case '"':
            case '\\':
                sb_append_char(value, escape);
                break;
            case 't':
                sb_append_char(value, '\t');
                break;
            case 'n':
                sb_append_char(value, '\n');
                break;
            case 'r':
                sb_append_char(value, '\r');
                break;
            case 'x':
            {
                int high = p < end ? hex_digit_value(p[0]) : -1;
                int low = p + 1 < end ? hex_digit_value(p[1]) : -1;
                if (high < 0 || low < 0 || (high == 0 && low == 0))
                {
                    return false;
                }
                sb_append_char(value, (char)(high * 16 + low));
                p += 2;
                break;
            }
            default:
                return false;
        }
    }
    if (p >= end)
    {
        return false;
    }
    return is_rest_ignored(p + 1, end);
}

static KeyValueSection *add_section(KeyValueFile *self, const char *name, int line_number)
{
    if (self->length >= self->capacity)
    {
        self->capacity = mem_grow(self->capacity, self->length + 1);
        self->sections = mem_realloc(self->sections, sizeof(KeyValueSection) * (size_t)self->capacity);
    }
    KeyValueSection *section = &self->sections[self->length++];
    key_value_section_init(section, name, line_number);
    return section;
}

/* Parses "[name]", perhaps with a comment after it; returns false if the line is not a valid section line. */
static bool parse_section_line(KeyValueFile *self, const char *start, const char *end, int line_number)
{
    const char *bracket = memchr(start, ']', (size_t)(end - start));
    if (bracket == NULL || !is_rest_ignored(bracket + 1, end))
    {
        return false;
    }
    const char *name_start = start + 1;
    const char *name_end = bracket;
    trim(&name_start, &name_end);
    if (name_start == name_end)
    {
        return false;
    }
    for (const char *p = name_start; p < name_end; p++)
    {
        if (!is_key_character(*p))
        {
            return false;
        }
    }
    char *name = mem_strndup(name_start, (size_t)(name_end - name_start));
    add_section(self, name, line_number);
    free(name);
    return true;
}

/* Parses "key = value" into the last section; returns false if the line is not valid or there is no section yet. */
static bool parse_value_line(KeyValueFile *self, const char *start, const char *end)
{
    if (self->length == 0)
    {
        return false;
    }
    const char *equals = memchr(start, '=', (size_t)(end - start));
    if (equals == NULL)
    {
        return false;
    }
    const char *key_start = start;
    const char *key_end = equals;
    trim(&key_start, &key_end);
    if (key_start == key_end)
    {
        return false;
    }
    for (const char *p = key_start; p < key_end; p++)
    {
        if (!is_key_character(*p))
        {
            return false;
        }
    }
    const char *value_start = equals + 1;
    const char *value_end = end;
    trim(&value_start, &value_end);
    StringBuilder value;
    sb_init(&value);
    bool valid = true;
    if (value_start < value_end && *value_start == '"')
    {
        valid = parse_quoted(value_start, value_end, &value);
    }
    else
    {
        value_end = find_comment(value_start, value_end);
        trim(&value_start, &value_end);
        valid = memchr(value_start, '\0', (size_t)(value_end - value_start)) == NULL;
        sb_append_n(&value, value_start, (size_t)(value_end - value_start));
    }
    if (valid)
    {
        char *key = mem_strndup(key_start, (size_t)(key_end - key_start));
        key_value_section_add(&self->sections[self->length - 1], key, sb_text(&value));
        free(key);
    }
    sb_free(&value);
    return valid;
}

static void parse_line(KeyValueFile *self, const char *start, const char *end, int line_number)
{
    trim(&start, &end);
    if (start == end || *start == '#' || *start == ';')
    {
        return;
    }
    int parsed = *start == '[' ? parse_section_line(self, start, end, line_number) : parse_value_line(self, start, end);
    if (!parsed)
    {
        self->skipped_lines++;
    }
}

KeyValueFile *key_value_file_parse(const char *text, size_t length)
{
    KeyValueFile *self = mem_zalloc(sizeof(KeyValueFile));
    size_t start = 0;
    int line_number = 1;
    for (size_t i = 0; i <= length; i++)
    {
        if (i < length && text[i] != '\n' && text[i] != '\r')
        {
            continue;
        }
        int count_before = self->length;
        parse_line(self, text + start, text + i, line_number);
        if (self->length > count_before)
        {
            /* A new section starts on this line, and the previous one ends where it starts. */
            self->sections[self->length - 1].text_start = start;
            if (self->length > 1)
            {
                self->sections[self->length - 2].text_end = start;
            }
        }
        line_number++;
        if (i + 1 < length && text[i] == '\r' && text[i + 1] == '\n')
        {
            i++;
        }
        start = i + 1;
    }
    if (self->length > 0)
    {
        self->sections[self->length - 1].text_end = length;
    }
    self->text_length = length;
    return self;
}

void key_value_file_free(KeyValueFile *self)
{
    if (self == NULL)
    {
        return;
    }
    for (int i = 0; i < self->length; i++)
    {
        key_value_section_free(&self->sections[i]);
    }
    free(self->sections);
    free(self);
}

int key_value_file_section_count(const KeyValueFile *self)
{
    return self->length;
}

const KeyValueSection *key_value_file_section(const KeyValueFile *self, int index)
{
    return &self->sections[index];
}

size_t key_value_file_preamble_length(const KeyValueFile *self)
{
    return self->length > 0 ? self->sections[0].text_start : self->text_length;
}

int key_value_file_skipped_lines(const KeyValueFile *self)
{
    return self->skipped_lines;
}
