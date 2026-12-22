#include "paragraph_reader.h"

#include "characters/display_width.h"
#include "line_start.h"

/* Text this far to the right after an empty line is code, in Markdown and in comments. */
#define CODE_INDENTATION 4

static bool is_text_at(const RuneList *line, int index, int first, int second)
{
    return index + 1 < line->length && line->data[index] == first && line->data[index + 1] == second;
}

/* The index of a pair of characters from `start`, or -1. */
static int find_pair(const RuneList *line, int start, int first, int second)
{
    for (int i = start; i + 1 < line->length; i++)
    {
        if (is_text_at(line, i, first, second))
        {
            return i;
        }
    }
    return -1;
}

static int run_end(const RuneList *line, int start)
{
    int end = start;
    while (end < line->length && line->data[end] == line->data[start])
    {
        end++;
    }
    return end;
}

static bool is_blank_or_end(const RuneList *line, int index)
{
    return index >= line->length || line_start_is_blank(line->data[index]);
}

/* The end of the quotation signs at `start`, such as "> >", or `start` if there are none. */
static int quotation_end(const RuneList *line, int start, bool is_markdown)
{
    int end = start;
    int i = start;
    while (i < line->length && line->data[i] == '>')
    {
        end = i + 1;
        i = line_start_skip_blanks(line->data, end, line->length);
    }
    return is_markdown || is_blank_or_end(line, end) ? end : start;
}

/* The end of a comment sign at `start` that is valid to the end of the line, or `start` if there is none. */
static int line_comment_end(const RuneList *line, int start)
{
    if (is_text_at(line, start, '/', '/'))
    {
        int end = run_end(line, start);
        return end < line->length && line->data[end] == '!' ? end + 1 : end;
    }
    rune sign = line->data[start];
    int end = run_end(line, start);
    bool is_sign = sign == '#' || sign == ';' || sign == '%' || (sign == '-' && end - start >= 2);
    return is_sign && is_blank_or_end(line, end) ? end : start;
}

static int comment_start_end(const RuneList *line, int start)
{
    int end = start + 2;
    while (end < line->length && (line->data[end] == '*' || line->data[end] == '!') && !is_text_at(line, end, '*', '/'))
    {
        end++;
    }
    return end;
}

static void find_leader(const ParagraphReader *self, const RuneList *line, ParagraphLine *result)
{
    int start = line_start_skip_blanks(line->data, 0, line->length);
    result->leader = LEADER_NONE;
    result->leader_start = start;
    result->leader_end = start;
    if (start >= line->length)
    {
        return;
    }
    if (self->is_in_comment)
    {
        if (line->data[start] == '*' && is_blank_or_end(line, start + 1))
        {
            result->leader = LEADER_STAR;
            result->leader_end = start + 1;
        }
        return;
    }
    if (!self->is_markdown && is_text_at(line, start, '/', '*'))
    {
        result->leader = LEADER_COMMENT_START;
        result->leader_end = comment_start_end(line, start);
        return;
    }
    int end = quotation_end(line, start, self->is_markdown);
    if (end == start && !self->is_markdown)
    {
        end = line_comment_end(line, start);
    }
    if (end > start)
    {
        result->leader = LEADER_SIGN;
        result->leader_end = end;
    }
}

/* Takes a line apart, without what depends on the lines before it (except for being in a comment). */
static ParagraphLine take_apart(const ParagraphReader *self, const RuneList *line)
{
    ParagraphLine result;
    find_leader(self, line, &result);
    result.text_start = line_start_skip_blanks(line->data, result.leader_end, line->length);
    result.text_end = line->length;
    while (result.text_end > result.text_start && line_start_is_blank(line->data[result.text_end - 1]))
    {
        result.text_end--;
    }
    result.text_column = display_width_column_of(line->data, line->length, result.text_start, self->tab_width);
    result.indentation = result.text_column;
    if (result.leader != LEADER_NONE)
    {
        int after = display_width_column_of(line->data, line->length, result.leader_end, self->tab_width) + 1;
        result.indentation = result.text_column > after ? result.text_column - after : 0;
    }
    result.marker_length = line_start_list_marker(line->data, result.text_start, result.text_end);
    result.is_in_comment = self->is_in_comment || result.leader == LEADER_COMMENT_START;
    bool is_comment = result.is_in_comment || result.leader != LEADER_NONE;
    result.is_tag = !self->is_markdown && line_start_is_tag(line->data, result.text_start, result.text_end, is_comment);
    int comment_end = result.is_in_comment ? find_pair(line, result.leader_end, '*', '/') : -1;
    result.ends_comment = comment_end >= 0;
    result.is_text = line_start_has_words(line->data, result.text_start, result.text_end) &&
                     line->data[result.text_start] != '|' &&
                     (comment_end < 0 || comment_end + 2 == result.text_end); /* not with code after the comment */
    return result;
}

