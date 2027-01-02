#ifndef BLITE_PARAGRAPH_READER_H
#define BLITE_PARAGRAPH_READER_H

#include <stdbool.h>

#include "foundation/rune_list.h"
#include "paragraph.h"

/* The sign that every line of a comment or a quotation starts with. */
typedef enum LeaderKind
{
    LEADER_NONE,
    LEADER_COMMENT_START, /* the first line of a comment such as this one */
    LEADER_STAR,          /* a line inside it that starts with "*" */
    LEADER_SIGN,          /* a line comment or a quotation: two slashes, "#", "--", ";", "%", ">" */
} LeaderKind;

/* A line taken apart. The numbers are indexes into it, except for the columns. */
typedef struct ParagraphLine
{
    LeaderKind leader;
    int leader_start;
    int leader_end;      /* the same as leader_start without a leader */
    int text_start;      /* the first character after the leader and the blanks */
    int text_end;        /* after the last character that is not blank */
    int text_column;
    int indentation;     /* the columns between the leader, with one space after it, and the text */
    int marker_length;   /* of a list marker at text_start, or 0 */
    bool is_tag;         /* starts with a documentation tag */
    bool is_in_comment;  /* between the signs that start and end a comment of several lines */
    bool ends_comment;
    bool is_text;        /* Can be part of a paragraph; else it is left as it is. */
} ParagraphLine;

/* What the lines read so far mean for the next one. */
typedef struct ParagraphState
{
    bool is_markdown;
    bool is_after_empty;
    bool is_in_comment;
    rune fence_character; /* 0: not in a fenced block of code */
    int fence_length;
    bool fence_has_leader;
    bool is_in_table;
    bool is_in_html;
    bool is_in_html_comment;
    bool is_in_code;      /* indented code */
    bool is_in_front_matter;
    int list_column;      /* the indentation of the text of the latest list item, 0 outside lists */
} ParagraphState;

/*
 * Goes through lines from the first one and finds the paragraphs in them. Empty lines, tables, rules, code between fences and
 * indented code are not in any paragraph, and in Markdown neither are headings and HTML. Comments are found by their signs, not
 * by the language, so `#` starts a comment everywhere but in Markdown.
 */
typedef struct ParagraphReader
{
    const RuneList *lines; /* borrowed; must not change while reading */
    int line_count;
    const TabStops *tabs;  /* borrowed */
    int split_line;       /* A paragraph never goes on from the line before this one into it. */
    int next_line;
    ParagraphLine current;
    ParagraphState state;
    /*
     * Inside a fence whose text is reformed too (md, markdown, text, txt): its own fence, and `outer`, the state of the lines
     * around it, which comes back after its closing fence. `state` is then the fence's text's own, from a fresh start.
     */
    rune embedding_fence_character; /* 0: not in such a fence */
    int embedding_fence_length;
    ParagraphState outer;
} ParagraphReader;

/* Reads lines[0..line_count). To reformat only some lines, end with the last of them and give the first as `split_line`. */
void paragraph_reader_init(ParagraphReader *self, const RuneList *lines, int line_count, const TabStops *tabs, bool is_markdown,
                           int split_line);
/* Fills `paragraph` (initialized by the caller, who frees it) with the next one; returns false if there are no more. */
bool paragraph_reader_next(ParagraphReader *self, Paragraph *paragraph);

#endif
