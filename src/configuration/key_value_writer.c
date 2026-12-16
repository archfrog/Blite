#include "key_value_writer.h"

void key_value_writer_init(KeyValueWriter *writer)
{
    sb_init(&writer->text);
}

void key_value_writer_free(KeyValueWriter *writer)
{
    sb_free(&writer->text);
}

void key_value_writer_comment(KeyValueWriter *writer, const char *text)
{
    sb_append(&writer->text, "# ");
    sb_append(&writer->text, text);
    sb_append_char(&writer->text, '\n');
}

void key_value_writer_section(KeyValueWriter *writer, const char *name)
{
    if (writer->text.length > 0)
    {
        sb_append_char(&writer->text, '\n');
    }
    sb_append_format(&writer->text, "[%s]\n", name);
}

static int is_blank_byte(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

int key_value_writer_block(KeyValueWriter *writer, const char *text, size_t length)
{
    while (length > 0 && is_blank_byte(text[length - 1]))
    {
        length--;
    }
    if (length == 0)
    {
        return 0;
    }
    if (writer->text.length > 0)
    {
        sb_append_char(&writer->text, '\n');
    }
    for (size_t i = 0; i < length; i++)
    {
        if (text[i] == '\r')
        {
            sb_append_char(&writer->text, '\n');
            if (i + 1 < length && text[i + 1] == '\n')
            {
                i++;
            }
        }
        else
        {
            sb_append_char(&writer->text, text[i]);
        }
    }
    sb_append_char(&writer->text, '\n');
    return 1;
}

void key_value_writer_string(KeyValueWriter *writer, const char *key, const char *value)
{
    StringBuilder *text = &writer->text;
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

void key_value_writer_int(KeyValueWriter *writer, const char *key, int value)
{
    sb_append_format(&writer->text, "%s = %d\n", key, value);
}

void key_value_writer_word(KeyValueWriter *writer, const char *key, const char *word)
{
    sb_append_format(&writer->text, "%s = %s\n", key, word);
}

void key_value_writer_yes_no(KeyValueWriter *writer, const char *key, int value)
{
    key_value_writer_word(writer, key, value ? "yes" : "no");
}

const char *key_value_writer_text(const KeyValueWriter *writer)
{
    return sb_text(&writer->text);
}

size_t key_value_writer_length(const KeyValueWriter *writer)
{
    return writer->text.length;
}
