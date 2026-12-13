#include "string_builder.h"

#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "memory.h"
#include "utf8.h"

void sb_init(StringBuilder *sb)
{
    sb->data = NULL;
    sb->length = 0;
    sb->capacity = 0;
}

void sb_free(StringBuilder *sb)
{
    free(sb->data);
    sb_init(sb);
}

void sb_clear(StringBuilder *sb)
{
    sb->length = 0;
    if (sb->data != NULL)
    {
        sb->data[0] = '\0';
    }
}

static void reserve(StringBuilder *sb, size_t extra)
{
    size_t needed = sb->length + extra + 1;
    if (needed <= sb->capacity)
    {
        return;
    }
    size_t capacity = sb->capacity < 32 ? 32 : sb->capacity;
    while (capacity < needed)
    {
        capacity *= 2;
    }
    sb->data = mem_realloc(sb->data, capacity);
    sb->capacity = capacity;
}

void sb_append_n(StringBuilder *sb, const char *text, size_t length)
{
    reserve(sb, length);
    memcpy(sb->data + sb->length, text, length);
    sb->length += length;
    sb->data[sb->length] = '\0';
}

void sb_append(StringBuilder *sb, const char *text)
{
    sb_append_n(sb, text, strlen(text));
}

void sb_append_char(StringBuilder *sb, char character)
{
    reserve(sb, 1);
    sb->data[sb->length++] = character;
    sb->data[sb->length] = '\0';
}

void sb_append_repeat(StringBuilder *sb, char character, int count)
{
    for (int i = 0; i < count; i++)
    {
        sb_append_char(sb, character);
    }
}

void sb_append_code_point(StringBuilder *sb, int code_point)
{
    char buffer[4];
    int length = utf8_encode(code_point, buffer);
    sb_append_n(sb, buffer, (size_t)length);
}

void sb_append_code_points(StringBuilder *sb, const int *code_points, int count)
{
    for (int i = 0; i < count; i++)
    {
        sb_append_code_point(sb, code_points[i]);
    }
}

void sb_append_int(StringBuilder *sb, long value)
{
    sb_append_format(sb, "%ld", value);
}

void sb_append_format(StringBuilder *sb, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    va_list copy;
    va_copy(copy, arguments);
    int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (length > 0)
    {
        reserve(sb, (size_t)length);
        vsnprintf(sb->data + sb->length, (size_t)length + 1, format, arguments);
        sb->length += (size_t)length;
    }
    va_end(arguments);
}

void sb_truncate(StringBuilder *sb, size_t length)
{
    if (length < sb->length)
    {
        sb->length = length;
        sb->data[length] = '\0';
    }
}

const char *sb_text(const StringBuilder *sb)
{
    if (sb->data == NULL)
    {
        return "";
    }
    return sb->data;
}

char *sb_take(StringBuilder *sb)
{
    char *text = sb->data;
    if (text == NULL)
    {
        text = mem_strdup("");
    }
    sb_init(sb);
    return text;
}
