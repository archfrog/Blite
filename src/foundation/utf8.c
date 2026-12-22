#include "utf8.h"

#include <string.h>

#include "memory.h"
#include "string_builder.h"

static bool is_valid_scalar(rune code_point)
{
    return code_point >= 0 && code_point <= 0x10FFFF && !(code_point >= 0xD800 && code_point <= 0xDFFF);
}

int utf8_encode(rune code_point, char *buffer)
{
    unsigned int c = (unsigned int)code_point;
    if (!is_valid_scalar(code_point))
    {
        c = UTF8_REPLACEMENT;
    }
    if (c < 0x80)
    {
        buffer[0] = (char)c;
        return 1;
    }
    if (c < 0x800)
    {
        buffer[0] = (char)(0xC0 | (c >> 6));
        buffer[1] = (char)(0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000)
    {
        buffer[0] = (char)(0xE0 | (c >> 12));
        buffer[1] = (char)(0x80 | ((c >> 6) & 0x3F));
        buffer[2] = (char)(0x80 | (c & 0x3F));
        return 3;
    }
    buffer[0] = (char)(0xF0 | (c >> 18));
    buffer[1] = (char)(0x80 | ((c >> 12) & 0x3F));
    buffer[2] = (char)(0x80 | ((c >> 6) & 0x3F));
    buffer[3] = (char)(0x80 | (c & 0x3F));
    return 4;
}

int utf8_decode(const char *text, size_t length, rune *code_point, int *complete)
{
    const unsigned char *bytes = (const unsigned char *)text;
    if (complete != NULL)
    {
        *complete = 1;
    }
    unsigned char first = bytes[0];
    if (first < 0x80)
    {
        *code_point = first;
        return 1;
    }
    int needed;
    rune value;
    int minimum;
    if (first >= 0xC2 && first <= 0xDF)
    {
        needed = 1;
        value = first & 0x1F;
        minimum = 0x80;
    }
    else if (first >= 0xE0 && first <= 0xEF)
    {
        needed = 2;
        value = first & 0x0F;
        minimum = 0x800;
    }
    else if (first >= 0xF0 && first <= 0xF4)
    {
        needed = 3;
        value = first & 0x07;
        minimum = 0x10000;
    }
    else
    {
        *code_point = UTF8_REPLACEMENT;
        return 1;
    }
    for (int i = 1; i <= needed; i++)
    {
        if ((size_t)i >= length)
        {
            if (complete != NULL)
            {
                *complete = 0;
            }
            *code_point = UTF8_REPLACEMENT;
            return 1;
        }
        if ((bytes[i] & 0xC0) != 0x80)
        {
            *code_point = UTF8_REPLACEMENT;
            return 1;
        }
        value = (value << 6) | (bytes[i] & 0x3F);
    }
    if (value < minimum || !is_valid_scalar(value))
    {
        *code_point = UTF8_REPLACEMENT;
        return 1;
    }
    *code_point = value;
    return needed + 1;
}

bool utf8_is_valid(const char *text, size_t length)
{
    size_t position = 0;
    while (position < length)
    {
        rune code_point;
        int complete;
        int used = utf8_decode(text + position, length - position, &code_point, &complete);
        if (code_point == UTF8_REPLACEMENT)
        {
            const unsigned char *bytes = (const unsigned char *)text + position;
            bool encoded_replacement = length - position >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBF && bytes[2] == 0xBD;
            if (!encoded_replacement)
            {
                return false;
            }
        }
        position += (size_t)used;
    }
    return true;
}

void utf8_to_code_points(const char *text, RuneList *out)
{
    size_t length = strlen(text);
    size_t position = 0;
    while (position < length)
    {
        rune code_point;
        position += (size_t)utf8_decode(text + position, length - position, &code_point, NULL);
        runelist_add(out, code_point);
    }
}

rune *utf8_code_points(const char *text, int *count)
{
    RuneList list;
    runelist_init(&list);
    utf8_to_code_points(text, &list);
    *count = list.length;
    return runelist_take(&list);
}

char *utf8_from_code_points(const rune *code_points, int count)
{
    StringBuilder sb;
    sb_init(&sb);
    sb_append_code_points(&sb, code_points, count);
    return sb_take(&sb);
}

int utf8_length(const char *text)
{
    int count = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p != 0; p++)
    {
        if ((*p & 0xC0) != 0x80)
        {
            count++;
        }
    }
    return count;
}
