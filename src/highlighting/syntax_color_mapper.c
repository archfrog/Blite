#include "syntax_color_mapper.h"

#include <stdbool.h>
#include <string.h>

#include "nano_color_names.h"
#include "rendering/themes.h"
#include "rendering/xterm256_palette.h"

typedef struct BasicBackground
{
    const char *name;
    const char *code;
} BasicBackground;

static const BasicBackground basic_backgrounds[] =
{
    { "black", "40" }, { "red", "41" }, { "green", "42" }, { "yellow", "43" }, { "blue", "44" }, { "magenta", "45" },
    { "cyan", "46" }, { "white", "47" }, { "brightblack", "100" }, { "grey", "100" }, { "gray", "100" },
    { "brightred", "101" }, { "brightgreen", "102" }, { "brightyellow", "103" }, { "brightblue", "104" },
    { "brightmagenta", "105" }, { "brightcyan", "106" }, { "brightwhite", "107" },
    { "orange", "43" }, { "crimson", "41" }, { "lime", "42" }, { "pink", "45" }, { "purple", "45" },
};

SyntaxColorMapper syntax_color_mapper(const Theme *theme, ColorDepth depth)
{
    SyntaxColorMapper mapper;
    mapper.theme = theme;
    mapper.depth = depth;
    return mapper;
}

static bool is_given(const char *name)
{
    return name[0] != '\0' && strcmp(name, "normal") != 0;
}

static const char *basic_background_code(const char *name)
{
    for (size_t i = 0; i < sizeof(basic_backgrounds) / sizeof(basic_backgrounds[0]); i++)
    {
        if (strcmp(basic_backgrounds[i].name, name) == 0)
        {
            return basic_backgrounds[i].code;
        }
    }
    return NULL;
}

/* A "#rgb" value as the nearest basic color name; other names unchanged. */
static const char *to_basic_name(const char *name)
{
    if (name[0] != '#')
    {
        return name;
    }
    int index = nano_color_palette_index(name);
    if (index < 0)
    {
        return name;
    }
    return nano_color_basic_name(xterm256_nearest_basic(xterm256_to_rgb(index)));
}

/* ---- 16 colors ---- */

static void basic_colors(const SyntaxColorMapper *self, const SyntaxColor *color, StringBuilder *output)
{
    const char *foreground = self->theme->background.basic_foreground;
    const char *background = self->theme->background.basic_background;
    if (is_given(color->foreground))
    {
        const char *code = theme_basic_foreground_code(self->theme, to_basic_name(color->foreground));
        if (code != NULL)
        {
            foreground = code;
        }
    }
    if (is_given(color->background))
    {
        const char *code = basic_background_code(to_basic_name(color->background));
        if (code != NULL)
        {
            background = code;
        }
    }
    sb_append_format(output, "0;%s;%s", foreground, background);
}

/* ---- 256 colors on the terminal's own background (mono), as nano does it ---- */

static void terminal_colors(const SyntaxColorMapper *self, const SyntaxColor *color, StringBuilder *output)
{
    StringBuilder foreground;
    StringBuilder background;
    sb_init(&foreground);
    sb_init(&background);
    sb_append(&foreground, "39");
    sb_append(&background, "49");
    if (is_given(color->foreground))
    {
        const char *code = theme_basic_foreground_code(self->theme, color->foreground);
        int index = nano_color_palette_index(color->foreground);
        if (nano_color_basic_index(color->foreground) < 0 && index >= 0)
        {
            sb_clear(&foreground);
            sb_append_format(&foreground, "38;5;%d", index);
        }
        else if (code != NULL)
        {
            sb_clear(&foreground);
            sb_append(&foreground, code);
        }
    }
    if (is_given(color->background))
    {
        const char *code = basic_background_code(color->background);
        int index = nano_color_palette_index(color->background);
        if (nano_color_basic_index(color->background) < 0 && index >= 0)
        {
            sb_clear(&background);
            sb_append_format(&background, "48;5;%d", index);
        }
        else if (code != NULL)
        {
            sb_clear(&background);
            sb_append(&background, code);
        }
    }
    sb_append_format(output, "0;%s;%s", sb_text(&foreground), sb_text(&background));
    sb_free(&foreground);
    sb_free(&background);
}

/* ---- 256 colors on the theme's background ---- */

/* The palette number of a nano color; basic names as foregrounds use the theme's own shades. */
static int to_palette_index(const SyntaxColorMapper *self, const char *name, bool is_background)
{
    int basic = nano_color_basic_index(name);
    if (basic >= 0)
    {
        if (is_background)
        {
            return themes_standard_shades[basic];
        }
        return self->theme->background.basic_shades[basic];
    }
    return nano_color_palette_index(name);
}

int syntax_color_mapper_readable(int foreground, int background, double minimum_contrast)
{
    RgbColor text = xterm256_to_rgb(foreground);
    RgbColor paper = xterm256_to_rgb(background);
    if (rgb_contrast(text, paper) >= minimum_contrast)
    {
        return foreground;
    }
    RgbColor target = rgb_is_dark(paper) ? rgb_color(255, 255, 255) : rgb_color(0, 0, 0);
    for (int step = 1; step <= 10; step++)
    {
        int candidate = xterm256_nearest(rgb_mix(text, target, step / 10.0));
        if (rgb_contrast(xterm256_to_rgb(candidate), paper) >= minimum_contrast)
        {
            return candidate;
        }
    }
    return rgb_is_dark(paper) ? 231 : 16;
}

static void theme_colors(const SyntaxColorMapper *self, const SyntaxColor *color, StringBuilder *output)
{
    int background = self->theme->background.background256;
    int foreground = self->theme->background.foreground256;
    if (is_given(color->background))
    {
        int index = to_palette_index(self, color->background, true);
        if (index >= 0)
        {
            background = index;
        }
    }
    if (is_given(color->foreground))
    {
        int index = to_palette_index(self, color->foreground, false);
        if (index >= 0)
        {
            foreground = index;
        }
    }
    foreground = syntax_color_mapper_readable(foreground, background, self->theme->background.minimum_contrast);
    sb_append_format(output, "0;38;5;%d;48;5;%d", foreground, background);
}

char *syntax_color_mapper_sequence(const SyntaxColorMapper *self, const SyntaxColor *color)
{
    StringBuilder output;
    sb_init(&output);
    sb_append(&output, "\x1b[");
    if (self->depth == COLOR_DEPTH_16)
    {
        basic_colors(self, color, &output);
    }
    else if (theme_uses_terminal_colors(self->theme))
    {
        terminal_colors(self, color, &output);
    }
    else
    {
        theme_colors(self, color, &output);
    }
    if (color->bold)
    {
        sb_append(&output, ";1");
    }
    if (color->italic)
    {
        sb_append(&output, ";3");
    }
    sb_append_char(&output, 'm');
    return sb_take(&output);
}