static bool is_empty(const ParagraphLine *line)
{
    return line->text_start >= line->text_end;
}

/* The line below the heading of a Markdown table, such as "--- | :--:". */
static bool is_table_rule(const RuneList *line, const ParagraphLine *parts)
{
    bool has_bar = false;
    bool has_dash = false;
    for (int i = parts->text_start; i < parts->text_end; i++)
    {
        rune character = line->data[i];
        has_bar = has_bar || character == '|';
        has_dash = has_dash || character == '-';
        if (character != '|' && character != '-' && character != ':' && !line_start_is_blank(character))
        {
            return false;
        }
    }
    return has_bar && has_dash;
}

static bool is_table_heading(const ParagraphReader *self, int line)
{
    if (line + 1 >= self->line_count)
    {
        return false;
    }
    ParagraphLine next = take_apart(self, &self->lines[line + 1]);
    return is_table_rule(&self->lines[line + 1], &next);
}

static bool is_heading(const RuneList *line, const ParagraphLine *parts)
{
    if (is_empty(parts) || line->data[parts->text_start] != '#')
    {
        return false;
    }
    int end = run_end(line, parts->text_start);
    return end - parts->text_start <= 6 && is_blank_or_end(line, end);
}

/* Follows blocks of code between fences; returns true if the line is in one, or is a fence. */
static bool read_fence(ParagraphReader *self, const RuneList *line, const ParagraphLine *parts)
{
    if (self->fence_character != 0 && self->fence_has_leader && parts->leader == LEADER_NONE)
    {
        self->fence_character = 0; /* The comment or the quotation has ended, and the code in it too. */
    }
    int length = line_start_fence(line->data, parts->text_start, parts->text_end);
    if (self->fence_character == 0)
    {
        if (length == 0)
        {
            return false;
        }
        self->fence_character = line->data[parts->text_start];
        self->fence_length = length;
        self->fence_has_leader = parts->leader != LEADER_NONE;
        return true;
    }
    if (length >= self->fence_length && line->data[parts->text_start] == self->fence_character &&
        parts->text_start + length == parts->text_end)
    {
        self->fence_character = 0;
    }
    return true;
}

/* Follows HTML in Markdown, which goes on to the next empty line, and a comment in it to its end. */
static bool read_html(ParagraphReader *self, const RuneList *line, const ParagraphLine *parts)
{
    if (!self->is_in_html_comment)
    {
        if (is_empty(parts))
        {
            self->is_in_html = false;
            return false;
        }
        if (!self->is_in_html && !line_start_is_html_block(line->data, parts->text_start, parts->text_end, self->is_after_empty))
        {
            return false;
        }
        self->is_in_html = true;
        self->is_in_html_comment = is_text_at(line, parts->text_start, '<', '!') &&
                                   is_text_at(line, parts->text_start + 2, '-', '-');
    }
    for (int i = find_pair(line, 0, '-', '-'); i >= 0; i = find_pair(line, i + 1, '-', '-'))
    {
        if (i + 2 < line->length && line->data[i + 2] == '>')
        {
            self->is_in_html_comment = false;
        }
    }
    return true;
}

/* Settings at the start of a Markdown file, between two lines with "---". */
static bool read_front_matter(ParagraphReader *self, const RuneList *line, int number)
{
    bool is_rule = line->length == 3 && line->data[0] == '-' && line->data[1] == '-' && line->data[2] == '-';
    if (number == 0)
    {
        self->is_in_front_matter = is_rule && self->line_count > 1 && self->lines[1].length > 0;
        return self->is_in_front_matter;
    }
    if (!self->is_in_front_matter)
    {
        return false;
    }
    self->is_in_front_matter = !is_rule;
    return true;
}

