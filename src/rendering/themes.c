#include "themes.h"

#include <ctype.h>
#include <string.h>

#include "color_attributes.h"

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

const int themes_standard_shades[16] = { 16, 160, 34, 178, 26, 127, 37, 251, 244, 203, 83, 227, 69, 207, 87, 231 };

/* On white: darker shades; white and bright white (nano's usual keyword colors) become dark gray and navy. */
static const int light_shades[16] = { 16, 160, 28, 136, 25, 127, 30, 240, 244, 124, 22, 130, 21, 90, 31, 18 };

/*
 * On BRIEF blue, only white, bright white, bright yellow, bright green and bright cyan can be read under every common palette
 * (tests/themes/contrast_test.c): nano's other colors become the one of those closest in hue (red and orange yellow, magenta
 * bright white, blue cyan, gray white). Bright colors are 90 to 97, as some terminals don't show bold bright; bold only tells
 * nano's bright colors from its normal ones (yellow from brown, sky from cyan), and bright white (keywords) from magenta.
 */
static const BasicForeground brief_foregrounds[] =
{
    { "black", "37" }, { "brightblack", "37" }, { "grey", "37" }, { "gray", "37" }, { "slate", "37" },
    { "red", "93" }, { "brightred", "1;93" }, { "lightred", "1;93" }, { "crimson", "1;93" }, { "rosy", "1;93" },
    { "brick", "93" }, { "beet", "93" },
    { "green", "92" }, { "brightgreen", "1;92" }, { "lightgreen", "1;92" }, { "lime", "1;92" }, { "mint", "1;92" },
    { "sage", "92" },
    { "yellow", "1;93" }, { "brightyellow", "1;93" }, { "lightyellow", "1;93" }, { "orange", "1;93" },
    { "peach", "1;93" }, { "sand", "1;93" },
    { "brown", "93" }, { "ocher", "93" }, { "tawny", "93" }, { "latte", "93" },
    { "blue", "96" }, { "brightblue", "1;96" }, { "lightblue", "1;96" }, { "sky", "1;96" }, { "sea", "96" },
    { "magenta", "97" }, { "brightmagenta", "97" }, { "lightmagenta", "97" }, { "pink", "97" },
    { "purple", "97" }, { "mauve", "97" }, { "plum", "97" },
    { "cyan", "96" }, { "brightcyan", "1;96" }, { "lightcyan", "1;96" }, { "lagoon", "96" }, { "teal", "96" },
    { "white", "37" }, { "brightwhite", "1;97" }, { "lightwhite", "1;97" },
};

/*
 * nano's own choice of the 16 colors, used on black and on the terminal's background; but black, gray, red, blue and magenta,
 * which can't be read on black under every common palette, are white or the bright versions.
 */
static const BasicForeground terminal_foregrounds[] =
{
    { "black", "37" }, { "brightblack", "37" }, { "grey", "37" }, { "gray", "37" }, { "slate", "37" },
    { "red", "91" }, { "brightred", "91" }, { "lightred", "91" }, { "crimson", "91" }, { "rosy", "91" },
    { "brick", "91" }, { "beet", "91" },
    { "green", "32" }, { "brightgreen", "92" }, { "lightgreen", "92" }, { "lime", "92" }, { "mint", "92" },
    { "sage", "32" },
    { "yellow", "93" }, { "brightyellow", "93" }, { "lightyellow", "93" }, { "orange", "93" },
    { "peach", "93" }, { "sand", "93" },
    { "brown", "33" }, { "ocher", "33" }, { "tawny", "33" }, { "latte", "33" },
    { "blue", "94" }, { "brightblue", "94" }, { "lightblue", "94" }, { "sky", "94" }, { "sea", "94" },
    { "magenta", "95" }, { "brightmagenta", "95" }, { "lightmagenta", "95" }, { "pink", "95" },
    { "purple", "95" }, { "mauve", "95" }, { "plum", "95" },
    { "cyan", "36" }, { "brightcyan", "96" }, { "lightcyan", "96" }, { "lagoon", "36" }, { "teal", "36" },
    { "white", "37" }, { "brightwhite", "97" }, { "lightwhite", "97" },
};

/*
 * On bright white, only black, dark gray, red, bright red, blue and magenta can be read under every common palette: green becomes
 * blue, cyan magenta, yellow and orange bright red, white black and bright white blue.
 */
static const BasicForeground light_foregrounds[] =
{
    { "black", "30" }, { "brightblack", "90" }, { "grey", "90" }, { "gray", "90" }, { "slate", "90" },
    { "red", "31" }, { "brightred", "31" }, { "lightred", "31" }, { "crimson", "31" }, { "rosy", "31" },
    { "brick", "31" }, { "beet", "31" },
    { "green", "34" }, { "brightgreen", "34" }, { "lightgreen", "34" }, { "lime", "34" }, { "mint", "34" },
    { "sage", "34" },
    { "yellow", "91" }, { "brightyellow", "91" }, { "lightyellow", "91" }, { "orange", "91" },
    { "peach", "91" }, { "sand", "91" },
    { "brown", "91" }, { "ocher", "91" }, { "tawny", "91" }, { "latte", "91" },
    { "blue", "34" }, { "brightblue", "34" }, { "lightblue", "34" }, { "sky", "34" }, { "sea", "34" },
    { "magenta", "35" }, { "brightmagenta", "35" }, { "lightmagenta", "35" }, { "pink", "35" },
    { "purple", "35" }, { "mauve", "35" }, { "plum", "35" },
    { "cyan", "35" }, { "brightcyan", "35" }, { "lightcyan", "35" }, { "lagoon", "35" }, { "teal", "35" },
    { "white", "30" }, { "brightwhite", "34" }, { "lightwhite", "34" },
};

