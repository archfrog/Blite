#include "document_searcher.h"

#include <stdlib.h>

#include "foundation/memory.h"

struct DocumentSearcher
{
    JoinedText *cache;
    bool timed_out;
};

DocumentSearcher *document_searcher_new(void)
{
    return mem_zalloc(sizeof(DocumentSearcher));
}

void document_searcher_free(DocumentSearcher *self)
{
    if (self == NULL)
    {
        return;
    }
    joined_text_free(self->cache);
    free(self);
}

bool document_searcher_timed_out(const DocumentSearcher *self)
{
    return self->timed_out;
}

JoinedText *document_searcher_text_of(DocumentSearcher *self, Document *document)
{
    JoinedText *cached = self->cache;
    if (cached != NULL && cached->document_id == document_id(document) && cached->version == document_version(document))
    {
        return cached;
    }
    joined_text_free(cached);
    self->cache = joined_text_new(document);
    return self->cache;
}

static bool is_inside(const RegexMatch *match, int low, int high)
{
    return regex_match_start(match, 0) >= low && regex_match_end(match, 0) <= high;
}

/* Copies a match (or clears `target`). */
static void keep(RegexMatch *target, const RegexMatch *source)
{
    target->success = source->success;
    for (int i = 0; i < 2 * source->group_count; i++)
    {
        target->spans[i] = source->spans[i];
    }
}

static bool find_forward(DocumentSearcher *self, const JoinedText *joined, const CompiledPattern *pattern,
                        int from, int low, int high, RegexMatch *result)
{
    if (from > joined->length)
    {
        return false;
    }
    int position = from;
    while (regex_match(pattern->regex, joined->text, joined->length, position, result))
    {
        int start = regex_match_start(result, 0);
        if (start >= high)
        {
            return false;
        }
        if (is_inside(result, low, high))
        {
            return true;
        }
        if (start + 1 > joined->length)
        {
            return false;
        }
        position = start + 1;
    }
    if (result->timed_out)
    {
        self->timed_out = true;
    }
    return false;
}

/* All matches in text[begin..end) that start before `before`, keeping the last one inside the bounds. */
static bool scan_backward(DocumentSearcher *self, const JoinedText *joined, const CompiledPattern *pattern,
                         int begin, int end, int before, int low, int high, RegexMatch *best)
{
    RegexMatch match;
    regex_match_init(&match, pattern->regex);
    bool found = false;
    int position = begin;
    while (position <= end && regex_search(pattern->regex, joined->text, begin, end, position, &match))
    {
        int start = regex_match_start(&match, 0);
        int finish = regex_match_end(&match, 0);
        if (start >= before)
        {
            break;
        }
        if (is_inside(&match, low, high))
        {
            keep(best, &match);
            found = true;
        }
        position = finish > start ? finish : start + 1;
    }
    if (match.timed_out)
    {
        self->timed_out = true;
    }
    regex_match_free(&match);
    return found;
}

static bool find_backward(DocumentSearcher *self, const JoinedText *joined, const CompiledPattern *pattern,
                         int before, int low, int high, RegexMatch *best)
{
    if (pattern->can_match_newline)
    {
        return scan_backward(self, joined, pattern, 0, joined->length, before, low, high, best);
    }
    /* Search line by line backward; patterns without \n cannot cross lines. */
    int line = joined_text_line_at(joined, before < joined->length ? before : joined->length);
    bool found = false;
    while (line >= 0 && !found && !self->timed_out)
    {
        int start = joined_text_line_start(joined, line);
        int end = joined_text_line_end(joined, line);
        found = scan_backward(self, joined, pattern, start, end, before, low, high, best);
        if (start < low)
        {
            break;
        }
        line--;
    }
    return found;
}

static SearchMatch *make_match(const JoinedText *joined, const CompiledPattern *pattern, const RegexMatch *match)
{
    SearchMatch *result = mem_zalloc(sizeof(SearchMatch));
    result->start = joined_text_position_at(joined, regex_match_start(match, 0));
    result->end = joined_text_position_at(joined, regex_match_end(match, 0));
    result->cursor = result->start;
    if (pattern->cursor_group >= 0 && regex_match_found(match, pattern->cursor_group))
    {
        result->cursor = joined_text_position_at(joined, regex_match_start(match, pattern->cursor_group));
    }
    linelist_init(&result->group_texts);
    intlist_init(&result->group_found);
    for (int i = 0; i < match->group_count; i++)
    {
        bool found = regex_match_found(match, i);
        intlist_add(&result->group_found, found);
        if (found)
        {
            int start = regex_match_start(match, i);
            linelist_add(&result->group_texts, joined->text + start, regex_match_end(match, i) - start);
        }
        else
        {
            linelist_add(&result->group_texts, joined->text, 0);
        }
    }
    return result;
}

SearchMatch *document_searcher_find(DocumentSearcher *self, Document *document, const CompiledPattern *pattern,
                                    TextPosition from, bool backward, const SearchBounds *bounds)
{
    self->timed_out = false;
    JoinedText *joined = document_searcher_text_of(self, document);
    int offset = joined_text_offset_of(joined, from);
    int low = bounds != NULL ? bounds->start : 0;
    int high = bounds != NULL ? bounds->end : joined->length;
    RegexMatch match;
    regex_match_init(&match, pattern->regex);
    bool found;
    if (backward)
    {
        found = find_backward(self, joined, pattern, offset < high ? offset : high, low, high, &match);
    }
    else
    {
        found = find_forward(self, joined, pattern, offset > low ? offset : low, low, high, &match);
    }
    SearchMatch *result = NULL;
    if (found && !self->timed_out)
    {
        result = make_match(joined, pattern, &match);
    }
    regex_match_free(&match);
    return result;
}
