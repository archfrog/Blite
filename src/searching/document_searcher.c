#include "document_searcher.h"

#include <stdlib.h>

#include "foundation/memory.h"

struct DocumentSearcher
{
    JoinedText *cache;
    int timed_out;
};

DocumentSearcher *document_searcher_new(void)
{
    return mem_zalloc(sizeof(DocumentSearcher));
}

void document_searcher_free(DocumentSearcher *searcher)
{
    if (searcher == NULL)
    {
        return;
    }
    joined_text_free(searcher->cache);
    free(searcher);
}

int document_searcher_timed_out(const DocumentSearcher *searcher)
{
    return searcher->timed_out;
}

JoinedText *document_searcher_text_of(DocumentSearcher *searcher, Document *document)
{
    JoinedText *cached = searcher->cache;
    if (cached != NULL && cached->document_id == document_id(document) && cached->version == document_version(document))
    {
        return cached;
    }
    joined_text_free(cached);
    searcher->cache = joined_text_new(document);
    return searcher->cache;
}

static int is_inside(const RegexMatch *match, int low, int high)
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

static int find_forward(DocumentSearcher *searcher, const JoinedText *joined, const CompiledPattern *pattern,
                        int from, int low, int high, RegexMatch *result)
{
    if (from > joined->length)
    {
        return 0;
    }
    int position = from;
    while (regex_match(pattern->regex, joined->text, joined->length, position, result))
    {
        int start = regex_match_start(result, 0);
        if (start >= high)
        {
            return 0;
        }
        if (is_inside(result, low, high))
        {
            return 1;
        }
        if (start + 1 > joined->length)
        {
            return 0;
        }
        position = start + 1;
    }
    if (result->timed_out)
    {
        searcher->timed_out = 1;
    }
    return 0;
}

/* All matches in text[begin..end) that start before `before`, keeping the last one inside the bounds. */
static int scan_backward(DocumentSearcher *searcher, const JoinedText *joined, const CompiledPattern *pattern,
                         int begin, int end, int before, int low, int high, RegexMatch *best)
{
    RegexMatch match;
    regex_match_init(&match, pattern->regex);
    int found = 0;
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
            found = 1;
        }
        position = finish > start ? finish : start + 1;
    }
    if (match.timed_out)
    {
        searcher->timed_out = 1;
    }
    regex_match_free(&match);
    return found;
}

static int find_backward(DocumentSearcher *searcher, const JoinedText *joined, const CompiledPattern *pattern,
                         int before, int low, int high, RegexMatch *best)
{
    if (pattern->can_match_newline)
    {
        return scan_backward(searcher, joined, pattern, 0, joined->length, before, low, high, best);
    }
    /* Search line by line backward; patterns without \n cannot cross lines. */
    int line = joined_text_line_at(joined, before < joined->length ? before : joined->length);
    int found = 0;
    while (line >= 0 && !found && !searcher->timed_out)
    {
        int start = joined_text_line_start(joined, line);
        int end = joined_text_line_end(joined, line);
        found = scan_backward(searcher, joined, pattern, start, end, before, low, high, best);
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
        int found = regex_match_found(match, i);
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

SearchMatch *document_searcher_find(DocumentSearcher *searcher, Document *document, const CompiledPattern *pattern,
                                    TextPosition from, int backward, const SearchBounds *bounds)
{
    searcher->timed_out = 0;
    JoinedText *joined = document_searcher_text_of(searcher, document);
    int offset = joined_text_offset_of(joined, from);
    int low = bounds != NULL ? bounds->start : 0;
    int high = bounds != NULL ? bounds->end : joined->length;
    RegexMatch match;
    regex_match_init(&match, pattern->regex);
    int found;
    if (backward)
    {
        found = find_backward(searcher, joined, pattern, offset < high ? offset : high, low, high, &match);
    }
    else
    {
        found = find_forward(searcher, joined, pattern, offset > low ? offset : low, low, high, &match);
    }
    SearchMatch *result = NULL;
    if (found && !searcher->timed_out)
    {
        result = make_match(joined, pattern, &match);
    }
    regex_match_free(&match);
    return result;
}