/* Follows lists and the indented code after an empty line; returns true if the line is code. */
static bool read_indentation(ParagraphReader *self, const ParagraphLine *parts)
{
    if (is_empty(parts))
    {
        return false;
    }
    bool is_code;
    if (self->is_markdown)
    {
        is_code = parts->indentation >= self->list_column + CODE_INDENTATION;
    }
    else
    {
        /* In a comment, code after a list is rarely indented more because of the list. */
        is_code = (parts->leader == LEADER_STAR || parts->leader == LEADER_SIGN) && parts->indentation >= CODE_INDENTATION &&
                  parts->indentation != self->list_column && parts->marker_length == 0;
    }
    if (is_code && (self->is_after_empty || self->is_in_code))
    {
        self->is_in_code = true;
        return true;
    }
    self->is_in_code = false;
    if (parts->marker_length > 0)
    {
        self->list_column = parts->indentation + parts->marker_length + 1;
    }
    else if (self->is_after_empty && parts->indentation < self->list_column)
    {
        self->list_column = parts->indentation;
    }
    return false;
}

static bool read_table(ParagraphReader *self, const RuneList *line, const ParagraphLine *parts, int number)
{
    if (is_empty(parts))
    {
        self->is_in_table = false;
    }
    else if (!self->is_in_table)
    {
        self->is_in_table = is_table_rule(line, parts) || is_table_heading(self, number);
    }
    return self->is_in_table;
}

/* Reads the next line into `current`, and keeps what it means for the lines after it. */
static void read_line(ParagraphReader *self)
{
    int number = self->next_line++;
    const RuneList *line = &self->lines[number];
    ParagraphLine parts = take_apart(self, line);
    bool is_other = false;
    if (self->is_markdown && read_front_matter(self, line, number))
    {
        is_other = true;
    }
    else if (self->is_in_html && read_html(self, line, &parts))
    {
        is_other = true; /* before the fences, as one in HTML means nothing */
    }
    else if (read_fence(self, line, &parts))
    {
        is_other = true;
    }
    else if (self->is_markdown && read_html(self, line, &parts))
    {
        is_other = true;
    }
    else if (read_indentation(self, &parts))
    {
        is_other = true;
    }
    else if (self->is_markdown)
    {
        is_other = read_table(self, line, &parts, number) || is_heading(line, &parts) ||
                   line_start_is_link_definition(line->data, parts.text_start, parts.text_end);
    }
    if (is_other)
    {
        parts.is_text = false;
    }
    self->is_in_comment = parts.is_in_comment && !parts.ends_comment;
    self->is_after_empty = is_empty(&parts);
    self->current = parts;
}

void paragraph_reader_init(ParagraphReader *self, const RuneList *lines, int line_count, int tab_width, bool is_markdown,
                           int split_line)
{
    static const ParagraphReader empty;
    *self = empty;
    self->lines = lines;
    self->line_count = line_count;
    self->tab_width = tab_width;
    self->is_markdown = is_markdown;
    self->split_line = split_line;
    self->is_after_empty = true;
    if (line_count > 0)
    {
        read_line(self);
    }
}

/* The signs of two leaders without the blanks in them, so that "> >" and ">>" are the same. */
static bool has_same_sign(const RuneList *a, const ParagraphLine *a_parts, const RuneList *b, const ParagraphLine *b_parts)
{
    int i = a_parts->leader_start;
    int j = b_parts->leader_start;
    for (;;)
    {
        i = line_start_skip_blanks(a->data, i, a_parts->leader_end);
        j = line_start_skip_blanks(b->data, j, b_parts->leader_end);
        if (i >= a_parts->leader_end || j >= b_parts->leader_end)
        {
            return i >= a_parts->leader_end && j >= b_parts->leader_end;
        }
        if (a->data[i++] != b->data[j++])
        {
            return false;
        }
    }
}

/* Markdown: a line that ends with a "\" or with two spaces stays the end of a line. */
static bool has_hard_break(const ParagraphReader *self, const RuneList *line, const ParagraphLine *parts)
{
    return self->is_markdown && (line->length - parts->text_end >= 2 || line->data[parts->text_end - 1] == '\\');
}

