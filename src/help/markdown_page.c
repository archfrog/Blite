#include "markdown_page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "markdown_inline.h"

/* Lists nested deeper than this are read as if they were this deep. */
#define MAX_LIST_DEPTH 16

/* A list item that later lines can belong to: the column of its marker, and the column its text starts at. */
typedef struct OpenItem
{
    int marker_column;
    int content_column;
} OpenItem;

struct MarkdownPage
{
    char *name; /* owned */
    MarkdownBlock *blocks; /* owned */
    int block_count;
    int block_capacity;
    StringList problems;
    StringList anchors; /* those given so far, to number repeated ones as GitHub does */
};

/* The state while the file is read. */
typedef struct PageReader
{
    MarkdownPage *page;
    char **lines; /* owned, with the strings */
    int line_count;
    int at;                  /* the line being read, from 0 */
    int open_block;          /* the paragraph or list item that later lines may continue, or -1 */
    StringBuilder open_text; /* its text so far, read as Markdown when it ends */
    bool follows_blank;
    OpenItem items[MAX_LIST_DEPTH];
    int item_count;
} PageReader;

static void problem(PageReader *self, int line, const char *message)
{
    StringBuilder text;
    sb_init(&text);
    sb_append_format(&text, "%s:%d: %s", self->page->name, line, message);
    strlist_add_owned(&self->page->problems, sb_take(&text));
}

static MarkdownBlock *add_block(PageReader *self, MarkdownBlockKind kind, int level)
{
    MarkdownPage *page = self->page;
    if (page->block_count == page->block_capacity)
    {
        page->block_capacity = page->block_capacity == 0 ? 32 : page->block_capacity * 2;
        page->blocks = mem_realloc(page->blocks, sizeof(MarkdownBlock) * (size_t)page->block_capacity);
    }
    MarkdownBlock *block = &page->blocks[page->block_count++];
    memset(block, 0, sizeof(*block));
    block->kind = kind;
    block->level = level;
    block->follows_blank = self->follows_blank;
    styled_text_init(&block->text);
    strlist_init(&block->code);
    strlist_init(&block->keys);
    block->line = self->at + 1;
    self->follows_blank = false;
    return block;
}

/* Ends the paragraph or list item that is open, reading its text. */
static void finish_open_block(PageReader *self)
{
    if (self->open_block < 0)
    {
        return;
    }
    markdown_inline_parse(sb_text(&self->open_text), &self->page->blocks[self->open_block].text);
    sb_clear(&self->open_text);
    self->open_block = -1;
}

static void open_block(PageReader *self, const MarkdownBlock *block, const char *text)
{
    self->open_block = (int)(block - self->page->blocks);
    sb_clear(&self->open_text);
    sb_append(&self->open_text, text);
}

static int indentation_of(const char *line)
{
    int column = 0;
    for (; *line == ' ' || *line == '\t'; line++)
    {
        column = *line == '\t' ? column + 4 - column % 4 : column + 1;
    }
    return column;
}

static const char *skip_blanks(const char *text)
{
    while (*text == ' ' || *text == '\t')
    {
        text++;
    }
    return text;
}

/* Leaves the list items that a line indented by `indentation` doesn't belong to. */
static void close_items(PageReader *self, int indentation)
{
    while (self->item_count > 0 && indentation < self->items[self->item_count - 1].content_column)
    {
        self->item_count--;
    }
}

static bool is_fence(const char *content)
{
    return strncmp(content, "```", 3) == 0 || strncmp(content, "~~~", 3) == 0;
}

/* The heading's level if `content` is an ATX heading ("## Title"), else 0. */
static int heading_level(const char *content)
{
    int level = 0;
    while (content[level] == '#')
    {
        level++;
    }
    bool is_heading = level >= 1 && level <= 6 && (content[level] == ' ' || content[level] == '\t' || content[level] == '\0');
    return is_heading ? level : 0;
}

/* True for a rule: three or more of the same of -, * or _, with nothing else but spaces. */
static bool is_rule(const char *content)
{
    char sign = *content;
    if (sign != '-' && sign != '*' && sign != '_')
    {
        return false;
    }
    int count = 0;
    for (const char *c = content; *c != '\0'; c++)
    {
        if (*c == sign)
        {
            count++;
        }
        else if (*c != ' ' && *c != '\t')
        {
            return false;
        }
    }
    return count >= 3;
}

/* A list item's marker: its length (0 if `content` doesn't start a list item) and whether it is numbered. */
typedef struct ListMarker
{
    int length;
    bool is_numbered;
} ListMarker;

