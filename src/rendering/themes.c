#include "themes.h"

#include <ctype.h>
#include <string.h>

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

const int themes_standard_shades[16] = { 16, 160, 34, 178, 26, 127, 37, 251, 244, 203, 83, 227, 69, 207, 87, 231 };

/* On white: darker shades; white and bright white (nano's usual keyword colors) become dark gray and navy. */
static const int light_shades[16] = { 16, 160, 28, 136, 25, 127, 30, 240, 244, 124, 22, 130, 21, 90, 31, 18 };

/* On BRIEF blue, nano's dark colors are brightened (and its blue shown as cyan) to stay readable. */
static const BasicForeground brief_foregrounds[] =
{
    { "black", "1;30" }, { "brightblack", "1;30" }, { "grey", "1;30" }, { "gray", "1;30" }, { "slate", "37" },
    { "red", "1;31" }, { "brightred", "1;31" }, { "lightred", "1;31" }, { "crimson", "1;31" }, { "rosy", "1;31" },
    { "brick", "31" }, { "beet", "31" },
    { "green", "32" }, { "brightgreen", "1;32" }, { "lightgreen", "1;32" }, { "lime", "1;32" }, { "mint", "1;32" },
    { "sage", "32" },
    { "yellow", "1;33" }, { "brightyellow", "1;33" }, { "lightyellow", "1;33" }, { "orange", "1;33" },
    { "peach", "1;33" }, { "sand", "1;33" },
    { "brown", "33" }, { "ocher", "33" }, { "tawny", "33" }, { "latte", "33" },
    { "blue", "36" }, { "brightblue", "1;36" }, { "lightblue", "1;36" }, { "sky", "1;36" }, { "sea", "36" },
    { "magenta", "35" }, { "brightmagenta", "1;35" }, { "lightmagenta", "1;35" }, { "pink", "1;35" },
    { "purple", "35" }, { "mauve", "35" }, { "plum", "35" },
    { "cyan", "36" }, { "brightcyan", "1;36" }, { "lightcyan", "1;36" }, { "lagoon", "36" }, { "teal", "36" },
    { "white", "37" }, { "brightwhite", "1;37" }, { "lightwhite", "1;37" },
};

/* nano's own choice of the 16 colors, used on black and on the terminal's background. */
static const BasicForeground terminal_foregrounds[] =
{
    { "black", "30" }, { "brightblack", "90" }, { "grey", "90" }, { "gray", "90" }, { "slate", "37" },
    { "red", "31" }, { "brightred", "91" }, { "lightred", "91" }, { "crimson", "91" }, { "rosy", "91" },
    { "brick", "31" }, { "beet", "31" },
    { "green", "32" }, { "brightgreen", "92" }, { "lightgreen", "92" }, { "lime", "92" }, { "mint", "92" },
    { "sage", "32" },
    { "yellow", "33" }, { "brightyellow", "93" }, { "lightyellow", "93" }, { "orange", "93" },
    { "peach", "93" }, { "sand", "93" },
    { "brown", "33" }, { "ocher", "33" }, { "tawny", "33" }, { "latte", "33" },
    { "blue", "34" }, { "brightblue", "94" }, { "lightblue", "94" }, { "sky", "94" }, { "sea", "34" },
    { "magenta", "35" }, { "brightmagenta", "95" }, { "lightmagenta", "95" }, { "pink", "95" },
    { "purple", "35" }, { "mauve", "35" }, { "plum", "35" },
    { "cyan", "36" }, { "brightcyan", "96" }, { "lightcyan", "96" }, { "lagoon", "36" }, { "teal", "36" },
    { "white", "37" }, { "brightwhite", "97" }, { "lightwhite", "97" },
};

/* On light gray, bright colors are hard to read: the dark versions are used; white becomes black and bright white blue. */
static const BasicForeground light_foregrounds[] =
{
    { "black", "30" }, { "brightblack", "90" }, { "grey", "90" }, { "gray", "90" }, { "slate", "90" },
    { "red", "31" }, { "brightred", "31" }, { "lightred", "31" }, { "crimson", "31" }, { "rosy", "31" },
    { "brick", "31" }, { "beet", "31" },
    { "green", "32" }, { "brightgreen", "32" }, { "lightgreen", "32" }, { "lime", "32" }, { "mint", "32" },
    { "sage", "32" },
    { "yellow", "33" }, { "brightyellow", "33" }, { "lightyellow", "33" }, { "orange", "33" },
    { "peach", "33" }, { "sand", "33" },
    { "brown", "33" }, { "ocher", "33" }, { "tawny", "33" }, { "latte", "33" },
    { "blue", "34" }, { "brightblue", "34" }, { "lightblue", "34" }, { "sky", "34" }, { "sea", "34" },
    { "magenta", "35" }, { "brightmagenta", "35" }, { "lightmagenta", "35" }, { "pink", "35" },
    { "purple", "35" }, { "mauve", "35" }, { "plum", "35" },
    { "cyan", "36" }, { "brightcyan", "36" }, { "lightcyan", "36" }, { "lagoon", "36" }, { "teal", "36" },
    { "white", "30" }, { "brightwhite", "34" }, { "lightwhite", "34" },
};

