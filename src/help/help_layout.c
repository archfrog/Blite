#include "help_layout.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "foundation/memory.h"
#include "foundation/utf8.h"

/* Lists nested deeper than this are indented as if they were this deep. */
#define MAX_DEPTH 16
/* The cells between the columns of a table. */
#define COLUMN_GAP 2
/* A table's columns are made narrower to fit, but not narrower than this (unless the text is). */
#define NARROWEST_COLUMN 6
#define TAB_WIDTH 4

void help_layout_init(HelpLayout *self)
{
    memset(self, 0, sizeof(*self));
}

static void clear(HelpLayout *self)
{
    for (int i = 0; i < self->line_count; i++)
    {
        runelist_free(&self->lines[i].text);
        intlist_free(&self->lines[i].styles);
    }
    for (int i = 0; i < self->link_count; i++)
        free(self->links[i]);
    self->line_count = 0;
    self->piece_count = 0;
    self->link_count = 0;
}

void help_layout_free(HelpLayout *self)
{
    clear(self);
    free(self->lines);
    free(self->pieces);
    free(self->links);
    help_layout_init(self);
}

/* Adds an empty line; returns its index. */
static int add_line(HelpLayout *self)
{
    if (self->line_count == self->line_capacity)
    {
        self->line_capacity = self->line_capacity == 0 ? 64 : self->line_capacity * 2;
        self->lines = mem_realloc(self->lines, sizeof(HelpLine) * (size_t)self->line_capacity);
    }
    HelpLine *line = &self->lines[self->line_count];
    runelist_init(&line->text);
    intlist_init(&line->styles);
    return self->line_count++;
}

static void put(HelpLayout *self, int line, rune c, TextStyle style)
{
    runelist_add(&self->lines[line].text, c);
    intlist_add(&self->lines[line].styles, (int)style);
}

static void put_spaces(HelpLayout *self, int line, int count)
{
    for (int i = 0; i < count; i++)
        put(self, line, ' ', TEXT_PLAIN);
}

/* The width of text on a help page, whose tabs are TAB_WIDTH apart. */
static int help_text_width(const RuneList *text)
{
    TabStops tabs;
    tab_stops_init_width(&tabs, TAB_WIDTH);
    return display_width_of_line(text->data, text->length, &tabs);
}

static int line_width(const HelpLayout *self, int line)
{
    return help_text_width(&self->lines[line].text);
}

static int add_link(HelpLayout *self, const char *target)
{
    if (self->link_count == self->link_capacity)
    {
        self->link_capacity = self->link_capacity == 0 ? 16 : self->link_capacity * 2;
        self->links = mem_realloc(self->links, sizeof(char *) * (size_t)self->link_capacity);
    }
    self->links[self->link_count] = mem_strdup(target);
    return self->link_count++;
}

static void add_piece(HelpLayout *self, int line, int start, int length, int link)
{
    if (self->piece_count == self->piece_capacity)
    {
        self->piece_capacity = self->piece_capacity == 0 ? 16 : self->piece_capacity * 2;
        self->pieces = mem_realloc(self->pieces, sizeof(HelpLinkPiece) * (size_t)self->piece_capacity);
    }
    HelpLinkPiece *piece = &self->pieces[self->piece_count++];
    piece->line = line;
    piece->start = start;
    piece->length = length;
    piece->link = link;
}

/* Adds an empty line if there are lines and the last one isn't empty. */
static void separate(HelpLayout *self)
{
    if (self->line_count > 0 && self->lines[self->line_count - 1].text.length > 0)
        add_line(self);
}

static TextStyle style_of(const StyledText *text, int index, int emphasis)
{
    TextStyle style = (TextStyle)text->styles.data[index];
    if (emphasis >= 0 && (style == TEXT_PLAIN || style == TEXT_EMPHASIS))
        return (TextStyle)emphasis;
    return style;
}

