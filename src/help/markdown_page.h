#ifndef BLITE_MARKDOWN_PAGE_H
#define BLITE_MARKDOWN_PAGE_H

#include <stdbool.h>

#include "foundation/string_list.h"
#include "styled_text.h"

/*
 * One file of the manual (a .md file in manual/), read as the subset of GitHub's Markdown that the help can show: ATX headings
 * (# to ######), paragraphs, lists (-, *, + and 1.) nested by their indentation, tables, fenced code blocks (```), rules (---) and
 * HTML comments, with the inline parts that markdown_inline.h reads. A comment "<!-- keys: M-Left M-Right -->" right after a
 * heading names the keys (as the keymap names them) that its section describes. Other comments are left out.
 */

typedef enum MarkdownBlockKind
{
    MARKDOWN_HEADING,
    MARKDOWN_PARAGRAPH,
    MARKDOWN_LIST_ITEM,
    MARKDOWN_CODE,
    MARKDOWN_TABLE,
    MARKDOWN_RULE,
} MarkdownBlockKind;

typedef struct MarkdownBlock
{
    MarkdownBlockKind kind;
    int level;          /* a heading's 1 to 6; else how deep in lists it is, 0 outside them */
    char *marker;       /* a list item's "•", or its number ("2."); owned, else NULL */
    bool follows_blank; /* an empty line came before it in the file */
    StyledText text;    /* a heading's, paragraph's or list item's */
    StringList code;    /* a code block's lines */
    int columns;        /* a table's */
    int rows;           /* a table's, the header row included */
    StyledText *cells;  /* a table's rows * columns cells, row by row, the header first; owned */
    char *anchor;       /* a heading's, as GitHub makes it ("go-to-a-line" for "Go to a line"); owned */
    StringList keys;    /* a heading's keys, from its "keys:" comment */
    int line;           /* where it starts in the file, from 1 */
} MarkdownBlock;

typedef struct MarkdownPage MarkdownPage;

/* Reads `text`, the contents of the file `name` ("cursor.md"). */
MarkdownPage *markdown_page_new(const char *name, const char *text);
void markdown_page_free(MarkdownPage *self);
const char *markdown_page_name(const MarkdownPage *self);
int markdown_page_block_count(const MarkdownPage *self);
const MarkdownBlock *markdown_page_block(const MarkdownPage *self, int index);
/* The index of the heading with this anchor, or -1. */
int markdown_page_find_anchor(const MarkdownPage *self, const char *anchor);
/* What the help can't show, one "cursor.md:12: ..." each, for --check-manual. */
const StringList *markdown_page_problems(const MarkdownPage *self);

#endif