static const UiColor brief_colors[] =
{
    { 250, 19, false, "0;37;44" },   /* Text */
    { 17, 152, false, "0;30;47" },   /* Block */
    { 117, 19, false, "0;36;44" },   /* Title */
    { 231, 19, true, "0;1;37;44" }, /* CurrentTitle */
    { 74, 19, false, "0;36;44" },    /* Separator */
    { 17, 117, false, "0;30;46" },   /* Status */
    { 231, 124, true, "0;1;37;41" }, /* Error: white on red in 16 colors too, so that it is not missed */
    { 16, 220, false, "0;30;43" },   /* SearchMatch */
    { 16, 252, false, "0;30;47" },   /* Popup */
    { 231, 25, true, "0;1;37;46" }, /* PopupSelection */
    { 213, 19, true, "0;1;35;44" }, /* ControlCharacter */
    { 250, 19, false, "0;37;44" },   /* VirtualSpace */
    { 250, 20, false, "0;37;40" },   /* Ruler */
    { 67, 19, false, "0;36;44" },    /* Tab */
    { 250, 20, false, "0;37;44" },   /* CurrentLine */
    { 124, 252, true, "0;1;31;47" }, /* HelpHeading */
    { 22, 252, false, "0;32;47" },   /* HelpCode */
    { 19, 252, false, "0;34;47" },   /* HelpLink */
    { 231, 19, true, "0;1;37;44" },  /* RoutineName */
};

static const UiColor dark_colors[] =
{
    { 250, 16, false, "0;37;40" },
    { 16, 250, false, "0;30;47" },
    { 245, 16, false, "0;37;40" },
    { 231, 16, true, "0;1;37;40" },
    { 240, 16, false, "0;37;40" },
    { 16, 250, false, "0;30;47" },
    { 231, 160, true, "0;1;37;41" },
    { 16, 178, false, "0;30;43" },
    { 252, 237, false, "0;30;47" },
    { 231, 25, true, "0;1;37;44" },
    { 207, 16, true, "0;1;35;40" },
    { 250, 16, false, "0;37;40" },
    { 250, 236, false, "0;37;44" },
    { 240, 16, false, "0;90;40" },
    { 250, 234, false, "0;37;40" },
    { 231, 237, true, "0;1;31;47" },
    { 150, 237, false, "0;32;47" },
    { 117, 237, false, "0;34;47" },
    { 231, 16, true, "0;1;37;40" },
};

static const UiColor light_colors[] =
{
    { 235, 231, false, "0;30;47" },
    { 16, 153, false, "0;37;44" },
    { 243, 231, false, "0;30;47" },
    { 16, 231, true, "0;1;34;47" },
    { 248, 231, false, "0;30;47" },
    { 16, 252, false, "0;30;46" },
    { 231, 160, true, "0;1;37;41" },
    { 16, 221, false, "0;30;43" },
    { 16, 254, false, "0;30;46" },
    { 231, 25, true, "0;1;37;44" },
    { 127, 231, true, "0;35;47" },
    { 235, 231, false, "0;30;47" },
    { 235, 254, false, "0;30;46" },
    { 246, 231, false, "0;90;47" },
    { 235, 255, false, "0;30;47" },
    { 124, 254, true, "0;1;31;46" },
    { 22, 254, false, "0;35;46" },
    { 19, 254, false, "0;34;46" },
    { 16, 231, true, "0;1;30;47" },
};

static const UiColor mono_colors[] =
{
    { -1, -1, false, "0" },
    { -1, -1, false, "0;7" },
    { -1, -1, false, "0" },
    { -1, -1, false, "0;1" },
    { -1, -1, false, "0" },
    { -1, -1, false, "0;7" },
    { -1, -1, false, "0;1;7" },
    { -1, -1, false, "0;7;4" },
    { -1, -1, false, "0;7" },
    { -1, -1, false, "0" },
    { -1, -1, false, "0;1" },
    { -1, -1, false, "0" },
    { -1, -1, false, "0;7" },
    { -1, -1, false, "0;2" },
    { -1, -1, false, "0" },
    { -1, -1, false, "0;1;7" },
    { -1, -1, false, "0;7" },
    { -1, -1, false, "0;4;7" },
    { -1, -1, false, "0;1" },
};

const Theme theme_brief =
{
    "brief", "white and light gray on BRIEF blue", brief_colors,
    { 19, 250, "44", "37", 3.5, themes_standard_shades },
    brief_foregrounds, COUNT_OF(brief_foregrounds), "#ffffff", "1;37",
};

const Theme theme_dark =
{
    "dark", "nano's colors: light gray on black", dark_colors,
    { 16, 250, "40", "37", 3.0, themes_standard_shades },
    terminal_foregrounds, COUNT_OF(terminal_foregrounds), "#ffffff", "1;37",
};

const Theme theme_light =
{
    "light", "black on white", light_colors,
    { 231, 235, "47", "30", 3.5, light_shades },
    light_foregrounds, COUNT_OF(light_foregrounds), "#000000", "",
};

const Theme theme_mono =
{
    "mono", "the terminal's own colors", mono_colors,
    { -1, -1, "49", "39", 0, themes_standard_shades },
    terminal_foregrounds, COUNT_OF(terminal_foregrounds), "#ffffff", "1;37",
};

static const Theme *all_themes[] = { &theme_brief, &theme_dark, &theme_light, &theme_mono };

const Theme *themes_find(const char *name)
{
    char lowered[32];
    while (*name == ' ')
    {
        name++;
    }
    size_t length = 0;
    while (name[length] != '\0' && length + 1 < sizeof(lowered))
    {
        lowered[length] = (char)tolower((unsigned char)name[length]);
        length++;
    }
    while (length > 0 && lowered[length - 1] == ' ')
    {
        length--;
    }
    lowered[length] = '\0';
    for (int i = 0; i < COUNT_OF(all_themes); i++)
    {
        if (strcmp(all_themes[i]->name, lowered) == 0)
        {
            return all_themes[i];
        }
    }
    return NULL;
}

void themes_names(StringBuilder *output)
{
    for (int i = 0; i < COUNT_OF(all_themes); i++)
    {
        if (i > 0)
        {
            sb_append(output, ", ");
        }
        sb_append(output, all_themes[i]->name);
    }
}
