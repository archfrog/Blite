#ifndef BLITE_XTERM256_PALETTE_H
#define BLITE_XTERM256_PALETTE_H

#include "rgb_color.h"

/*
 * The xterm 256-color palette: 16 basic colors (which terminals let the
 * user change), a 6x6x6 color cube (16-231) and 24 grays (232-255).
 */
RgbColor xterm256_to_rgb(int index);
/* The fixed color (16-255) that looks most like `color`. */
int xterm256_nearest(RgbColor color);
/* The basic color (0-15) that looks most like `color`. */
int xterm256_nearest_basic(RgbColor color);
/* The cube color for nano's "#rgb" notation (each digit 0-15). */
int xterm256_from_hex_digits(int red, int green, int blue);

#endif
