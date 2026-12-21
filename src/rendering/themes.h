#ifndef BLITE_THEMES_H
#define BLITE_THEMES_H

#include "foundation/string_builder.h"
#include "theme.h"

/*
 * The built-in themes: "brief" (white on blue, as BRIEF looked), "dark"
 * (nano's look: light text on black with reverse-video bars), "light" (dark
 * text on white) and "mono" (the terminal's own colors).
 */
#define THEMES_DEFAULT_NAME "brief"

extern const Theme theme_brief;
extern const Theme theme_dark;
extern const Theme theme_light;
extern const Theme theme_mono;
/* 256-color shades for nano's 16 basic names (black, red ... brightwhite) on dark backgrounds. */
extern const int themes_standard_shades[16];

/* The theme with the given name (any case); NULL if there is none. */
const Theme *themes_find(const char *name);
/* "brief, dark, light, mono" */
void themes_names(StringBuilder *output);

#endif