/* Whether the current line belongs to the paragraph whose latest line is `previous`, with `line_count` lines so far. */
static bool continues(const ParagraphReader *self, int number, const ParagraphLine *previous, int line_count)
{
    const ParagraphLine *current = &self->current;
    const RuneList *line = &self->lines[number];
    const RuneList *previous_line = &self->lines[number - 1];
    if (number == self->split_line || !current->is_text || current->marker_length > 0 || current->is_tag ||
        previous->ends_comment || has_hard_break(self, previous_line, previous))
    {
        return false;
    }
    if (previous->leader == LEADER_COMMENT_START)
    {
        return current->is_in_comment && current->leader != LEADER_COMMENT_START;
    }
    if (current->leader != previous->leader || current->is_in_comment != previous->is_in_comment ||
        !has_same_sign(previous_line, previous, line, current))
    {
        return false;
    }
    /* The second line may be indented in another way than the first; after that, another indentation is a new paragraph. */
    return self->is_markdown || line_count < 2 || current->text_column == previous->text_column;
}

/* Whether the comment that `number` starts has lines without a "*" at their start. */
static bool is_comment_without_stars(const ParagraphReader *self, int number, const ParagraphLine *first)
{
    if (first->ends_comment)
    {
        return false;
    }
    for (int i = number + 1; i < self->line_count; i++)
    {
        const RuneList *line = &self->lines[i];
        int start = line_start_skip_blanks(line->data, 0, line->length);
        if (start < line->length)
        {
            return line->data[start] != '*';
        }
    }
    return false;
}

/* The prefix for the other lines of a paragraph that has only one line so far. */
static void make_rest_prefix(const ParagraphReader *self, int number, const ParagraphLine *first, RuneList *prefix)
{
    const RuneList *line = &self->lines[number];
    if (first->leader == LEADER_COMMENT_START)
    {
        runelist_add_range(prefix, line->data, first->leader_start);
        runelist_add(prefix, ' ');
        runelist_add(prefix, is_comment_without_stars(self, number, first) ? ' ' : '*');
        runelist_add(prefix, ' ');
        runelist_add_repeat(prefix, ' ', first->indentation);
    }
    else
    {
        runelist_add_range(prefix, line->data, first->text_start);
    }
    if (first->marker_length > 0)
    {
        int text = line_start_skip_blanks(line->data, first->text_start + first->marker_length, first->text_end);
        int column = display_width_column_of(line->data, line->length, text, self->tab_width);
        runelist_add_repeat(prefix, ' ', column - first->text_column);
    }
}

bool paragraph_reader_next(ParagraphReader *self, Paragraph *paragraph)
{
    while (self->next_line <= self->line_count && !self->current.is_text)
    {
        if (self->next_line == self->line_count)
        {
            return false;
        }
        read_line(self);
    }
    if (self->next_line > self->line_count || self->line_count == 0)
    {
        return false;
    }
    int number = self->next_line - 1;
    ParagraphLine first = self->current;
    ParagraphLine previous = first;
    const RuneList *line = &self->lines[number];
    int start = line_start_skip_blanks(line->data, first.text_start + first.marker_length, first.text_end);
    paragraph->first_line = number;
    paragraph->last_line = number;
    paragraph->is_markdown = self->is_markdown;
    intlist_clear(&paragraph->text_starts);
    runelist_clear(&paragraph->first_prefix);
    runelist_clear(&paragraph->rest_prefix);
    intlist_add(&paragraph->text_starts, start);
    runelist_add_range(&paragraph->first_prefix, line->data, start);
    bool has_more = false;
    while (self->next_line < self->line_count)
    {
        read_line(self);
        number++;
        if (!continues(self, number, &previous, number - paragraph->first_line))
        {
            has_more = true;
            break;
        }
        if (number == paragraph->first_line + 1)
        {
            runelist_add_range(&paragraph->rest_prefix, self->lines[number].data, self->current.text_start);
        }
        intlist_add(&paragraph->text_starts, self->current.text_start);
        paragraph->last_line = number;
        previous = self->current;
    }
    if (!has_more)
    {
        self->next_line = self->line_count + 1; /* The last line is in this paragraph. */
    }
    if (paragraph->last_line == paragraph->first_line)
    {
        make_rest_prefix(self, paragraph->first_line, &first, &paragraph->rest_prefix);
    }
    paragraph->has_hard_break = self->is_markdown && self->lines[paragraph->last_line].length - previous.text_end >= 2;
    return true;
}
