#ifndef BLITE_LINE_START_H
#define BLITE_LINE_START_H

#include <stdbool.h>

#include "foundation/rune.h"

/*
 * What a line of text starts with, for reformatting paragraphs: list markers, tables, code fences and so on. The functions look at
 * text[start..end), and `start` is the first character that is not a space or tab.
 */

/* Spaces and tabs; a no-break space is part of a word. */
bool line_start_is_blank(rune character);
/* The index of the first character from `start` that is not blank, at most `end`. */
int line_start_skip_blanks(const rune *text, int start, int end);
/* True if there is a letter, a digit or another sign of text; false for an empty line and for rules such as "----" or "=====". */
bool line_start_has_words(const rune *text, int start, int end);
/* The length of a list marker: "*", "-", "+", a bullet, "1.", "12)" or "a)", before a blank or the end; 0 if there is none. */
int line_start_list_marker(const rune *text, int start, int end);
/* The length of the code fence (three or more "`" or "~") that a block of code starts or ends with; 0 if there is none. */
int line_start_fence(const rune *text, int start, int end);
/* Documentation tags: ":param x:" anywhere, and "@param" and "\param" in comments. */
bool line_start_is_tag(const rune *text, int start, int end, bool is_comment);
/* Markdown: "[name]: address". */
bool line_start_is_link_definition(const rune *text, int start, int end);
/*
 * Markdown: HTML that is a block of its own, not an address in "<" and ">", nor a tag used inside text such as <kbd>, unless that
 * is alone on the line and `is_after_empty` says that the line before is empty.
 */
bool line_start_is_html_block(const rune *text, int start, int end, bool is_after_empty);
/*
 * True if a line of a paragraph may be broken before this word. A word that would mean something else at the start of a line, such
 * as a list marker or the end of a comment, has to stay on the line of the word before it.
 */
bool line_start_allows_word(const rune *word, int length, bool is_markdown);

#endif
