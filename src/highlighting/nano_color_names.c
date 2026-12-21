#include "nano_color_names.h"

#include <string.h>

#include "rendering/xterm256_palette.h"

static const char *basic_names[] = { "black", "red", "green", "yellow", "blue", "magenta", "cyan", "white" };

static const char *bright_names[] =
{
    "brightblack", "brightred", "brightgreen", "brightyellow", "brightblue", "brightmagenta", "brightcyan", "brightwhite",
};

typedef struct Shade
{
    const char *name;
    int index;
} Shade;

static const Shade shades[] =
{
    { "pink", 204 }, { "purple", 163 }, { "mauve", 134 }, { "lagoon", 38 }, { "mint", 48 }, { "lime", 148 },
    { "peach", 215 }, { "orange", 208 }, { "latte", 137 }, { "rosy", 175 }, { "beet", 127 }, { "plum", 98 },
    { "sea", 32 }, { "sky", 111 }, { "slate", 66 }, { "teal", 35 }, { "sage", 107 }, { "brown", 100 },
    { "ocher", 142 }, { "sand", 186 }, { "tawny", 136 }, { "brick", 166 }, { "crimson", 161 },
};

int nano_color_basic_index(const char *name)
{
    if (strcmp(name, "grey") == 0 || strcmp(name, "gray") == 0)
    {
        return 8;
    }
    int offset = 0;
    if (strncmp(name, "bright", 6) == 0)
    {
        offset = 8;
        name += 6;
    }
    else if (strncmp(name, "light", 5) == 0)
    {
        offset = 8;
        name += 5;
    }
    for (int i = 0; i < 8; i++)
    {
        if (strcmp(basic_names[i], name) == 0)
        {
            return i + offset;
        }
    }
    return -1;
}

const char *nano_color_basic_name(int index)
{
    if (index >= 8)
    {
        return bright_names[index - 8];
    }
    return basic_names[index];
}

static int hex_digit(char c)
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

int nano_color_palette_index(const char *name)
{
    for (size_t i = 0; i < sizeof(shades) / sizeof(shades[0]); i++)
    {
        if (strcmp(shades[i].name, name) == 0)
        {
            return shades[i].index;
        }
    }
    if (strlen(name) == 4 && name[0] == '#')
    {
        int red = hex_digit(name[1]);
        int green = hex_digit(name[2]);
        int blue = hex_digit(name[3]);
        if (red >= 0 && green >= 0 && blue >= 0)
        {
            return xterm256_from_hex_digits(red, green, blue);
        }
    }
    return -1;
}
