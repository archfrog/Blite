#ifndef BLITE_HELP_LAYOUT_H
#define BLITE_HELP_LAYOUT_H

#include <stdbool.h>

#include "markdown_page.h"

/* One line of laid-out help: its characters, each with a TextStyle. */
typedef struct HelpLine
{
    RuneList text;
    IntList styles;
} HelpLine;

/* The part of a link on one line: characters `start` to `start + length` of line `line` belong to link number `link`. */
typedef struct HelpLinkPiece
{
    int line;
    int start;
    int length;
    int link;
} HelpLinkPiece;

/*
 * Blocks of a MarkdownPage laid out in lines of at most `width` cells, as the help shows them: paragraphs wrapped at spaces, list
 * items with their markers and hanging indentation, tables in columns that fit, code as it is (broken where it doesn't fit),
 * headings in TEXT_STRONG (the first two levels underlined), and an empty line between blocks, but not between the items of a
 * list. The links are numbered in the order they come in.
 */
typedef struct HelpLayout
{
    HelpLine *lines; /* owned */
    int line_count;
    int line_capacity;
    HelpLinkPiece *pieces; /* owned; in the order of lines, then starts */
    int piece_count;
    int piece_capacity;
    char **links; /* owned; the target of each link ("blocks.md#marking") */
    int link_count;
    int link_capacity;
} HelpLayout;

void help_layout_init(HelpLayout *self);
void help_layout_free(HelpLayout *self);
/*
 * Lays out blocks `first` to `end` (not included) of `page` at `width` (at least 10 is used), replacing what the layout held:
 * tables and code, which are hard to read wrapped, may take up to `wide_width` (at least `width` is used), so that the lines can
 * be longer than `width`. With `skips_first_heading`, a heading at `first` is left out: it is the title of the popup.
 */
void help_layout_build(HelpLayout *self, const MarkdownPage *page, int first, int end, int width, int wide_width,
                       bool skips_first_heading);
/* The width of the widest line, in cells. */
int help_layout_widest(const HelpLayout *self);
/* The first piece of link `link`, or NULL. */
const HelpLinkPiece *help_layout_first_piece(const HelpLayout *self, int link);

#endif
