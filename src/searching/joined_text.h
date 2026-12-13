#ifndef BLITE_JOINED_TEXT_H
#define BLITE_JOINED_TEXT_H

#include "documents/document.h"
#include "documents/text_position.h"

/*
 * A document's lines joined with '\n' into one array of code points, so that
 * patterns can match across lines. Offsets are code point indexes.
 */
typedef struct JoinedText
{
    int *text;
    int length;
    int *line_starts;
    int line_count;
    int document_id;
    int version;
} JoinedText;

JoinedText *joined_text_new(Document *document);
void joined_text_free(JoinedText *joined);
int joined_text_line_start(const JoinedText *joined, int line);
int joined_text_line_end(const JoinedText *joined, int line);
int joined_text_line_at(const JoinedText *joined, int offset);
TextPosition joined_text_position_at(const JoinedText *joined, int offset);
int joined_text_offset_of(const JoinedText *joined, TextPosition position);

#endif
