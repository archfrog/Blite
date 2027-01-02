#include "completion_list.h"

#include <string.h>

#include "foundation/string_builder.h"

void completion_list_init(CompletionList *self)
{
    self->start = 0;
    self->ignores_case = false;
    self->is_pattern = false;
    strlist_init(&self->names);
    strlist_init(&self->notes);
}

void completion_list_free(CompletionList *self)
{
    strlist_free(&self->names);
    strlist_free(&self->notes);
}

void completion_list_fill(CompletionList *self, const Completer *completer, const char *answer)
{
    self->start = 0;
    self->ignores_case = false;
    self->is_pattern = false;
    strlist_clear(&self->names);
    strlist_clear(&self->notes);
    completer->complete(completer->context, answer, self);
}

static int fold(char c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static bool is_same(char a, char b, bool ignores_case)
{
    return a == b || (ignores_case && fold(a) == fold(b));
}

bool completion_list_matches(const char *name, const char *prefix, bool ignores_case)
{
    for (size_t i = 0; prefix[i] != '\0'; i++)
    {
        if (name[i] == '\0' || !is_same(name[i], prefix[i], ignores_case))
            return false;
    }
    return true;
}

void completion_list_add(CompletionList *self, const char *typed, const char *name, const char *note)
{
    if (completion_list_matches(name, typed, self->ignores_case))
    {
        strlist_add(&self->names, name);
        strlist_add(&self->notes, note);
    }
}

void completion_list_add_match(CompletionList *self, const char *name)
{
    strlist_add(&self->names, name);
    strlist_add(&self->notes, "");
}

static char *replace_name(const CompletionList *self, const char *answer, const char *name, size_t length)
{
    StringBuilder completed;
    sb_init(&completed);
    sb_append_n(&completed, answer, self->start);
    sb_append_n(&completed, name, length);
    return sb_take(&completed);
}

char *completion_list_common_answer(const CompletionList *self, const char *answer)
{
    if (self->names.length == 0 || (self->is_pattern && self->names.length > 1))
        return replace_name(self, answer, answer + self->start, strlen(answer + self->start));
    const char *first = self->names.data[0];
    size_t common = strlen(first);
    for (int i = 1; i < self->names.length; i++)
    {
        const char *name = self->names.data[i];
        size_t length = 0;
        while (length < common && name[length] != '\0' && is_same(first[length], name[length], self->ignores_case))
            length++;
        common = length;
    }
    /* Do not cut a UTF-8 character in half. */
    while (common > 0 && (first[common] & 0xC0) == 0x80)
        common--;
    return replace_name(self, answer, first, common);
}

char *completion_list_answer_with(const CompletionList *self, const char *answer, int index)
{
    const char *name = self->names.data[index];
    return replace_name(self, answer, name, strlen(name));
}