static const UiColor brief_colors[] =
{
    { 250, 19, false, "0;37;44" },   /* Text */
    { 17, 152, false, "0;30;47" },   /* Block */
    { 117, 19, false, "0;96;44" },   /* Title */
    { 231, 19, true, "0;1;97;44" }, /* CurrentTitle */
    { 74, 19, false, "0;96;44" },    /* Separator */
    { 17, 117, false, "0;30;46" },   /* Status */
    { 231, 124, true, "0;1;37;41" }, /* Error: white on red in 16 colors too, so that it is not missed */
    { 16, 220, false, "0;30;43" },   /* SearchMatch */
    { 16, 252, false, "0;30;47" },   /* Popup */
    { 231, 25, true, "0;30;46" }, /* PopupSelection: black on cyan stands out on gray popups and blue lists */
    { 213, 19, true, "0;93;44" }, /* ControlCharacter */
    { 250, 19, false, "0;37;44" },   /* VirtualSpace */
    { 250, 20, false, "0;37;40" },   /* Ruler */
    { 67, 19, false, "0;94;44" },    /* Tab */
    { 250, 20, false, "0;37;44" },   /* CurrentLine */
    { 124, 252, true, "0;31;47" }, /* HelpHeading */
    { 22, 252, false, "0;30;46" },   /* HelpCode */
    { 19, 252, false, "0;34;47" },   /* HelpLink */
    { 231, 19, true, "0;1;97;44" },  /* RoutineName */
    { 226, 19, true, "0;1;93;44" },  /* CurrentTitleName: bright yellow, so that the current window is seen at once */
};

static const UiColor dark_colors[] =
{
    { 250, 16, false, "0;37;40" },
    { 16, 250, false, "0;30;47" },
    { 245, 16, false, "0;37;40" },
    { 231, 16, true, "0;1;97;40" },
    { 240, 16, false, "0;37;40" },
    { 16, 250, false, "0;30;47" },
    { 231, 160, true, "0;1;37;41" },
    { 16, 178, false, "0;30;43" },
    { 252, 237, false, "0;30;47" },
    { 231, 25, true, "0;97;44" },
    { 207, 16, true, "0;95;40" },
    { 250, 16, false, "0;37;40" },
    { 250, 236, false, "0;37;44" },
    { 240, 16, false, "0;90;40" },
    { 250, 234, false, "0;37;40" },
    { 231, 237, true, "0;31;47" },
    { 150, 237, false, "0;30;46" },
    { 117, 237, false, "0;34;47" },
    { 231, 16, true, "0;1;97;40" },
    { 226, 16, true, "0;1;93;40" },
};

static const UiColor light_colors[] =
{
    { 235, 231, false, "0;30;107" },
    { 16, 153, false, "0;37;44" },
    { 243, 231, false, "0;30;107" },
    { 16, 231, true, "0;34;107" },
    { 248, 231, false, "0;90;107" },
    { 16, 252, false, "0;30;46" },
    { 231, 160, true, "0;1;37;41" },
    { 16, 221, false, "0;30;43" },
    { 16, 254, false, "0;30;47" },
    { 231, 25, true, "0;97;44" },
    { 127, 231, true, "0;35;107" },
    { 235, 231, false, "0;30;107" },
    { 235, 254, false, "0;30;46" },
    { 246, 231, false, "0;90;107" },
    { 235, 255, false, "0;30;107" },
    { 124, 254, true, "0;31;47" },
    { 22, 254, false, "0;30;46" },
    { 19, 254, false, "0;34;47" },
    { 16, 231, true, "0;1;30;107" },
    { 130, 231, true, "0;1;91;107" }, /* no yellow can be read on white: dark orange, or bright red as light_foregrounds' yellow */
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
    { -1, -1, false, "0;1;4" }, /* no colors: bold and underlined */
};

/* Every theme has a color for every part of the screen (a missing one would be read past the end of its list). */
typedef char brief_colors_are_complete[COUNT_OF(brief_colors) == COLOR_ATTRIBUTE_COUNT ? 1 : -1];
typedef char dark_colors_are_complete[COUNT_OF(dark_colors) == COLOR_ATTRIBUTE_COUNT ? 1 : -1];
typedef char light_colors_are_complete[COUNT_OF(light_colors) == COLOR_ATTRIBUTE_COUNT ? 1 : -1];
typedef char mono_colors_are_complete[COUNT_OF(mono_colors) == COLOR_ATTRIBUTE_COUNT ? 1 : -1];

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
    { 231, 235, "107", "30", 3.5, light_shades },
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
        name++;
    size_t length = 0;
    while (name[length] != '\0' && length + 1 < sizeof(lowered))
    {
        lowered[length] = (char)tolower((unsigned char)name[length]);
        length++;
    }
    while (length > 0 && lowered[length - 1] == ' ')
        length--;
    lowered[length] = '\0';
    for (int i = 0; i < COUNT_OF(all_themes); i++)
    {
        if (strcmp(all_themes[i]->name, lowered) == 0)
            return all_themes[i];
    }
    return NULL;
}

void themes_names(StringBuilder *output)
{
    for (int i = 0; i < COUNT_OF(all_themes); i++)
    {
        if (i > 0)
            sb_append(output, ", ");
        sb_append(output, all_themes[i]->name);
    }
}
