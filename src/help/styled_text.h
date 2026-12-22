#ifndef BLITE_STYLED_TEXT_H
#define BLITE_STYLED_TEXT_H

#include "foundation/int_list.h"
#include "foundation/rune_list.h"

/* How a character of the help is shown. Emphasis (*text*) is kept apart from strong (**text**), though both may look alike. */
typedef enum TextStyle
{
    TEXT_PLAIN,
    TEXT_CODE,
    TEXT_STRONG,
    TEXT_EMPHASIS,
    TEXT_LINK,
} TextStyle;

/* A link in a StyledText: its characters, and where it leads ("cursor.md#words", "#marking", "https://..."). */
typedef struct StyledLink
{
    int start;
    int length;
    char *target; /* owned */
} StyledLink;

/* The characters of a paragraph, heading, list item or table cell, each with its TextStyle, and the links among them. */
typedef struct StyledText
{
    RuneList text;
    IntList styles; /* a TextStyle for each character of `text` */
    StyledLink *links; /* owned; in the order of their starts */
    int link_count;
    int link_capacity;
} StyledText;

void styled_text_init(StyledText *self);
void styled_text_free(StyledText *self);
void styled_text_add(StyledText *self, rune c, TextStyle style);
/* Adds a link over the characters from `start` (an index in `text`) to the end of the text; `target` is copied. */
void styled_text_add_link(StyledText *self, int start, const char *target);
/* The text in UTF-8, without styles; malloc'd. */
char *styled_text_utf8(const StyledText *self);

#endif
