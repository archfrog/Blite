#include "color_depth.h"

#include <stdlib.h>
#include <string.h>

ColorDepth color_depth_detect(void)
{
#ifdef _WIN32
    return COLOR_DEPTH_256;
#else
    const char *term = getenv("TERM");
    if (term == NULL)
    {
        term = "";
    }
    if (strcmp(term, "linux") == 0 || strcmp(term, "dumb") == 0 || strncmp(term, "vt", 2) == 0)
    {
        return COLOR_DEPTH_16;
    }
    if (strstr(term, "256color") != NULL || strstr(term, "direct") != NULL)
    {
        return COLOR_DEPTH_256;
    }
    const char *color_term = getenv("COLORTERM");
    if (color_term != NULL && (strcmp(color_term, "truecolor") == 0 || strcmp(color_term, "24bit") == 0))
    {
        return COLOR_DEPTH_256;
    }
    return COLOR_DEPTH_16;
#endif
}

bool color_depth_parse(const char *text, ColorDepth *depth)
{
    while (*text == ' ')
    {
        text++;
    }
    size_t length = strlen(text);
    while (length > 0 && text[length - 1] == ' ')
    {
        length--;
    }
    if ((length == 2 && strncmp(text, "16", 2) == 0) || (length == 1 && text[0] == '8'))
    {
        *depth = COLOR_DEPTH_16;
        return true;
    }
    if (length == 3 && strncmp(text, "256", 3) == 0)
    {
        *depth = COLOR_DEPTH_256;
        return true;
    }
    return false;
}

const char *color_depth_name(ColorDepth depth)
{
    return depth == COLOR_DEPTH_256 ? "256" : "16";
}