/* Where each character of a text was put: its line and index there, or line -1 for a space left out at a line break. */
typedef struct Placement
{
    int line;
    int index;
} Placement;

/* Records the links of `text` from where its characters were put. */
static void add_links(HelpLayout *self, const StyledText *text, const Placement *placements)
{
    for (int i = 0; i < text->link_count; i++)
    {
        const StyledLink *link = &text->links[i];
        int number = add_link(self, link->target);
        int first_piece = self->piece_count;
        for (int k = link->start; k < link->start + link->length; k++)
        {
            Placement at = placements[k];
            if (at.line < 0)
                continue;
            HelpLinkPiece *last = self->piece_count > first_piece ? &self->pieces[self->piece_count - 1] : NULL;
            if (last != NULL && last->line == at.line && last->start + last->length == at.index)
                last->length++;
            else
                add_piece(self, at.line, at.index, 1, number);
        }
    }
}

/*
 * Wraps `text` at `width`, its lines starting at `indent`. With a `marker` (a list item's), the first line has it at
 * `marker_column`. `emphasis` (a TextStyle, or -1) replaces plain and emphasized characters' styles: a heading's.
 */
static void wrap(HelpLayout *self, const StyledText *text, int indent, int width, const char *marker, int marker_column,
                 int emphasis)
{
    int count = text->text.length;
    Placement *placements = mem_alloc(sizeof(Placement) * (size_t)(count > 0 ? count : 1));
    int line = add_line(self);
    int column = 0;
    if (marker != NULL)
    {
        put_spaces(self, line, marker_column);
        int length;
        rune *runes = utf8_code_points(marker, &length);
        for (int i = 0; i < length; i++)
            put(self, line, runes[i], TEXT_PLAIN);
        free(runes);
        column = line_width(self, line);
    }
    put_spaces(self, line, indent > column ? indent - column : (marker != NULL ? 1 : 0));
    column = line_width(self, line);
    bool has_text = false;
    for (int i = 0; i < count;)
    {
        if (text->text.data[i] == ' ')
        {
            placements[i].line = -1;
            i++;
            continue;
        }
        int end = i;
        int word_width = 0;
        while (end < count && text->text.data[end] != ' ')
        {
            word_width += display_width_of(text->text.data[end]);
            end++;
        }
        if (has_text && column + 1 + word_width > width)
        {
            line = add_line(self);
            put_spaces(self, line, indent);
            column = indent;
            has_text = false;
        }
        if (has_text)
        {
            if (i > 0 && text->text.data[i - 1] == ' ')
            {
                placements[i - 1].line = line;
                placements[i - 1].index = self->lines[line].text.length;
            }
            put(self, line, ' ', style_of(text, i - 1 >= 0 ? i - 1 : i, emphasis));
            column++;
        }
        for (int k = i; k < end; k++)
        {
            int character_width = display_width_of(text->text.data[k]);
            if (column + character_width > width && column > indent)
            {
                line = add_line(self); /* a word wider than the line */
                put_spaces(self, line, indent);
                column = indent;
            }
            placements[k].line = line;
            placements[k].index = self->lines[line].text.length;
            put(self, line, text->text.data[k], style_of(text, k, emphasis));
            column += character_width;
        }
        has_text = true;
        i = end;
    }
    add_links(self, text, placements);
    free(placements);
}

static void underline(HelpLayout *self, int width)
{
    int line = add_line(self);
    for (int i = 0; i < width; i++)
        put(self, line, 0x2500, TEXT_STRONG); /* ─ */
}

static void lay_out_heading(HelpLayout *self, const MarkdownBlock *block, int width)
{
    int first = self->line_count;
    wrap(self, &block->text, 0, width, NULL, 0, TEXT_STRONG);
    if (block->level <= 2)
    {
        int widest = 0;
        for (int line = first; line < self->line_count; line++)
        {
            int line_cells = line_width(self, line);
            widest = line_cells > widest ? line_cells : widest;
        }
        underline(self, widest);
    }
}

