/*
 * Checks that every theme can be read in 16 colors on any terminal, and in 256 colors: the contrast (WCAG) of the text and
 * background of each screen part, and of each syntax color on the theme's background, must reach MINIMUM_CONTRAST. In 16 colors,
 * every terminal has a palette of its own, so the pairs are checked under several common ones, and bright colors are written as
 * bold, which some terminals show bright and others in the normal color, so both are checked. 256 colors are the same everywhere
 * (the fixed part of the xterm palette); their syntax colors are made readable as they are drawn (syntax_color_mapper_readable).
 * The mono theme uses the terminal's own colors and is not checked. "make test" builds and runs it; with --all it lists every
 * pair. Exits with 0 if every pair is readable.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rendering/color_attributes.h"
#include "rendering/rgb_color.h"
#include "rendering/themes.h"
#include "rendering/xterm256_palette.h"

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define MINIMUM_CONTRAST 3.0
/* The window borders and the marks of visible tabs are quiet on purpose: they only have to be seen. */
#define QUIET_MINIMUM_CONTRAST 1.5

/* A terminal's 16 colors: black, red, green, yellow, blue, magenta, cyan, white, then the bright ones. */
typedef struct Palette
{
    const char *name;
    RgbColor colors[16];
} Palette;

#define RGB(r, g, b) { r, g, b }

static const Palette palettes[] =
{
    {
        "VGA (Linux console)", {
            RGB(0, 0, 0), RGB(170, 0, 0), RGB(0, 170, 0), RGB(170, 85, 0), RGB(0, 0, 170), RGB(170, 0, 170), RGB(0, 170, 170),
            RGB(170, 170, 170), RGB(85, 85, 85), RGB(255, 85, 85), RGB(85, 255, 85), RGB(255, 255, 85), RGB(85, 85, 255),
            RGB(255, 85, 255), RGB(85, 255, 255), RGB(255, 255, 255)
        }
    },
    {
        "xterm", {
            RGB(0, 0, 0), RGB(205, 0, 0), RGB(0, 205, 0), RGB(205, 205, 0), RGB(0, 0, 238), RGB(205, 0, 205), RGB(0, 205, 205),
            RGB(229, 229, 229), RGB(127, 127, 127), RGB(255, 0, 0), RGB(0, 255, 0), RGB(255, 255, 0), RGB(92, 92, 255),
            RGB(255, 0, 255), RGB(0, 255, 255), RGB(255, 255, 255)
        }
    },
    {
        "Tango (GNOME)", {
            RGB(46, 52, 54), RGB(204, 0, 0), RGB(78, 154, 6), RGB(196, 160, 0), RGB(52, 101, 164), RGB(117, 80, 123),
            RGB(6, 152, 154), RGB(211, 215, 207), RGB(85, 87, 83), RGB(239, 41, 41), RGB(138, 226, 52), RGB(252, 233, 79),
            RGB(114, 159, 207), RGB(173, 127, 168), RGB(52, 226, 226), RGB(238, 238, 236)
        }
    },
    {
        "Campbell (Windows)", {
            RGB(12, 12, 12), RGB(197, 15, 31), RGB(19, 161, 14), RGB(193, 156, 0), RGB(0, 55, 218), RGB(136, 23, 152),
            RGB(58, 150, 221), RGB(204, 204, 204), RGB(118, 118, 118), RGB(231, 72, 86), RGB(22, 198, 12), RGB(249, 241, 165),
            RGB(59, 120, 255), RGB(180, 0, 158), RGB(97, 214, 214), RGB(242, 242, 242)
        }
    },
};

static const char *part_names[COLOR_ATTRIBUTE_COUNT] =
{
    "text", "block", "title", "current title", "separator", "status line", "error", "search match", "popup",
    "popup selection", "control character", "virtual space", "ruler", "tab", "current line", "help heading", "help code",
    "help link", "routine name", "current title name",
};

/* A 16-color cell: palette indexes (0 to 15), as a terminal shows SGR codes. */
typedef struct BasicCell
{
    int foreground;
    int background;
    bool bold;
    bool reverse;
} BasicCell;

/* Applies SGR codes such as "0;1;37;44" to `cell`; false for a code this check doesn't know. */
static bool apply_codes(const char *codes, BasicCell *cell, const BasicCell *reset)
{
    const char *c = codes;
    while (*c != '\0')
    {
        char *end;
        long code = strtol(c, &end, 10);
        if (end == c)
            return false;
        if (code == 0)
            *cell = *reset;
        else if (code == 1)
            cell->bold = true;
        else if (code == 7)
            cell->reverse = true;
        else if (code == 2 || code == 4)
            ; /* dim and underline: only mono uses them */
        else if (code >= 30 && code <= 37)
            cell->foreground = (int)code - 30;
        else if (code >= 90 && code <= 97)
            cell->foreground = (int)code - 90 + 8;
        else if (code >= 40 && code <= 47)
            cell->background = (int)code - 40;
        else if (code >= 100 && code <= 107)
            cell->background = (int)code - 100 + 8;
        else
            return false;
        c = *end == ';' ? end + 1 : end;
    }
    return true;
}

