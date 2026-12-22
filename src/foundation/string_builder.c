#include "string_builder.h"

#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "memory.h"
#include "utf8.h"

void sb_init(StringBuilder *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void sb_free(StringBuilder *self)
{
    free(self->data);
    sb_init(self);
}

void sb_clear(StringBuilder *self)
{
    self->length = 0;
    if (self->data != NULL)
    {
        self->data[0] = '\0';
    }
}

static void reserve(StringBuilder *self, size_t extra)
{
    size_t needed = self->length + extra + 1;
    if (needed <= self->capacity)
    {
        return;
    }
    size_t capacity = self->capacity < 32 ? 32 : self->capacity;
    while (capacity < needed)
    {
        capacity *= 2;
    }
    self->data = mem_realloc(self->data, capacity);
    self->capacity = capacity;
}

void sb_append_n(StringBuilder *self, const char *text, size_t length)
{
    reserve(self, length);
    memcpy(self->data + self->length, text, length);
    self->length += length;
    self->data[self->length] = '\0';
}

void sb_append(StringBuilder *self, const char *text)
{
    sb_append_n(self, text, strlen(text));
}

void sb_append_char(StringBuilder *self, char character)
{
    reserve(self, 1);
    self->data[self->length++] = character;
    self->data[self->length] = '\0';
}

void sb_append_repeat(StringBuilder *self, char character, int count)
{
    for (int i = 0; i < count; i++)
    {
        sb_append_char(self, character);
    }
}

void sb_append_code_point(StringBuilder *self, rune code_point)
{
    char buffer[4];
    int length = utf8_encode(code_point, buffer);
    sb_append_n(self, buffer, (size_t)length);
}

void sb_append_code_points(StringBuilder *self, const rune *code_points, int count)
{
    for (int i = 0; i < count; i++)
    {
        sb_append_code_point(self, code_points[i]);
    }
}

void sb_append_int(StringBuilder *self, long value)
{
    sb_append_format(self, "%ld", value);
}

void sb_append_format(StringBuilder *self, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    va_list copy;
    va_copy(copy, arguments);
    int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (length > 0)
    {
        reserve(self, (size_t)length);
        vsnprintf(self->data + self->length, (size_t)length + 1, format, arguments);
        self->length += (size_t)length;
    }
    va_end(arguments);
}

void sb_truncate(StringBuilder *self, size_t length)
{
    if (length < self->length)
    {
        self->length = length;
        self->data[length] = '\0';
    }
}

const char *sb_text(const StringBuilder *self)
{
    if (self->data == NULL)
    {
        return "";
    }
    return self->data;
}

char *sb_take(StringBuilder *self)
{
    char *text = self->data;
    if (text == NULL)
    {
        text = mem_strdup("");
    }
    sb_init(self);
    return text;
}
