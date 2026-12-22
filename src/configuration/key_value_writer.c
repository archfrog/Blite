#include "key_value_writer.h"

void key_value_writer_init(KeyValueWriter *self)
{
    sb_init(&self->text);
}

void key_value_writer_free(KeyValueWriter *self)
{
    sb_free(&self->text);
}

void key_value_writer_comment(KeyValueWriter *self, const char *text)
{
    sb_append(&self->text, "# ");
    sb_append(&self->text, text);
    sb_append_char(&self->text, '\n');
}

void key_value_writer_section(KeyValueWriter *self, const char *name)
{
    if (self->text.length > 0)
    {
        sb_append_char(&self->text, '\n');
    }
    sb_append_format(&self->text, "[%s]\n", name);
}

static bool is_blank_byte(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

bool key_value_writer_block(KeyValueWriter *self, const char *text, size_t length)
{
    while (length > 0 && is_blank_byte(text[length - 1]))
    {
        length--;
    }
    if (length == 0)
    {
        return false;
    }
    if (self->text.length > 0)
    {
        sb_append_char(&self->text, '\n');
    }
    for (size_t i = 0; i < length; i++)
    {
        if (text[i] == '\r')
        {
            sb_append_char(&self->text, '\n');
            if (i + 1 < length && text[i + 1] == '\n')
            {
                i++;
            }
        }
        else
        {
            sb_append_char(&self->text, text[i]);
        }
    }
    sb_append_char(&self->text, '\n');
    return true;
}

void key_value_writer_string(KeyValueWriter *self, const char *key, const char *value)
{
    StringBuilder *text = &self->text;
    sb_append_format(text, "%s = \"", key);
    for (const unsigned char *p = (const unsigned char *)value; *p != '\0'; p++)
    {
        switch (*p)
        {
            case '"':
                sb_append(text, "\\\"");
                break;
            case '\\':
                sb_append(text, "\\\\");
                break;
            case '\t':
                sb_append(text, "\\t");
                break;
            case '\n':
                sb_append(text, "\\n");
                break;
            case '\r':
                sb_append(text, "\\r");
                break;
            default:
                if (*p < 0x20 || *p == 0x7F)
                {
                    sb_append_format(text, "\\x%02X", (unsigned int)*p);
                }
                else
                {
                    sb_append_char(text, (char)*p);
                }
                break;
        }
    }
    sb_append(text, "\"\n");
}

void key_value_writer_int(KeyValueWriter *self, const char *key, int value)
{
    sb_append_format(&self->text, "%s = %d\n", key, value);
}

void key_value_writer_word(KeyValueWriter *self, const char *key, const char *word)
{
    sb_append_format(&self->text, "%s = %s\n", key, word);
}

void key_value_writer_yes_no(KeyValueWriter *self, const char *key, int value)
{
    key_value_writer_word(self, key, value ? "yes" : "no");
}

const char *key_value_writer_text(const KeyValueWriter *self)
{
    return sb_text(&self->text);
}

size_t key_value_writer_length(const KeyValueWriter *self)
{
    return self->text.length;
}