static ListMarker list_marker(const char *content)
{
    ListMarker marker = { 0, false };
    if ((content[0] == '-' || content[0] == '*' || content[0] == '+') && (content[1] == ' ' || content[1] == '\0'))
    {
        marker.length = 1;
        return marker;
    }
    int digits = 0;
    while (digits < 9 && content[digits] >= '0' && content[digits] <= '9')
    {
        digits++;
    }
    if (digits > 0 && (content[digits] == '.' || content[digits] == ')') &&
        (content[digits + 1] == ' ' || content[digits + 1] == '\0'))
    {
        marker.length = digits + 1;
        marker.is_numbered = true;
    }
    return marker;
}

static bool is_delimiter_row(const char *line)
{
    const char *content = skip_blanks(line);
    if (*content != '|' && *content != ':' && *content != '-')
    {
        return false;
    }
    bool has_dash = false;
    for (const char *c = content; *c != '\0'; c++)
    {
        if (*c == '-')
        {
            has_dash = true;
        }
        else if (*c != '|' && *c != ':' && *c != ' ' && *c != '\t')
        {
            return false;
        }
    }
    return has_dash;
}

static bool starts_table(const PageReader *self, const char *content)
{
    return *content == '|' && self->at + 1 < self->line_count && is_delimiter_row(self->lines[self->at + 1]);
}

/* True if `content`, after a paragraph line, starts a block of its own instead of continuing the paragraph. */
static bool interrupts_paragraph(const PageReader *self, const char *content)
{
    return heading_level(content) > 0 || is_fence(content) || list_marker(content).length > 0 ||
           strncmp(content, "<!--", 4) == 0 || starts_table(self, content) || is_rule(content);
}

/* The cells of a table row ("| a | b |"), split at the | that aren't escaped (\|) or in code (`a|b`); malloc'd strings. */
static void table_cells(const char *line, StringList *cells)
{
    const char *c = skip_blanks(line);
    if (*c == '|')
    {
        c++;
    }
    StringBuilder cell;
    sb_init(&cell);
    bool is_in_code = false;
    bool has_cell = false;
    for (; *c != '\0'; c++)
    {
        if (*c == '\\' && c[1] == '|')
        {
            sb_append_char(&cell, '|');
            c++;
            has_cell = true;
            continue;
        }
        if (*c == '`')
        {
            is_in_code = !is_in_code;
        }
        if (*c == '|' && !is_in_code)
        {
            strlist_add(cells, sb_text(&cell));
            sb_clear(&cell);
            has_cell = false;
            continue;
        }
        sb_append_char(&cell, *c);
        has_cell = has_cell || (*c != ' ' && *c != '\t');
    }
    if (has_cell)
    {
        strlist_add(cells, sb_text(&cell));
    }
    sb_free(&cell);
}

static void read_table(PageReader *self)
{
    MarkdownBlock *block = add_block(self, MARKDOWN_TABLE, 0);
    StringList header;
    strlist_init(&header);
    table_cells(self->lines[self->at], &header);
    block->columns = header.length;
    int capacity = 8;
    block->cells = mem_alloc(sizeof(StyledText) * (size_t)(capacity * block->columns));
    int header_line = self->at;
    int delimiter_line = self->at + 1;
    for (int line = header_line; line < self->line_count; line = line == header_line ? delimiter_line + 1 : line + 1)
    {
        const char *content = skip_blanks(self->lines[line]);
        if (*content != '|')
        {
            break;
        }
        StringList cells;
        strlist_init(&cells);
        table_cells(content, &cells);
        if (cells.length != block->columns)
        {
            char message[96];
            snprintf(message, sizeof(message), "a table row has %d cell%s, but the header has %d", cells.length,
                     cells.length == 1 ? "" : "s", block->columns);
            problem(self, line + 1, message);
        }
        if (block->rows == capacity)
        {
            capacity *= 2;
            block->cells = mem_realloc(block->cells, sizeof(StyledText) * (size_t)(capacity * block->columns));
        }
        for (int column = 0; column < block->columns; column++)
        {
            StyledText *cell = &block->cells[block->rows * block->columns + column];
            styled_text_init(cell);
            markdown_inline_parse(column < cells.length ? cells.data[column] : "", cell);
        }
        block->rows++;
        strlist_free(&cells);
        self->at = line;
    }
    if (self->at < delimiter_line)
    {
        self->at = delimiter_line; /* a table of a header alone: past its delimiter row */
    }
    strlist_free(&header);
}

