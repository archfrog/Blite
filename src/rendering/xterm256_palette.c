#include "xterm256_palette.h"

#include <float.h>
#include <stdlib.h>

static const int cube_levels[] = { 0, 95, 135, 175, 215, 255 };

static const int basic_colors[] =
{
    0x000000, 0xcd0000, 0x00cd00, 0xcdcd00, 0x0000ee, 0xcd00cd, 0x00cdcd, 0xe5e5e5,
    0x7f7f7f, 0xff0000, 0x00ff00, 0xffff00, 0x5c5cff, 0xff00ff, 0x00ffff, 0xffffff,
};

RgbColor xterm256_to_rgb(int index)
{
    if (index < 16)
    {
        int value = basic_colors[index < 0 ? 0 : index];
        return rgb_color((value >> 16) & 0xff, (value >> 8) & 0xff, value & 0xff);
    }
    if (index < 232)
    {
        int cube = index - 16;
        return rgb_color(cube_levels[cube / 36], cube_levels[cube / 6 % 6], cube_levels[cube % 6]);
    }
    int gray = 8 + 10 * (index - 232);
    return rgb_color(gray, gray, gray);
}

static int nearest_in(RgbColor color, int first, int last)
{
    int best = first;
    double best_distance = DBL_MAX;
    for (int index = first; index <= last; index++)
    {
        double distance = rgb_distance(color, xterm256_to_rgb(index));
        if (distance < best_distance)
        {
            best_distance = distance;
            best = index;
        }
    }
    return best;
}

int xterm256_nearest(RgbColor color)
{
    return nearest_in(color, 16, 255);
}

int xterm256_nearest_basic(RgbColor color)
{
    return nearest_in(color, 0, 15);
}

static int nearest_level(int value)
{
    int best = 0;
    for (int i = 1; i < 6; i++)
    {
        if (abs(value - cube_levels[i]) < abs(value - cube_levels[best]))
        {
            best = i;
        }
    }
    return best;
}

int xterm256_from_hex_digits(int red, int green, int blue)
{
    return 16 + 36 * nearest_level(red * 17) + 6 * nearest_level(green * 17) + nearest_level(blue * 17);
}
