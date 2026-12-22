#include "char_set.h"

#include <stdlib.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/memory.h"

typedef struct ClassItem
{
    CharClassKind kind;
    char category[4];
    bool negated;
} ClassItem;

struct CharSet
{
    rune *ranges; /* pairs: first, last */
    int range_count;
    ClassItem *classes;
    int class_count;
    bool negated;
};

CharSet *char_set_new(void)
{
    return mem_zalloc(sizeof(CharSet));
}

void char_set_free(CharSet *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->ranges);
    free(self->classes);
    free(self);
}

void char_set_add_range(CharSet *self, rune first, rune last)
{
    self->ranges = mem_realloc(self->ranges, sizeof(int) * 2 * (size_t)(self->range_count + 1));
    self->ranges[2 * self->range_count] = first;
    self->ranges[2 * self->range_count + 1] = last;
    self->range_count++;
}

void char_set_add_class(CharSet *self, CharClassKind kind, const char *category, bool negated)
{
    self->classes = mem_realloc(self->classes, sizeof(ClassItem) * (size_t)(self->class_count + 1));
    ClassItem *item = &self->classes[self->class_count++];
    item->kind = kind;
    item->negated = negated;
    item->category[0] = '\0';
    if (category != NULL)
    {
        strncpy(item->category, category, sizeof(item->category) - 1);
        item->category[sizeof(item->category) - 1] = '\0';
    }
}

void char_set_negate(CharSet *self)
{
    self->negated = !self->negated;
}

bool char_set_is_word(rune code_point)
{
    return unicode_is_letter(code_point) || unicode_is_digit(code_point) ||
           unicode_is_nonspacing_mark(code_point) || unicode_is_connector(code_point);
}

static bool is_space(rune code_point)
{
    return code_point == ' ' || (code_point >= '\t' && code_point <= '\r') || code_point == 0x85 ||
           unicode_in_category(code_point, "Z") == 1;
}

static bool class_contains(const ClassItem *item, rune code_point)
{
    bool result;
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

static bool contains_exactly(const CharSet *self, rune code_point)
{
    for (int i = 0; i < self->range_count; i++)
    {
        if (code_point >= self->ranges[2 * i] && code_point <= self->ranges[2 * i + 1])
        {
            return true;
        }
    }
    for (int i = 0; i < self->class_count; i++)
    {
        if (class_contains(&self->classes[i], code_point))
        {
            return true;
        }
    }
    return false;
}

bool char_set_contains(const CharSet *self, rune code_point, bool ignore_case)
{
    bool found = contains_exactly(self, code_point);
    if (!found && ignore_case)
    {
        rune lower = unicode_to_lower(code_point);
        rune upper = unicode_to_upper(code_point);
        found = (lower != code_point && contains_exactly(self, lower)) ||
                (upper != code_point && contains_exactly(self, upper));
    }
    return self->negated ? !found : found;
}
