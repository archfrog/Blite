#include "line_ending.h"

static const LineEnding all_line_endings[] = { LINE_ENDING_LF, LINE_ENDING_CRLF, LINE_ENDING_CR };

LineEnding line_ending_default(void)
{
#ifdef _WIN32
    return LINE_ENDING_CRLF;
#else
    return LINE_ENDING_LF;
#endif
}

LineEnding line_ending_detect(const char *data, size_t length, LineEnding fallback)
{
    size_t lf_count = 0;
    size_t crlf_count = 0;
    size_t cr_count = 0;
    for (size_t i = 0; i < length; i++)
    {
        if (data[i] == '\r')
        {
            cr_count++;
        }
        else if (data[i] == '\n')
        {
            lf_count++;
            if (i > 0 && data[i - 1] == '\r')
            {
                crlf_count++;
            }
        }
    }
    size_t lone_lf_count = lf_count - crlf_count;
    size_t lone_cr_count = cr_count - crlf_count;
    if (crlf_count == 0 && lone_lf_count == 0 && lone_cr_count == 0)
    {
        return fallback;
    }
    if (lone_lf_count >= crlf_count && lone_lf_count >= lone_cr_count)
    {
        return LINE_ENDING_LF;
    }
    return crlf_count >= lone_cr_count ? LINE_ENDING_CRLF : LINE_ENDING_CR;
}

const char *line_ending_text(LineEnding line_ending)
{
    switch (line_ending)
    {
        case LINE_ENDING_CRLF:
            return "\r\n";
        case LINE_ENDING_CR:
            return "\r";
        default:
            return "\n";
    }
}

const char *line_ending_name(LineEnding line_ending)
{
    switch (line_ending)
    {
        case LINE_ENDING_CRLF:
            return "CRLF";
        case LINE_ENDING_CR:
            return "CR";
        default:
            return "LF";
    }
}

/* True if `text` is `name` (upper case), ignoring ASCII case. */
static bool is_name(const char *text, const char *name)
{
    while (*text != '\0' && *name != '\0')
    {
        char c = *text;
        if (c >= 'a' && c <= 'z')
        {
            c = (char)(c - 'a' + 'A');
        }
        if (c != *name)
        {
            return false;
        }
        text++;
        name++;
    }
    return *text == *name;
}

bool line_ending_parse(const char *name, LineEnding *line_ending)
{
    for (size_t i = 0; i < sizeof all_line_endings / sizeof all_line_endings[0]; i++)
    {
        if (is_name(name, line_ending_name(all_line_endings[i])))
        {
            *line_ending = all_line_endings[i];
            return true;
        }
    }
    return false;
}