/* The anchor GitHub gives a heading: lowercased, spaces as -, without punctuation, and numbered if repeated. */
static char *anchor_of(MarkdownPage *self, const StyledText *heading)
{
    StringBuilder anchor;
    sb_init(&anchor);
    for (int i = 0; i < heading->text.length; i++)
    {
        rune c = heading->text.data[i];
        if (c == ' ')
        {
            sb_append_char(&anchor, '-');
        }
        else if (c == '-' || c == '_' || unicode_is_letter(c) || unicode_is_digit(c) || unicode_is_mark(c))
        {
            sb_append_code_point(&anchor, unicode_to_lower(c));
        }
    }
    char *base = sb_take(&anchor);
    char *unique = mem_strdup(base);
    for (int number = 1; strlist_index_of(&self->anchors, unique) >= 0; number++)
    {
        free(unique);
        sb_init(&anchor);
        sb_append_format(&anchor, "%s-%d", base, number);
        unique = sb_take(&anchor);
    }
    free(base);
    strlist_add(&self->anchors, unique);
    return unique;
}

static void read_heading(PageReader *self, const char *content, int level)
{
    self->item_count = 0;
    MarkdownBlock *block = add_block(self, MARKDOWN_HEADING, level);
    const char *start = skip_blanks(content + level);
    size_t length = strlen(start);
    while (length > 0 && (start[length - 1] == '#' || start[length - 1] == ' '))
    {
        length--; /* closing #s: "## Title ##" */
    }
    char *text = mem_strndup(start, length);
    markdown_inline_parse(text, &block->text);
    free(text);
    block->anchor = anchor_of(self->page, &block->text);
}

/* Reads a comment from the current line on, and uses it if it names keys. */
static void read_comment(PageReader *self, const char *content)
{
    int first_line = self->at + 1;
    StringBuilder comment;
    sb_init(&comment);
    sb_append(&comment, content + 4);
    while (strstr(sb_text(&comment), "-->") == NULL && self->at + 1 < self->line_count)
    {
        self->at++;
        sb_append_char(&comment, ' ');
        sb_append(&comment, self->lines[self->at]);
    }
    const char *end = strstr(sb_text(&comment), "-->");
    if (end == NULL)
    {
        problem(self, first_line, "a comment that doesn't end");
        sb_free(&comment);
        return;
    }
    char *body = mem_strndup(sb_text(&comment), (size_t)(end - sb_text(&comment)));
    const char *words = skip_blanks(body);
    if (strncmp(words, "keys:", 5) == 0)
    {
        MarkdownPage *page = self->page;
        MarkdownBlock *heading = page->block_count > 0 ? &page->blocks[page->block_count - 1] : NULL;
        if (heading == NULL || heading->kind != MARKDOWN_HEADING)
        {
            problem(self, first_line, "a keys comment must come right after a heading");
        }
        else
        {
            for (char *key = strtok(body + (words - body) + 5, " \t"); key != NULL; key = strtok(NULL, " \t"))
            {
                strlist_add(&heading->keys, key);
            }
        }
    }
    free(body);
    sb_free(&comment);
}

static void read_code(PageReader *self, const char *content, int indentation)
{
    MarkdownBlock *block = add_block(self, MARKDOWN_CODE, self->item_count);
    char fence = content[0];
    int first_line = self->at + 1;
    for (self->at++; self->at < self->line_count; self->at++)
    {
        const char *line = self->lines[self->at];
        const char *code = skip_blanks(line);
        if (code[0] == fence && code[1] == fence && code[2] == fence)
        {
            return;
        }
        int skipped = 0;
        while (skipped < indentation && line[skipped] == ' ')
        {
            skipped++;
        }
        strlist_add(&block->code, line + skipped);
    }
    problem(self, first_line, "a code block that doesn't end");
}

static void read_list_item(PageReader *self, const char *content, int indentation, ListMarker marker)
{
    close_items(self, indentation);
    int depth = self->item_count < MAX_LIST_DEPTH ? self->item_count : MAX_LIST_DEPTH - 1;
    MarkdownBlock *block = add_block(self, MARKDOWN_LIST_ITEM, depth);
    block->marker = marker.is_numbered ? mem_strndup(content, (size_t)marker.length) : mem_strdup("\xE2\x80\xA2"); /* • */
    const char *text = content + marker.length;
    int spaces = 0;
    while (text[spaces] == ' ')
    {
        spaces++;
    }
    int content_column = indentation + marker.length + (spaces >= 1 && spaces <= 4 ? spaces : 1);
    self->item_count = depth;
    self->items[self->item_count].marker_column = indentation;
    self->items[self->item_count].content_column = content_column;
    self->item_count++;
    open_block(self, block, text + spaces);
}

