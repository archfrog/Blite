#include "file_codec.h"

#include "foundation/memory.h"
#include "foundation/utf8.h"

DecodedText file_codec_decode(const char *data, size_t length)
{
    DecodedText decoded;
    const unsigned char *bytes = (const unsigned char *)data;
    decoded.has_byte_order_mark = length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF;
    size_t start = decoded.has_byte_order_mark ? 3 : 0;
    RuneList code_points;
    runelist_init(&code_points);
    runelist_reserve(&code_points, (int)(length - start));
    if (utf8_is_valid(data + start, length - start))
    {
        decoded.is_latin1 = false;
        size_t position = start;
        while (position < length)
        {
            rune code_point;
            position += (size_t)utf8_decode(data + position, length - position, &code_point, NULL);
            runelist_add(&code_points, code_point);
        }
    }
    else
    {
        decoded.is_latin1 = true;
        for (size_t i = start; i < length; i++)
        {
            runelist_add(&code_points, bytes[i]);
        }
    }
    decoded.length = code_points.length;
    decoded.code_points = runelist_take(&code_points);
    return decoded;
}

/* The largest code point that Latin-1 holds. */
#define LATIN1_LAST 0xFF

static bool fits_latin1(const RuneList *line)
{
    for (int i = 0; i < line->length; i++)
    {
        if (line->data[i] < 0 || line->data[i] > LATIN1_LAST)
        {
            return false;
        }
    }
    return true;
}

int file_codec_first_line_beyond_latin1(const RuneList *lines, int line_count)
{
    for (int i = 0; i < line_count; i++)
    {
        if (!fits_latin1(&lines[i]))
        {
            return i;
        }
    }
    return -1;
}

bool file_codec_encode(const RuneList *lines, int line_count, bool final_line_ending, const LineEnding *endings,
                       LineEnding line_ending, bool latin1, bool byte_order_mark, StringBuilder *output)
{
    if (byte_order_mark)
    {
        sb_append(output, "\xEF\xBB\xBF");
    }
    for (int i = 0; i < line_count; i++)
    {
        const RuneList *line = &lines[i];
        if (latin1)
        {
            if (!fits_latin1(line))
            {
                return false;
            }
            for (int j = 0; j < line->length; j++)
            {
                sb_append_char(output, (char)line->data[j]);
            }
        }
        else
        {
            sb_append_code_points(output, line->data, line->length);
        }
        if (i < line_count - 1 || final_line_ending)
        {
            sb_append(output, line_ending_text(endings != NULL ? endings[i] : line_ending));
        }
    }
    return true;
}