static void lay_out_code(HelpLayout *self, const MarkdownBlock *block, int indent, int width)
{
    for (int i = 0; i < block->code.length; i++)
    {
        int length;
        rune *runes = utf8_code_points(block->code.data[i], &length);
        int line = add_line(self);
        put_spaces(self, line, indent);
        int column = indent;
        for (int k = 0; k < length; k++)
        {
            rune c = runes[k];
            int character_width = c == '\t' ? TAB_WIDTH - (column - indent) % TAB_WIDTH : display_width_of(c);
            if (column + character_width > width && column > indent)
            {
                line = add_line(self);
                put_spaces(self, line, indent);
                column = indent;
            }
            if (c == '\t')
            {
                for (int s = 0; s < character_width; s++)
                    put(self, line, ' ', TEXT_CODE);
            }
            else
            {
                put(self, line, c, TEXT_CODE);
            }
            column += character_width;
        }
        free(runes);
    }
}

static int text_width(const StyledText *text)
{
    return help_text_width(&text->text);
}

/* The widths of a table's columns: as wide as their widest cell, the widest made narrower until the table fits. */
static int *column_widths(const MarkdownBlock *block, int available)
{
    int *widths = mem_alloc(sizeof(int) * (size_t)block->columns);
    int total = COLUMN_GAP * (block->columns - 1);
    for (int column = 0; column < block->columns; column++)
    {
        widths[column] = 1;
        for (int row = 0; row < block->rows; row++)
        {
            int cell_width = text_width(&block->cells[row * block->columns + column]);
            widths[column] = cell_width > widths[column] ? cell_width : widths[column];
        }
        total += widths[column];
    }
    while (total > available)
    {
        int widest = 0;
        for (int column = 1; column < block->columns; column++)
            widest = widths[column] > widths[widest] ? column : widest;
        if (widths[widest] <= NARROWEST_COLUMN)
            break;
        widths[widest]--;
        total--;
    }
    return widths;
}

/* Adds one table row, each cell wrapped in its column, the header's in TEXT_STRONG. */
static void lay_out_row(HelpLayout *self, const MarkdownBlock *block, int row, const int *widths, int indent)
{
    HelpLayout *cells = mem_alloc(sizeof(HelpLayout) * (size_t)block->columns);
    int height = 1;
    for (int column = 0; column < block->columns; column++)
    {
        help_layout_init(&cells[column]);
        const StyledText *text = &block->cells[row * block->columns + column];
        wrap(&cells[column], text, 0, widths[column], NULL, 0, row == 0 ? TEXT_STRONG : -1);
        height = cells[column].line_count > height ? cells[column].line_count : height;
    }
    int first_line = self->line_count;
    for (int k = 0; k < height; k++)
    {
        int line = add_line(self);
        put_spaces(self, line, indent);
    }
    for (int column = 0; column < block->columns; column++)
    {
        const HelpLayout *cell = &cells[column];
        int first_link = self->link_count;
        for (int link = 0; link < cell->link_count; link++)
            add_link(self, cell->links[link]);
        for (int k = 0; k < height; k++)
        {
            int line = first_line + k;
            int start = self->lines[line].text.length;
            if (k < cell->line_count)
            {
                runelist_add_range(&self->lines[line].text, cell->lines[k].text.data, cell->lines[k].text.length);
                intlist_add_range(&self->lines[line].styles, cell->lines[k].styles.data, cell->lines[k].styles.length);
            }
            for (int p = 0; p < cell->piece_count; p++)
            {
                const HelpLinkPiece *piece = &cell->pieces[p];
                if (piece->line == k)
                    add_piece(self, line, start + piece->start, piece->length, first_link + piece->link);
            }
            if (column + 1 < block->columns)
            {
                int used = k < cell->line_count ? line_width(cell, k) : 0;
                put_spaces(self, line, (widths[column] > used ? widths[column] - used : 0) + COLUMN_GAP);
            }
        }
    }
    for (int column = 0; column < block->columns; column++)
        help_layout_free(&cells[column]);
    free(cells);
}