static void read_line(PageReader *self)
{
    const char *line = self->lines[self->at];
    int indentation = indentation_of(line);
    const char *content = skip_blanks(line);
    if (*content == '\0')
    {
        finish_open_block(self);
        self->follows_blank = true;
        return;
    }
    if (self->open_block >= 0 && !self->follows_blank && !interrupts_paragraph(self, content))
    {
        if (*content == '>')
        {
            problem(self, self->at + 1, "block quotes (>) are not shown as such");
        }
        sb_append_char(&self->open_text, ' ');
        sb_append(&self->open_text, content);
        return;
    }
    finish_open_block(self);
    int level = heading_level(content);
    ListMarker marker = list_marker(content);
    if (strncmp(content, "<!--", 4) == 0)
    {
        read_comment(self, content);
    }
    else if (is_fence(content))
    {
        close_items(self, indentation);
        read_code(self, content, indentation);
    }
    else if (level > 0)
    {
        read_heading(self, content, level);
    }
    else if (is_rule(content))
    {
        self->item_count = 0;
        add_block(self, MARKDOWN_RULE, 0);
    }
    else if (starts_table(self, content))
    {
        self->item_count = 0;
        read_table(self);
    }
    else if (marker.length > 0)
    {
        read_list_item(self, content, indentation, marker);
    }
    else
    {
        if (*content == '>')
        {
            problem(self, self->at + 1, "block quotes (>) are not shown as such");
        }
        close_items(self, indentation);
        MarkdownBlock *block = add_block(self, MARKDOWN_PARAGRAPH, self->item_count);
        open_block(self, block, content);
    }
}

/* Splits `text` into lines, without their line endings and trailing blanks; malloc'd. */
static char **split_lines(const char *text, int *count)
{
    int capacity = 64;
    char **lines = mem_alloc(sizeof(char *) * (size_t)capacity);
    *count = 0;
    const char *start = text;
    while (*start != '\0')
    {
        size_t length = strcspn(start, "\n");
        const char *next = start[length] == '\n' ? start + length + 1 : start + length;
        while (length > 0 && (start[length - 1] == '\r' || start[length - 1] == ' ' || start[length - 1] == '\t'))
        {
            length--;
        }
        if (*count == capacity)
        {
            capacity *= 2;
            lines = mem_realloc(lines, sizeof(char *) * (size_t)capacity);
        }
        lines[(*count)++] = mem_strndup(start, length);
        start = next;
    }
    return lines;
}

MarkdownPage *markdown_page_new(const char *name, const char *text)
{
    MarkdownPage *self = mem_zalloc(sizeof(MarkdownPage));
    self->name = mem_strdup(name);
    strlist_init(&self->problems);
    strlist_init(&self->anchors);
    PageReader reader;
    memset(&reader, 0, sizeof(reader));
    reader.page = self;
    reader.lines = split_lines(text, &reader.line_count);
    reader.open_block = -1;
    sb_init(&reader.open_text);
    for (reader.at = 0; reader.at < reader.line_count; reader.at++)
    {
        read_line(&reader);
    }
    finish_open_block(&reader);
    sb_free(&reader.open_text);
    for (int i = 0; i < reader.line_count; i++)
    {
        free(reader.lines[i]);
    }
    free(reader.lines);
    return self;
}

static void block_free(MarkdownBlock *block)
{
    free(block->marker);
    free(block->anchor);
    styled_text_free(&block->text);
    strlist_free(&block->code);
    strlist_free(&block->keys);
    for (int i = 0; i < block->rows * block->columns; i++)
    {
        styled_text_free(&block->cells[i]);
    }
    free(block->cells);
}

void markdown_page_free(MarkdownPage *self)
{
    if (self == NULL)
    {
        return;
    }
    for (int i = 0; i < self->block_count; i++)
    {
        block_free(&self->blocks[i]);
    }
    free(self->blocks);
    free(self->name);
    strlist_free(&self->problems);
    strlist_free(&self->anchors);
    free(self);
}

const char *markdown_page_name(const MarkdownPage *self)
{
    return self->name;
}

int markdown_page_block_count(const MarkdownPage *self)
{
    return self->block_count;
}

const MarkdownBlock *markdown_page_block(const MarkdownPage *self, int index)
{
    return &self->blocks[index];
}

int markdown_page_find_anchor(const MarkdownPage *self, const char *anchor)
{
    for (int i = 0; i < self->block_count; i++)
    {
        if (self->blocks[i].kind == MARKDOWN_HEADING && strcmp(self->blocks[i].anchor, anchor) == 0)
        {
            return i;
        }
    }
    return -1;
}

const StringList *markdown_page_problems(const MarkdownPage *self)
{
    return &self->problems;
}
