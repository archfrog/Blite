#ifndef BLITE_BRIEF_PATTERN_TRANSLATOR_H
#define BLITE_BRIEF_PATTERN_TRANSLATOR_H

#include <stdbool.h>

#include "foundation/int_list.h"

/*
 * Translates BRIEF regular expressions to Blite's regex syntax:
 *   ?  any character          *  any characters (as few as possible)
 *   @  previous item 0+ times +  previous item 1+ times (as few as possible)
 *   <, %  start of line       >, $  end of line
 *   [..], [~..]  character sets    a|b  either item
 *   {..}  group (\0, \1 ... in the replacement)   \c  cursor position
 *   \t, \n, \xHH  characters  \x  any other x literally
 */
typedef struct TranslatedPattern
{
    char *pattern;         /* NULL on error */
    int cursor_group;      /* the regex group marking \c, or -1 */
    IntList groups;        /* BRIEF group n -> regex group number */
    bool can_match_newline;
    const char *error;     /* static message when pattern is NULL */
} TranslatedPattern;

void brief_pattern_translate(const char *pattern, TranslatedPattern *result);
void translated_pattern_free(TranslatedPattern *self);

#endif
