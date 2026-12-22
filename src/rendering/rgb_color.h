#ifndef BLITE_RGB_COLOR_H
#define BLITE_RGB_COLOR_H

#include <stdbool.h>

/* A color as red, green and blue values from 0 to 255. */
typedef struct RgbColor
{
    int red;
    int green;
    int blue;
} RgbColor;

RgbColor rgb_color(int red, int green, int blue);
/* Relative luminance as defined by WCAG: 0 for black, 1 for white. */
double rgb_luminance(RgbColor color);
bool rgb_is_dark(RgbColor color);
/* The WCAG contrast ratio, from 1 (none) to 21 (black on white). */
double rgb_contrast(RgbColor a, RgbColor b);
/* `color` moved `fraction` (0 to 1) of the way toward `other`. */
RgbColor rgb_mix(RgbColor color, RgbColor other, double fraction);
/* A distance that roughly follows how different two colors look ("redmean"). */
double rgb_distance(RgbColor a, RgbColor b);

#endif