static void lay_out_table(HelpLayout *self, const MarkdownBlock *block, int indent, int width)
{
    if (block->columns == 0)
        return;
    int *widths = column_widths(block, width - indent);
    int total = COLUMN_GAP * (block->columns - 1);
    for (int column = 0; column < block->columns; column++)
        total += widths[column];
    for (int row = 0; row < block->rows; row++)
    {
        lay_out_row(self, block, row, widths, indent);
        if (row == 0)
        {
            int line = add_line(self);
            put_spaces(self, line, indent);
            for (int i = 0; i < total; i++)
                put(self, line, 0x2500, TEXT_PLAIN); /* ─ */
        }
    }
    free(widths);
}

static int compare_pieces(const void *a, const void *b)
{
    const HelpLinkPiece *first = a;
    const HelpLinkPiece *second = b;
    if (first->line != second->line)
        return first->line < second->line ? -1 : 1;
    return first->start < second->start ? -1 : (first->start > second->start ? 1 : 0);
}

void help_layout_build(HelpLayout *self, const MarkdownPage *page, int first, int end, int width, int wide_width,
                       bool skips_first_heading)
{
    clear(self);
    width = width < 10 ? 10 : width;
    wide_width = wide_width < width ? width : wide_width;
    int content_indent[MAX_DEPTH];
    memset(content_indent, 0, sizeof(content_indent));
    MarkdownBlockKind previous = MARKDOWN_PARAGRAPH;
    for (int i = first; i < end; i++)
    {
        const MarkdownBlock *block = markdown_page_block(page, i);
        if (i == first && skips_first_heading && block->kind == MARKDOWN_HEADING)
            continue;
        bool is_tight_item = block->kind == MARKDOWN_LIST_ITEM && !block->follows_blank && previous != MARKDOWN_HEADING;
        if (!is_tight_item)
            separate(self);
        int level = block->level < MAX_DEPTH ? block->level : MAX_DEPTH - 1;
        int indent = block->kind == MARKDOWN_HEADING || level == 0 ? 0 : content_indent[level - 1];
        indent = indent < width - 10 ? indent : width - 10;
        switch (block->kind)
        {
            case MARKDOWN_HEADING:
                lay_out_heading(self, block, width);
                break;
            case MARKDOWN_PARAGRAPH:
                wrap(self, &block->text, indent, width, NULL, 0, -1);
                break;
            case MARKDOWN_LIST_ITEM:
            {
                int length = utf8_length(block->marker);
                content_indent[level] = indent + length + 1;
                wrap(self, &block->text, content_indent[level], width, block->marker, indent, -1);
                break;
            }
            case MARKDOWN_CODE:
                lay_out_code(self, block, indent + 2, wide_width);
                break;
            case MARKDOWN_TABLE:
                lay_out_table(self, block, indent, wide_width);
                break;
            case MARKDOWN_RULE:
                underline(self, width - indent);
                break;
        }
        previous = block->kind;
    }
    while (self->line_count > 0 && self->lines[self->line_count - 1].text.length == 0)
    {
        self->line_count--;
        runelist_free(&self->lines[self->line_count].text);
        intlist_free(&self->lines[self->line_count].styles);
    }
    if (self->piece_count > 1)
        qsort(self->pieces, (size_t)self->piece_count, sizeof(HelpLinkPiece), compare_pieces);
}

int help_layout_widest(const HelpLayout *self)
{
    int widest = 0;
    for (int line = 0; line < self->line_count; line++)
    {
        int cells = line_width(self, line);
        widest = cells > widest ? cells : widest;
    }
    return widest;
}

const HelpLinkPiece *help_layout_first_piece(const HelpLayout *self, int link)
{
    for (int i = 0; i < self->piece_count; i++)
    {
        if (self->pieces[i].link == link)
            return &self->pieces[i];
    }
    return NULL;
}