typedef struct Checker
{
    bool list_all;
    int failures;
} Checker;

static const char *color_name(int index)
{
    static const char *names[16] =
    {
        "black", "red", "green", "yellow", "blue", "magenta", "cyan", "white", "bright black", "bright red", "bright green",
        "bright yellow", "bright blue", "bright magenta", "bright cyan", "bright white",
    };
    return names[index];
}

/* Checks one 16-color cell under every palette, with bold as bright and as normal; reports the worst. */
static void check_basic(Checker *self, const char *theme, const char *what, const char *codes, BasicCell cell, double minimum)
{
    double worst = 100;
    const char *worst_palette = "";
    bool worst_bright = false;
    int worst_foreground = 0;
    int worst_background = 0;
    for (int bold_is_bright = 0; bold_is_bright <= 1; bold_is_bright++)
    {
        int foreground = cell.foreground;
        if (cell.bold && bold_is_bright && foreground < 8)
            foreground += 8;
        int background = cell.background;
        if (cell.reverse)
        {
            int swap = foreground;
            foreground = background;
            background = swap;
        }
        for (int p = 0; p < COUNT_OF(palettes); p++)
        {
            double contrast = rgb_contrast(palettes[p].colors[foreground], palettes[p].colors[background]);
            if (contrast < worst)
            {
                worst = contrast;
                worst_palette = palettes[p].name;
                worst_bright = bold_is_bright;
                worst_foreground = foreground;
                worst_background = background;
            }
        }
    }
    bool failed = worst < minimum;
    if (failed)
        self->failures++;
    if (failed || self->list_all)
    {
        printf("%s %-6s 16 colors %-26s %-10s %4.1f  %s on %s, %s%s\n", failed ? "FAIL" : "ok  ", theme, what, codes, worst,
               color_name(worst_foreground), color_name(worst_background), worst_palette,
               cell.bold ? (worst_bright ? ", bold as bright" : ", bold as normal") : "");
    }
}

static void check_256(Checker *self, const char *theme, const char *what, const UiColor *color, double minimum)
{
    double contrast = rgb_contrast(xterm256_to_rgb(color->foreground), xterm256_to_rgb(color->background));
    bool failed = contrast < minimum;
    if (failed)
        self->failures++;
    if (failed || self->list_all)
    {
        printf("%s %-6s 256 colors %-25s %3d on %3d %4.1f\n", failed ? "FAIL" : "ok  ", theme, what, color->foreground,
               color->background, contrast);
    }
}

/* Parts without text of their own: drawn as a background (current line, ruler) or never drawn in that depth. */
static bool has_text(int part)
{
    return part != COLOR_CURRENT_LINE && part != COLOR_RULER;
}

static void check_theme(Checker *self, const Theme *theme)
{
    BasicCell reset = { 7, 0, false, false }; /* the terminal's own colors: assumed light gray on black */
    for (int part = 0; part < COLOR_ATTRIBUTE_COUNT; part++)
    {
        if (!has_text(part))
            continue;
        const UiColor *color = &theme->ui_colors[part];
        BasicCell cell = reset;
        if (!apply_codes(color->basic_codes, &cell, &reset))
        {
            printf("FAIL %s: %s has codes this check doesn't know: %s\n", theme->name, part_names[part], color->basic_codes);
            self->failures++;
            continue;
        }
        double minimum = part == COLOR_SEPARATOR || part == COLOR_TAB ? QUIET_MINIMUM_CONTRAST : MINIMUM_CONTRAST;
        check_basic(self, theme->name, part_names[part], color->basic_codes, cell, minimum);
        if (color->foreground >= 0 && color->background >= 0)
            check_256(self, theme->name, part_names[part], color, minimum);
    }
    for (int i = 0; i < theme->basic_foreground_count; i++)
    {
        const BasicForeground *syntax = &theme->basic_foregrounds[i];
        BasicCell cell = reset;
        char codes[64];
        snprintf(codes, sizeof(codes), "0;%s;%s;%s", theme->background.basic_foreground, theme->background.basic_background,
                 syntax->code);
        char what[64];
        snprintf(what, sizeof(what), "syntax %s", syntax->name);
        if (!apply_codes(codes, &cell, &reset))
        {
            printf("FAIL %s: syntax %s has codes this check doesn't know: %s\n", theme->name, syntax->name, syntax->code);
            self->failures++;
            continue;
        }
        check_basic(self, theme->name, what, syntax->code, cell, MINIMUM_CONTRAST);
    }
}

int main(int argc, char **argv)
{
    Checker checker = { argc > 1 && strcmp(argv[1], "--all") == 0, 0 };
    const Theme *themes[] = { &theme_brief, &theme_dark, &theme_light };
    for (int i = 0; i < COUNT_OF(themes); i++)
        check_theme(&checker, themes[i]);
    if (checker.failures == 0)
    {
        printf("every theme readable: contrast at least %.1f (%.1f for borders and tab marks)\n", MINIMUM_CONTRAST,
               QUIET_MINIMUM_CONTRAST);
    }
    else
    {
        printf("%d pairs below the minimum contrast\n", checker.failures);
    }
    return checker.failures == 0 ? 0 : 1;
}
