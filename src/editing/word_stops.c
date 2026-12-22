#include "word_stops.h"

#include <stdbool.h>

#include "characters/character_class.h"
#include "characters/display_width.h"

/* The start of the character that ends at `end`, which can have zero-width marks after it. */
static int character_start(const RuneList *line, int end)
{
    int start = end - 1;
    while (start > 0 && line->data[start] != '\t' && display_width_of(line->data[start]) == 0)
    {
        start--;
    }
    return start;
}

/* True if two characters next to each other have no stop between them: both are word characters, or both are punctuation. */
static bool belong_together(rune left, rune right)
{
    if (character_is_white_space(left) || character_is_white_space(right))
    {
        return false;
    }
    return character_is_word(left) == character_is_word(right);
}

int word_stops_first(const RuneList *line, int index)
{
    while (index < line->length && character_is_white_space(line->data[index]))
    {
        index = display_width_cluster_end(line->data, line->length, index);
    }
    return index;
}

int word_stops_next(const RuneList *line, int index)
{
    if (index >= line->length)
    {
        return line->length;
    }
    if (!character_is_white_space(line->data[index]))
    {
        rune previous;
        do
        {
            previous = line->data[index];
            index = display_width_cluster_end(line->data, line->length, index);
        }
        while (index < line->length && belong_together(previous, line->data[index]));
    }
    return word_stops_first(line, index);
}

int word_stops_previous(const RuneList *line, int index)
{
    int start = index;
    do
    {
        if (start <= 0)
        {
            return -1;
        }
        start = character_start(line, start);
    }
    while (character_is_white_space(line->data[start]));
    while (start > 0)
    {
        int before = character_start(line, start);
        if (!belong_together(line->data[before], line->data[start]))
        {
            break;
        }
        start = before;
    }
    return start;
}
