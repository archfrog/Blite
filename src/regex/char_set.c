#include "char_set.h"

#include <stdlib.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/memory.h"

typedef struct ClassItem
{
    CharClassKind kind;
    char category[4];
    int negated;
} ClassItem;

struct CharSet
{
    int *ranges; /* pairs: first, last */
    int range_count;
    ClassItem *classes;
    int class_count;
    int negated;
};

CharSet *char_set_new(void)
{
    return mem_zalloc(sizeof(CharSet));
}

void char_set_free(CharSet *set)
{
    if (set == NULL)
    {
        return;
    }
    free(set->ranges);
    free(set->classes);
    free(set);
}

void char_set_add_range(CharSet *set, int first, int last)
{
    set->ranges = mem_realloc(set->ranges, sizeof(int) * 2 * (size_t)(set->range_count + 1));
    set->ranges[2 * set->range_count] = first;
    set->ranges[2 * set->range_count + 1] = last;
    set->range_count++;
}

void char_set_add_class(CharSet *set, CharClassKind kind, const char *category, int negated)
{
    set->classes = mem_realloc(set->classes, sizeof(ClassItem) * (size_t)(set->class_count + 1));
    ClassItem *item = &set->classes[set->class_count++];
    item->kind = kind;
    item->negated = negated;
    item->category[0] = '\0';
    if (category != NULL)
    {
        strncpy(item->category, category, sizeof(item->category) - 1);
        item->category[sizeof(item->category) - 1] = '\0';
    }
}

void char_set_negate(CharSet *set)
{
    set->negated = !set->negated;
}

int char_set_is_word(int code_point)
{
    return unicode_is_letter(code_point) || unicode_is_digit(code_point) ||
           unicode_is_nonspacing_mark(code_point) || unicode_is_connector(code_point);
}

static int is_space(int code_point)
{
    return code_point == ' ' || (code_point >= '\t' && code_point <= '\r') || code_point == 0x85 ||
           unicode_in_category(code_point, "Z") == 1;
}

static int class_contains(const ClassItem *item, int code_point)
{
    int result;
    switch (item->kind)
    {
        case CHAR_CLASS_DIGIT:
            result = unicode_is_digit(code_point);
            break;
        case CHAR_CLASS_WORD:
            result = char_set_is_word(code_point);
            break;
        case CHAR_CLASS_SPACE:
            result = is_space(code_point);
            break;
        default:
            result = unicode_in_category(code_point, item->category) == 1;
            break;
    }
    return item->negated ? !result : result;
}

static int contains_exactly(const CharSet *set, int code_point)
{
    for (int i = 0; i < set->range_count; i++)
    {
        if (code_point >= set->ranges[2 * i] && code_point <= set->ranges[2 * i + 1])
        {
            return 1;
        }
    }
    for (int i = 0; i < set->class_count; i++)
    {
        if (class_contains(&set->classes[i], code_point))
        {
            return 1;
        }
    }
    return 0;
}

int char_set_contains(const CharSet *set, int code_point, int ignore_case)
{
    int found = contains_exactly(set, code_point);
    if (!found && ignore_case)
    {
        int lower = unicode_to_lower(code_point);
        int upper = unicode_to_upper(code_point);
        found = (lower != code_point && contains_exactly(set, lower)) ||
                (upper != code_point && contains_exactly(set, upper));
    }
    return set->negated ? !found : found;
}
