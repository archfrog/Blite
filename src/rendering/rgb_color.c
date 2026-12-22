#include "rgb_color.h"

#include <math.h>

RgbColor rgb_color(int red, int green, int blue)
{
    RgbColor color;
    color.red = red;
    color.green = green;
    color.blue = blue;
    return color;
}

static double linear(int component)
{
    double value = component / 255.0;
    if (value <= 0.03928)
    {
        return value / 12.92;
    }
    return pow((value + 0.055) / 1.055, 2.4);
}

double rgb_luminance(RgbColor color)
{
    return 0.2126 * linear(color.red) + 0.7152 * linear(color.green) + 0.0722 * linear(color.blue);
}

bool rgb_is_dark(RgbColor color)
{
    return rgb_luminance(color) < 0.18;
}

double rgb_contrast(RgbColor a, RgbColor b)
{
    double x = rgb_luminance(a) + 0.05;
    double y = rgb_luminance(b) + 0.05;
    if (x > y)
    {
        return x / y;
    }
    return y / x;
}

/* Math.Round with MidpointRounding.AwayFromZero. */
static int round_away(double value)
{
    return value < 0 ? -(int)floor(-value + 0.5) : (int)floor(value + 0.5);
}

RgbColor rgb_mix(RgbColor color, RgbColor other, double fraction)
{
    return rgb_color(round_away(color.red + (other.red - color.red) * fraction),
                     round_away(color.green + (other.green - color.green) * fraction),
                     round_away(color.blue + (other.blue - color.blue) * fraction));
}

double rgb_distance(RgbColor a, RgbColor b)
{
    double mean_red = (a.red + b.red) / 2.0;
    int red = a.red - b.red;
    int green = a.green - b.green;
    int blue = a.blue - b.blue;
    return (2 + mean_red / 256) * red * red + 4 * green * green + (2 + (255 - mean_red) / 256) * blue * blue;
}
